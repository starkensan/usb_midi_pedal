# ログ出力 設計

## 背景・目的

- 種別: 新規モジュール
- 対象Issue: #22
- 目的: ファームウェアの診断ログを USB CDC またはデバッグ UART TX へ出力する。
- 背景: GP28 の UART0 TX は診断用に割り当てられており、USB 接続中には USB CDC を使う選択肢も必要である。

## スコープ

### 対象

- `error`、`warn`、`info`、`debug` の4ログレベル
- `config/logging.cmake` による出力先と最低出力レベルのビルド時選択
- UART0/GP28 を用いるデバッグ UART の初期化と送信
- 複数の FreeRTOS タスクからのログ行単位の排他

### 対象外

- ログの flash 保存、USB CDC と UART への同時出力、ISR からのログ出力

## 要求

- 出力先は `LOG_OUTPUT=USB_CDC` または `LOG_OUTPUT=UART` で選択できること。
- `LOG_LEVEL` で選択したレベルより詳細なログを出力しないこと。
- 各ログ行を `[LEVEL] message\r\n` の形式で出力すること。

## 責務と依存関係

```mermaid
flowchart LR
    app[アプリケーションタスク] --> logging[lib/logging]
    logging --> output[drivers/log_output]
    output --> uart[drivers/debug_uart]
    output --> usb[drivers/usb_cdc]
    config[config/logging.cmake] --> logging
    config --> build[CMakeビルド設定]
```

- `lib/logging` はレベルフィルタ、書式化、FreeRTOS Mutexによるタスク間排他、および出力ドライバの利用を担う。製品固有の状態や処理シーケンスは持たない。
- `drivers/log_output` は出力先の選択、USB CDCまたはデバッグUARTの初期化と送信を担う。
- `drivers/usb_cdc` はCDC送信をTinyUSB APIへ渡す。USB MIDIドライバが管理する排他制御を使用し、TinyUSB APIを並行実行しない。
- `drivers/debug_uart` は `board_config.h` が定義する UART0/GP28 の Pico SDK 操作だけを担う。
- `config/logging.cmake` は出力先と最低出力レベルを定義し、CMake がコンパイル定義へ変換する。

出力先と最低出力レベルは、設定ファイルの既定値を変更するか、CMake 構成時に上書きする。

```powershell
cmake -DLOG_OUTPUT=USB_CDC -DLOG_LEVEL=INFO --preset debug
cmake --build --preset debug
```

## 公開インターフェース

```c
typedef enum {
    LOG_LEVEL_ERROR = 0,
    LOG_LEVEL_WARN,
    LOG_LEVEL_INFO,
    LOG_LEVEL_DEBUG,
} log_level_t;

error_code_t logging_init(void);
error_code_t logging_write(log_level_t level, const char *format, ...);
```

- `log_level_t` とその有効性・出力判定は `lib/logging` に配置する。`lib/logging`はPico SDKを直接利用せず、出力には`drivers/log_output`を使用する。
- `LOG_ERROR`、`LOG_WARN`、`LOG_INFO`、`LOG_DEBUG` は `logging_write` を呼ぶマクロであり、`error_code_t` を返す。
- `logging_init` はスケジューラ開始前に一度だけ呼ぶ。
- API はタスクコンテキスト専用であり、ISR から呼んではならない。
- 初期化前の出力は `ERROR_CODE_NOT_READY`、無効な引数・レベルはそれぞれ `ERROR_CODE_INVALID_ARGUMENT`・`ERROR_CODE_OUT_OF_RANGE` を返す。設定で抑止されたログは正常な無出力として `ERROR_CODE_OK` を返す。

## データ設計

- ログ行は固定長256バイトのスタックバッファで作成する。長いメッセージは切り詰める。
- `lib/rtos_wrapper`の静的Mutex APIにより、複数タスクの出力をログ行単位で直列化する。ログ層からFreeRTOS APIを直接呼び出さない。

## 処理フロー

```mermaid
sequenceDiagram
    participant Task as アプリケーションタスク
    participant Log as logging
    participant Output as USB CDC または UART

    Task->>Log: LOG_INFO(format, ...)
    Log->>Log: レベルを判定
    Log->>Log: mutexを取得して1行を整形
    Log->>Output: [INFO] message\r\n
    Log-->>Task: mutexを解放
```

## RTOS・ハードウェア上の注意

- UART を選んだ場合は UART0 TX の GP28 を 115200 bit/s、8N1 で使用する。
- UART の送信は完了まで待機するため、ログ多発経路では使用しない。
- USB CDCはTinyUSB APIを直接使用する。USB MIDIドライバが`lib/rtos_wrapper`のMutex APIを利用し、
  CDC送信とTinyUSBサービス処理を直列化する。
- `app/tasks/usb_midi_task.c`が1 ms周期でTinyUSBを処理する複合デバイス共通の唯一のサービス・タスクである。
- CDC送信バッファは256 byteとし、ログ行の最大長（256 byte）を一度に格納できるようにする。

## テスト方針

- `cmake --preset host-tests` で構成し、Unity の `test_log_level` でログレベルの有効性とフィルタを検証する。
- Debug ビルドで `LOG_OUTPUT=UART` と `LOG_OUTPUT=USB_CDC` の両方をビルドする。
- UART 選択時は USB-UART 変換器で、USB CDC 選択時はホストの仮想 COM ポートで各レベルの行を確認する。

## 未確定事項

- なし
