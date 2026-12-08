# Runtimeアーキテクチャ設計

## 概要

- 状態: 確定
- 対応Issue: #39
- 目的: 演奏時の低遅延なペダル処理と、設定・保存・UIを分離する。現行の単一コア実装から、将来のRP2040デュアルコア構成へ移行可能な境界を定義する。

## スコープ

### 対象

- `BOOT`、`HOME`、`SETTINGS`の状態遷移
- `app_controller`と`runtime`の責務、イベント、コマンドおよび状態通知
- タスク、Queue、優先度および将来のコア配置
- プリセット、本体設定、実行状態およびFlash保存方針
- OLEDをI2C0、入力デバイスをI2C1へ分離する方針

### 対象外

- FreeRTOSのSMP対応方式、コア起動APIおよびスタック量の実装詳細
- OLEDのピクセル単位のレイアウト
- フットスイッチのデバウンス時間、EXPのデッドバンド値

## 責務と依存関係

```mermaid
flowchart LR
    encoder[encoder_task] --> controller[app_controller_task]
    controller --> command[runtime_command_queue]
    command --> runtime[runtime_task]
    footswitch[footswitch_task] --> pedal[pedal event queues]
    expression[expression_task] --> pedal
    pedal --> runtime
    runtime --> midi[midi_task]
    runtime --> reply[runtime_reply_queue]
    runtime --> status[runtime_status_queue]
    reply --> controller
    status --> controller
    controller --> ui[ui_task]
    ui -->|設定操作の要求| controller
    controller --> storage[flash storage]
```

- `app_controller_task`は製品全体の状態機械、編集用設定、保存済み設定を所有し、UI操作への応答と表示用の状態を通知する。
- `runtime_task`は有効化済みの実行設定コピーと、現在PC番号、CC状態、EXP値を所有する。
- `ui_task`は画面スタック、カーソル、プリセット候補、項目編集の一時値、Framebufferを所有する。設定値の確定・保存はApp Controllerへ要求する。[OLED画面と設定UI](display-ui.md)
- `lib`はプリセット検証、デバウンス、エンコーダー判定、MIDIマッピングを担当し、FreeRTOSおよびPico SDKに依存しない。

## 状態遷移

```mermaid
stateDiagram-v2
    [*] --> BOOT
    BOOT --> HOME_ACTIVE: Preset 1を反映し演奏を有効化
    HOME_ACTIVE --> HOME_PRESET_SELECT: エンコーダー回転
    HOME_PRESET_SELECT --> HOME_APPLYING_PRESET: 短押し
    HOME_APPLYING_PRESET --> HOME_ACTIVE: 設定反映完了
    HOME_ACTIVE --> SETTINGS_MENU: 演奏停止完了後の長押し
    HOME_PRESET_SELECT --> SETTINGS_MENU: 演奏停止完了後の長押し
    SETTINGS_MENU --> SETTINGS_EDIT: 項目の短押し
    SETTINGS_EDIT --> SETTINGS_MENU: 値の確定または編集取消
    SETTINGS_MENU --> SETTINGS_SAVE: 保存して終了
    SETTINGS_SAVE --> HOME_ACTIVE: 保存・設定反映・演奏有効化の成功
    SETTINGS_SAVE --> SETTINGS_MENU: 保存失敗
    SETTINGS_MENU --> SETTINGS_DISCARD_CONFIRM: 保存せず終了
    SETTINGS_DISCARD_CONFIRM --> HOME_ACTIVE: 変更破棄と演奏有効化
    SETTINGS_MENU --> SETTINGS_FACTORY_RESET_CONFIRM: 工場出荷状態リセット
    SETTINGS_FACTORY_RESET_CONFIRM --> HOME_ACTIVE: 初期値の保存・反映・演奏有効化
```

`SETTINGS`へ入る前に、App Controllerは`DISABLE_PERFORMANCE`を送信し、同じ`request_id`を持つ停止完了返信を待つ。返信を受けるまで設定画面を表示しない。設定中にペダルイベントを受けても、RuntimeはMIDIメッセージを生成しない。

## タスクとQueue

| タスク | 責務 | 相対優先度 | 将来の配置 |
| --- | --- | --- | --- |
| `expression_task` | 基板に対応するEXPドライバから新規サンプルを取得し、EXP値を正規化 | 高 | core1 |
| `runtime_task` | ペダルイベントの解釈、実行状態の更新 | 高 | core1 |
| `midi_task` | USB保守、USB/DIN MIDI送信 | 高 | core1 |
| `footswitch_task` | MCP23017読取り、デバウンス | 中 | core1 |
| `encoder_task` | 回転、短押し、長押しの判定 | 中 | core0 |
| `app_controller_task` | 製品全体の状態機械、設定、保存、UI向けの通知 | 中 | core0 |
| `ui_task` | 画面操作、OLED描画と転送、RGB LED通知（予定） | 低 | core0 |

現行は単一コアでこれらを実行する。将来は制御系をcore0、実行系をcore1へ配置する。OLEDをI2C0へ分離し、core0のUI処理とcore1の入力処理がI2Cバスを共有しない構成とする。

| Queue | 長さ | 方針 |
| --- | ---: | --- |
| App Controller入力・UI要求 | 8 | 共通FIFOへ操作と要求を送る。エンコーダータスクは短押し・長押しを優先する。 |
| `footswitch_event_queue` | 12 | デバウンス済みの押下・解放を保持する。 |
| `expression_value_queue` | 1 | 常に最新の値で上書きする。 |
| `runtime_command_queue` | 4 | コマンドを破棄しない。 |
| `runtime_reply_queue` | 4 | 設定反映・演奏停止などの完了確認を破棄しない。 |
| `runtime_status_queue` | 1 | 最新の実行状態スナップショットで上書きする。 |
| UI状態通知 | 1 | 最新の表示用スナップショットで上書きする。 |
| UIイベント | 8 | 操作と応答をFIFOで渡す。論理入力の確定は入力タスクとApp Controllerが行う。 |

## 公開データ型と通信

```c
typedef enum {
    ENCODER_EVENT_ROTATED,
    ENCODER_EVENT_SHORT_PRESSED,
    ENCODER_EVENT_LONG_PRESSED,
} encoder_event_type_t;

typedef struct {
    encoder_event_type_t type;
    int8_t direction;
} encoder_event_t;

typedef enum {
    PEDAL_EVENT_SWITCH_PRESSED,
    PEDAL_EVENT_SWITCH_RELEASED,
    PEDAL_EVENT_EXPRESSION_CHANGED,
} pedal_event_type_t;

typedef struct {
    pedal_event_type_t type;
    uint8_t switch_index;
    uint8_t expression;
} pedal_event_t;

typedef enum {
    RUNTIME_COMMAND_SET_CONFIG,
    RUNTIME_COMMAND_ENABLE_PERFORMANCE,
    RUNTIME_COMMAND_DISABLE_PERFORMANCE,
} runtime_command_type_t;
```

`runtime_command_t`はコマンド種別、`request_id`および`SET_CONFIG`用の`runtime_config_t`を持つ。`runtime_config_t`はプリセット番号、プリセット1件、本体共通設定のコピーからなる。Runtimeは設定構造体を共有参照しない。

Runtimeは、`CONFIG_APPLIED`、`PERFORMANCE_ENABLED`、`PERFORMANCE_DISABLED`、`ERROR`を`request_id`付きで返信する。UI向けには、現在PC番号、CCトグル状態、モーメンタリー状態、EXP値および送信エラーを含むスナップショットを通知する。EXP表示の通知は最大30 Hzとする。

MIDIマッピングはハードウェア非依存の`lib/midi`に配置する。中心APIは次の形とする。

```c
bool midi_mapping_apply(
    const runtime_config_t *config,
    runtime_state_t *state,
    const pedal_event_t *event,
    midi_message_t *message);
```

この関数は実行状態を更新し、送信すべきPCまたはCCがある場合だけ`true`を返す。Runtimeは演奏有効時だけこの関数を呼ぶ。

## メインシーケンサの起動処理

`main`はFlash末尾の予約領域を初期化し、スケジューラ開始前にApp ControllerとRuntimeの静的タスクおよびメールボックスを生成する。App ControllerはFlashで有効な設定または初期値で[設定管理モジュール](settings-manager.md)を初期化する。確定済みの本体共通設定とPreset 1をメールボックスでRuntimeへ渡す。

```mermaid
sequenceDiagram
    participant Controller as App Controller
    participant Runtime
    Controller->>Runtime: SET_CONFIG
    Runtime-->>Controller: CONFIG_APPLIED
    Controller->>Runtime: ENABLE_PERFORMANCE
    Runtime-->>Controller: PERFORMANCE_ENABLED
    Note over Controller: HOME_ACTIVEへ遷移
```

App Controllerは要求IDと応答種別を照合し、両方の要求が成功した時点で`HOME_ACTIVE`を確定する。通信エラー時は`BOOT`に留まりログを出す。各要求は直前の返信を確認してから送るため、メールボックスは要求・応答それぞれ1件分を確保する。Runtimeは設定を受け取るまで演奏を無効とし、設定反映や演奏有効化ではMIDIを送信しない。

ホスト検証では初期設定と遷移を確認する。実機では起動ログで`HOME_ACTIVE`への到達を確認し、起動時のUSB MIDI無送信をMIDIモニターで確認する。

Runtimeは起動完了後とUSB Program Change送信後にプリセット番号・PC番号・送信エラーを通知し、App Controllerの通知関数が表示用の値へ変換する。入力タスクの操作とUIの要求は同じFIFOで処理する。設定開始は演奏停止の応答を待つ。保存・初期化は演奏停止中に確定し、Runtimeへ確定値を適用して再開する。通常の破棄ではRuntimeの設定と現在のPCを保持して再開する。[OLED画面と設定UI](display-ui.md)

## フットスイッチからUSB MIDIまでの処理

基板別ドライバから入力を読み取り、次の読み取りまで5 ms待つ。4回連続して同じ値を確認した時点で押下または解放を確定する。待ち時間と確認回数は実機調整前の初期値とする。起動直後は安定した解放を確認してから押下を受け付ける。読み取りエラーは連続確認を中断する。デバウンスはハードウェアに依存しない `lib/input` が担当する。

```mermaid
flowchart LR
    driver[基板別フットスイッチドライバ] --> scanner[フットスイッチタスク]
    scanner --> debounce[デバウンス]
    debounce --> queue[押下イベント用メールボックス]
    queue --> runtime[Runtime]
    runtime --> usb[USB MIDI Program Change]
```

フットスイッチタスクは6入力を一括で読み取り、入力ごとに独立してデバウンスする。同じ走査で複数の押下が確定した場合はスイッチ番号順に通知する。Runtimeは演奏有効時の押下だけを処理し、通知されたスイッチ番号に対応する適用済み設定のPC絶対指定を読む。設定上のMIDIチャンネル番号1〜16をドライバ用の0〜15へ変換する。起動やプリセットの反映では送信しない。押下は12件分の静的メールボックスで渡す。スイッチ番号と押下時点の設定世代をイベントに記録し、設定切り替え後に残ったイベントの送信を防ぐ。Runtimeはコマンドを最大2 ms待ち、1ループで最大1件の押下を処理する。Program Changeの送信ではTinyUSBの処理と競合した場合に排他の解放を短時間待つ。送信失敗時はログを記録し、押下を再送しない。

ホストテストでチャタリング、長押し、起動時の押しっぱなし、読み取り失敗、演奏無効時の無送信、設定に従った送信を確認する。実機ではMIDIモニターで起動時の無送信と、一踏みで1件の送信を確認する。

## データと保存

`preset_t`は初期PC番号、6個のフットスイッチ割り当て、EXPのCC番号、MIDI最小・最大値、ADCキャリブレーション最小・最大値（µV）を持つ。フットスイッチ動作はPC絶対指定、PC Next、PC Previous、CCトグル、CCモーメンタリーのいずれかとする。本体共通設定はMIDIチャンネルと出力先（USB、DIN、両方）だけを持つ。

プリセット有効化時には、現在PC番号を初期PC番号へ戻し、CCトグルをOFF、モーメンタリーを解放状態へ戻す。EXPは現在位置を表示するが、プリセット確定だけでMIDIは送信しない。電源投入時は常にPreset 1を有効化し、MIDIは自動送信しない。

安全な初期値は、MIDIチャンネル1、出力先USB、初期PC番号0、6個のフットスイッチすべてPC絶対指定のProgram 0、EXPのCC番号11およびMIDI範囲0〜127とする。EXPのADCキャリブレーション初期範囲には基板のADCのスケールを用いる。Tiny 2040では0〜4,094,000 µVとし、実機でのキャリブレーションを推奨する。

Flashには本体設定と10個のプリセットだけを保存する。現在選択中のプリセット、現在PC番号、CC状態、EXP値は保存しない。[設定保存モジュール](settings-storage.md)が、世代番号、CRC32、有効マーカーを持つレコードを2スロットに交互に書き込む。起動時は有効な最新レコードを選び、両方が無効または未対応形式なら安全な初期値を使う。実機のFlash領域予約と起動時の接続はIssue #53で扱う。

保存は`SETTINGS`での「保存して終了」または工場出荷状態リセット時だけに行う。保存失敗時は古い有効レコードを維持し、編集用コピーを残したまま設定メニューへ戻る。

## 設定メニュー

```text
Preset Settings
├─ Select Preset 1〜10
├─ Initial PC Number
├─ Footswitches
│  ├─ Footswitch 1〜6（各メニューの末尾に Back）
│  └─ Back
├─ Expression
│  ├─ CC Number
│  ├─ MIDI Minimum / Maximum
│  ├─ Calibrate Minimum / Maximum
│  └─ Back
└─ Back
Device Settings
├─ MIDI Channel
├─ MIDI Output: USB / DIN / BOTH
└─ Back
Save and Exit
Discard Changes
Factory Reset
Back
```

回転で項目または値を選び、短押しで選択または確定する。編集中の長押しはその項目を取り消して親メニューへ戻る。各設定メニューの末尾にある `Back` を短押しで選ぶと親メニューへ戻る。最上位メニューで `Back` を選ぶと保存せず終了するか確認する。キャリブレーションは最小位置、最大位置でそれぞれ短押ししてADC値を記録し、最小値が最大値以上となる結果は受け付けない。

## 検証方法

- `lib`のホスト単体テストで、MIDIマッピング、PC番号循環、CC状態、設定値検証および保存レコードのCRC判定を確認する。
- FreeRTOS実装後、設定遷移で`DISABLE_PERFORMANCE`完了前に設定画面へ入らないことを確認する。
- 実機で、OLEDのI2C0通信とADS1015・MCP23017のI2C1通信が独立して動作することを確認する。
