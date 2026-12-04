# DIN MIDI OUT UARTドライバ設計

## 概要

- 状態: 実装済み（実機検証待ち）
- 対応Issue: #21
- 目的: Program ChangeとControl ChangeをUART1 TXからDIN MIDI OUTへ送る。

## スコープ

- 対象: UART1初期化、Program Change / Control Changeの引数検証、組立て、送信。
- 対象外: MIDI IN、スルー機能。

## 責務と依存関係

```mermaid
flowchart LR
    app[app MIDI送信タスク] --> driver[drivers/din_midi]
    driver --> board[board_config.h]
    driver --> pico[Pico SDK UART]
    pico --> circuit[74HCT14 / DIN OUT]
```

## 公開インターフェース

```c
bool din_midi_init(void);
bool din_midi_send_program_change(uint8_t channel, uint8_t program);
bool din_midi_send_control_change(uint8_t channel, uint8_t controller, uint8_t value);
```

- USB MIDIと同じく、`channel`は0〜15、`program`、`controller`、`value`は0〜127を受け付ける。範囲外または初期化前は送信せずに`false`を返す。
- Program Changeは `0xC0 | channel` と `program`、Control Changeは `0xB0 | channel`、`controller`、`value` の順に送る。並列呼出しは呼び出し側で直列化する。
- 初期化はUARTの実baud rateが0の場合に失敗する。送信はSDKのブロッキングAPIを使い、全バイトの送出完了を待つ。

## 処理フロー

```mermaid
sequenceDiagram
    participant App as MIDI送信タスク
    participant Driver as DIN MIDIドライバ
    participant UART as UART1
    App->>Driver: din_midi_send_program_change / din_midi_send_control_change
    Driver->>Driver: 引数検証・バイト列組立て
    Driver->>UART: 順次送信・完了待ち
    Driver-->>App: 成否
```

## RTOS・ハードウェア上の考慮

- `BOARD_DIN_MIDI_UART_INSTANCE`のUART1 TXをGP4へ設定し、31,250 bit/s、8データbit、パリティなし、1ストップbitで送信する。
- 74HCT14の2段反転によりDIN端子へ非反転波形を送る。Pico SDK APIはドライバ内に限定する。
- UARTでの送出時間は1バイト約320 µs。ブロッキング送信はタスク文脈から呼び出す。

## 検証方法

- ホストテストでUART初期化、PC・CCの送信バイト列、範囲外と未初期化の拒否、送出完了待ちを確認する。
- Program Change（2バイト）とControl Change（3バイト）の波形と受信内容を実機で確認する。
- 初期化時の実際のbaud rateとUART0デバッグ出力への非干渉を確認する。

## 未決定事項

- 長いSysEx送信を扱う場合のキューと非同期化は別設計とする。
