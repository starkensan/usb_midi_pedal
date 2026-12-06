# ADS1015 EXP入力ドライバ設計

## 概要

- 状態: 実装済み（実機確認待ち）
- 対応Issue: #18
- 目的: ADS1015のAIN0を1.6 kSPSで連続変換し、[共通入力インターフェイス](../specifications/pi-pedal-input.md)でEXPサンプルを渡す。

## スコープ

- 対象: ADS1015設定、Data Ready検出、共通スケールでの変換値の読み取り。
- 対象外: EXP値の平滑化、MIDI値への変換、入力タスク。

## 責務と依存関係

```mermaid
flowchart LR
    app[app 入力タスク] --> driver[drivers/expression]
    driver --> board[board_config.h]
    startup[起動処理] --> boardinit[board_input_i2c_init]
    boardinit --> bus[I2C1共有バス]
    driver --> pico[Pico SDK I2C/GPIO]
```

- ADS1015はI2C1の`0x48`。MCP23017とバスを共有し、呼び出し側がアクセスを直列化する。共有バスは起動時に`board_input_i2c_init()`で一度初期化し、EXPドライバはADS1015設定とGPIO割り込みを担当する。Pico SDK APIとGPIO割り込み処理はドライバ内に閉じ込める。

## 公開インターフェース

```c
extern const expression_driver_t tiny2040_ads1015_driver;
```

- `expression_driver_t`は`error_code_t (*init)(void)`と`error_code_t (*read)(uint32_t *sample_uv)`を提供する。共有I2Cの初期化後、`init()`を呼び、成功してからタスクで`read()`を呼ぶ。
- `read()`は新規サンプルを取得した場合に限り`ERROR_CODE_OK`を返し、ADC入力端の非負の電圧（µV）を出力する。±4.096 V設定では1 LSBが2,000 µVで、符号付き12 bitの負値は0 µVとする。
- 未初期化、未処理のData Readyがない場合、またはI2C読出し中に次のData Readyを検出した場合は`ERROR_CODE_NOT_READY`を返す。次のData Readyは次回の呼び出しに引き継ぐ。
- 出力先が`NULL`なら`ERROR_CODE_INVALID_ARGUMENT`を返す。I2Cのタイムアウトには`ERROR_CODE_TIMEOUT`、その他の転送失敗には`ERROR_CODE_IO`を返す。成功時だけ出力を更新する。
- GPIO ISRはData Readyフラグを設定する。タスクは割り込みを短時間無効化してフラグを消費する。複数の通知が蓄積した場合はまとめて扱い、変換レジスタの最新値を読む。

## 処理フロー

```mermaid
sequenceDiagram
    participant ADC as ADS1015
    participant ISR as GP6 ISR
    participant Task as 入力タスク
    participant Driver as EXPドライバ
    ADC->>ISR: ALERT/RDY立下り
    ISR->>Driver: ready記録
    Task->>Driver: tiny2040_ads1015_driver.read(&sample_uv)
    alt 未処理のData Readyあり
        Driver->>ADC: 変換レジスタ読出し
        Driver-->>Task: 電圧（µV）または結果コード
    else 更新なし
        Driver-->>Task: ERROR_CODE_NOT_READY
    end
```

## RTOS・ハードウェア上の考慮

- AIN0単一エンド、連続変換、1.6 kSPS、PGAは3.3 V入力を覆う±4.096 Vに設定する。
- Data Readyのため上限`0x8000`、下限`0x0000`、active-low、コンパレータキュー有効値を設定する。
- 閾値レジスタを設定後、設定レジスタを書いて連続変換を開始し、GPIO立下り割り込みを有効にする。
- GPIOは`BOARD_EXPRESSION_ADC_READY_PIN`（GP6）。ISRはフラグ更新のみ行う。1変換は約0.625 msで、I2C読出しと入力処理が1 ms以内に完了することを実機で測る。

## 検証方法

- ホストテストでData Readyの処理、µVへの変換、I2C異常時の結果コードと出力値を確認する。
- 実機で最小・最大・連続変化、割り込み周期、I2Cエラー、および入力タスクへの連携後に1 ms以下のサンプリング周期を確認する。
