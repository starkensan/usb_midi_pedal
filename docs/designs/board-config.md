# ボード設定設計

## 概要

- 種別: 実装設計
- 対応Issue: #28
- 対象: Pimoroni Tiny 2040のピンおよびペリフェラル設定

`src/board/board_config.h`は、製品基板に固有のGPIO、I2CおよびUARTの設定値を一元管理する。`src/board/input_i2c.c`は、共有入力I2C1の初期化を担う。

## スコープ

### 対象

- OLED専用I2C0および入力系I2C1のピン、通信速度、接続デバイスのI2Cアドレス
- ADS1015のData Ready入力ピン
- DIN MIDIおよびデバッグUARTのインスタンスと送信ピン
- ロータリーエンコーダーの入力ピン
- 内蔵RGB LEDの各チャネルのGPIOとactive-low設定

### 対象外

- OLED I2C0およびUARTの初期化
- I2CおよびUARTの通信処理
- 未使用GPIOの割り当て

## 責務と依存関係

```mermaid
flowchart LR
    display[display driver] --> config[board_config.h]
    input[input drivers] --> config
    startup[main] --> init[input_i2c.c]
    init --> config
    init --> pico[Pico SDK]
    config --> pico[Pico SDK hardware headers]
```

- `board_config.h`は基板固有の定数を提供する。
- `board_input_i2c_init()`は共有I2C1の通信速度とピン機能を設定する。SDA/SCLには外部プルアップを使う。起動時に`main()`から一度だけ呼び出す。
- デバイス固有のI2C通信は各ドライバが担う。
- Pico SDKへの依存は`board`内に閉じ込める。

## 公開インターフェース

`board_config.h`は次の接頭辞を持つマクロを公開する。

- `BOARD_OLED_I2C_*`: OLED専用I2C0のインスタンス、ピン、アドレス
- `BOARD_INPUT_I2C_*`: ADS1015およびMCP23017共有のI2C1のインスタンス、ピン
- `BOARD_I2C_BAUD_RATE_HZ`: 両I2Cバスの通信速度
- `BOARD_INPUT_I2C_TIMEOUT_US`: 共有入力I2C1の各通信操作のタイムアウト
- `BOARD_EXPRESSION_ADC_READY_PIN`: ADS1015のData Ready入力ピン
- `BOARD_DIN_MIDI_UART_*`: DIN MIDI出力用UART
- `BOARD_DEBUG_UART_*`: デバッグUART
- `BOARD_ENCODER_*`: ロータリーエンコーダーの入力ピン
- `BOARD_RGB_LED_*`: 内蔵RGB LEDのR/G/B各チャネルのGPIOと極性

I2CおよびUARTのインスタンスはPico SDKの`i2c0`、`i2c1`、`uart0`、`uart1`を用いる。OLEDは`i2c0`、入力系デバイスは`i2c1`を用いる。

`input_i2c.h`は`bool board_input_i2c_init(void)`を公開する。初期化失敗時は`false`を返す。

## 検証方針

- `board_config.h`を含むファームウェアをDebug構成でビルドする。
- 値が[ピン割り当て](../specifications/pin_assignment.md)と一致することをレビューする。
