# アーキテクチャ

## 目的

ハードウェア依存処理と製品固有処理を分離し、MIDI変換や入力処理をPC上で単体テストできる構成にします。

## ディレクトリ構成

```text
usb_midi_pedal/
├─ boards/                  必要になった場合の独自Pico SDKボード定義
├─ cmake/                   Pico SDKとFreeRTOS Kernelのインポート
├─ config/                  FreeRTOS、TinyUSB、アプリ設定
├─ docs/                    設計資料と設計判断
│  └─ decisions/
├─ external/                Git submoduleなどの外部依存
├─ src/
│  ├─ app/                  製品固有処理、タスク、状態管理
│  │  ├─ app_controller/    製品全体の状態機械、設定、保存、UI向け通知
│  │  ├─ runtime/           実行設定とペダルイベントの処理
│  │  ├─ ui/                画面スタック、操作処理、Renderer
│  │  └─ tasks/
│  ├─ board/                基板固有の初期化とピン設定
│  ├─ drivers/              Pico SDKおよびデバイス依存処理
│  │  ├─ din_midi/
│  │  ├─ display/
│  │  ├─ expression/
│  │  ├─ flash_storage/
│  │  ├─ footswitch/
│  │  ├─ log_output/
│  │  ├─ rgb_led/
│  │  ├─ rotary_encoder/
│  │  └─ usb_midi/
│  └─ lib/                  ハードウェア非依存の再利用可能な処理
│     ├─ concurrency/
│     ├─ graphics/
│     ├─ input/
│     ├─ midi/
│     ├─ preset/
│     ├─ rtos_wrapper/     FreeRTOS APIとの唯一の境界
│     └─ state_machine/    テーブル駆動の汎用状態機械
├─ tests/                   PC上で実行する単体テスト
│  ├─ lib/
│  ├─ drivers/
│  └─ mocks/
└─ tools/                   開発用補助ツール
```

## 各層の責務

### `app`

- 製品固有のタスクの生成と実行
- Queueやタスク通知による処理の連携
- 動作モード、画面遷移、プリセット選択などの製品固有処理
- `lib`および`drivers`の組み合わせ
- `app_controller`と`runtime`間のコマンド・返信による制御系と実行系の分離

### `lib`

- MIDIイベント、マッピング、ルーティング
- フットスイッチのデバウンスと長押し判定
- ロータリーエンコーダーの回転と押し込みボタンの入力判定
- EXPペダル値のフィルタリングと変換
- プリセットのデータ構造とエンコード
- Framebufferへの画素・図形・文字描画

`lib`はPico SDKに依存させません。FreeRTOSヘッダーの直接includeとFreeRTOS APIの呼び出しは
`lib/rtos_wrapper`に限定します。この層はタスク管理、待機、メールボックス、Event Flag、Semaphore、
Mutex、タイマーを提供します。公開ヘッダーは必要な箇所でFreeRTOS型を使います。
製品固有タスクの関数と処理は`app/tasks`に配置し、生成・削除・待機は`rtos_wrapper`のAPIを使います。
`lib/logging`とFreeRTOS同期を必要とするドライバも同じAPIを利用します。
`lib`から`drivers`への依存を許可し、`lib/logging`はログ出力ドライバを利用します。

### `drivers`

- GPIOによるフットスイッチ入力
- GPIOによるロータリーエンコーダー入力
- ADCによるEXPペダル入力
- I2C OLED制御
- RGB LED制御
- UARTによるDIN MIDI OUT
- TinyUSBによるUSB MIDI
- 内蔵flashへの読み書き

### `board`

- GPIO、ADC、I2C、UARTのピン割り当て
- Tiny 2040およびPi_Pedal固有の初期化とドライバ選択
- ドライバへ渡すハードウェア設定

#### ビルド時の基板選択

`PICO_BOARD`でPico SDKのボード定義と、ファームウェアのピン設定・ドライバを選択します。
`board/peripherals.h`は、基板が選択したフットスイッチ、EXP ADC、OLEDを既存の共通型で公開します。
起動処理とフットスイッチタスクは同じドライバを参照します。LEDは共通APIを維持し、
Tiny 2040はGPIO出力、Pi_PedalはPIOによるWS2812出力を使用します。
基板ごとの配線は[Pi_Pedalハードウェア仕様](../specifications/pi-pedal-input.md)を参照してください。

### `external`

Pico SDKやFreeRTOS Kernelなど、プロジェクト外で開発される依存コードをGit submoduleとして管理します。プロジェクト内部の`lib`とは明確に区別します。

## 依存関係

```mermaid
flowchart LR
    app[app] --> lib[lib]
    app --> drivers[drivers]
    rtos_wrapper --> freertos
    logging[lib/logging] --> rtos_wrapper
    usb_midi[drivers/usb_midi] --> rtos_wrapper
    lib --> drivers
    drivers --> lib
    drivers --> board[board]
    board --> pico[Pico SDK]
    drivers --> tinyusb[TinyUSB]

    classDef internal fill:#e8f1ff,stroke:#2563eb,color:#111827
    classDef external fill:#f3f4f6,stroke:#6b7280,color:#111827
    class app,lib,drivers internal
    class freertos,pico,tinyusb external
```

依存方向について、次の規則を設けます。

- `app`は`lib`と`drivers`を利用できます。
- `drivers`は共通データ型を利用するために`lib`へ依存できます。
- `lib`は`app`へ依存してはいけません。`lib`から`drivers`への依存は許可します。
- FreeRTOSヘッダーを直接includeできる層とFreeRTOS APIを呼び出せる層は`lib/rtos_wrapper`だけです。公開ヘッダーはFreeRTOSのハンドル型と静的制御ブロック型を必要な箇所で公開します。
- `lib/rtos_wrapper`はタスクの生成・削除とScheduler制御、待機、同期、メールボックス、タイマーのAPIを提供します。
- `app/tasks`は製品固有のタスク関数と処理を所有し、タスク管理や待機には`lib/rtos_wrapper`を利用します。
- `lib/logging`とFreeRTOS同期を必要とするドライバは、Mutexなどを`lib/rtos_wrapper`経由で利用します。
- `lib/state_machine`はRTOSに依存しないテーブル駆動の状態機械を提供します。
- Pico SDK APIは`drivers`と`board`内に閉じ込めます。
- `app_controller`は設定の正本を、`runtime`は有効化済み設定のコピーと演奏中の状態を所有します。UIタスクは画面スタック、画面内の状態、Framebufferを所有します。

## コードの配置例

| 処理 | 配置先 |
| --- | --- |
| GPIOの読み取り | `drivers/footswitch/` |
| スイッチのデバウンス計算 | `lib/input/` |
| 入力を周期的に走査するFreeRTOSタスク | `app/tasks/` |
| FreeRTOS Queueを用いるメールボックス | `lib/rtos_wrapper/` |
| FreeRTOSの静的タスク生成、削除、スケジューラ制御 | `lib/rtos_wrapper/` |
| FreeRTOS Event Group、Semaphore、Mutexを用いる同期機能 | `lib/rtos_wrapper/` |
| FreeRTOSソフトウェアタイマー、タスク待機 | `lib/rtos_wrapper/` |
| テーブル駆動の状態機械 | `lib/state_machine/` |
| タスク間排他を伴う診断ログの整形 | `lib/logging/` |
| USB CDCまたはUARTへのログ実出力 | `drivers/log_output/` |
| MIDIメッセージの生成 | `lib/midi/` |
| USB MIDIパケットの送信 | `drivers/usb_midi/` |
| DIN MIDIバイトの送信 | `drivers/din_midi/` |
| プリセット変更時の処理連携 | `app/` |
| プリセットのシリアライズ | `lib/preset/` |
| flashの消去と書き込み | `drivers/flash_storage/` |

状態機械、タスク、Queue、モジュール間通信および保存方針は[Runtimeアーキテクチャ](runtime-architecture.md)を参照する。
