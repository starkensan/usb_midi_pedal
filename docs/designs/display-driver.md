# SH1106 OLED表示ドライバ設計

## 概要

- 状態: 実装済み（実機確認待ち）
- 対応Issue: #19
- 目的: 128×64 SH1106 OLEDへI2Cで画面データを送る。

## スコープ

- 対象: OLED初期化、コマンド送信、ページ単位の描画転送。
- 対象外: フォント、UI状態、フレームバッファ描画ロジック。

## 責務と依存関係

```mermaid
flowchart LR
    app[app UIタスク] --> interface[共通display_driver_t]
    sh1106[SH1106実装] --> interface
    sh1106 --> board[board_config.h]
    sh1106 --> pico[Pico SDK I2C]
    graphics[lib/graphics] --> app
```

- OLEDはGP0/GP1の専用I2C0、3.3 V、400 kHz。デフォルトアドレスは`0x3C`、`0x3D`を設定可能にする。入力系I2C1との共有はしない。

## 公開インターフェース

```c
typedef struct
{
    bool (*init)(void);
    bool (*flush)(const uint8_t *data, size_t size);
    void (*set_power)(bool enabled);
    void (*set_contrast)(uint8_t contrast);
    void (*set_invert)(bool enabled);
} display_driver_t;

extern const display_driver_t sh1106_driver;
```

- 共通型は`drivers/display/display.h`、SH1106の実装選択は`drivers/display/sh1106.h`で公開する。利用側は`display_driver_t`を通じて操作し、将来のSSD1306実装も同じ型とフレーム形式を使用する。SSD1306自体の実装は本作業の対象外とする。
- アドレスは基板設定の`BOARD_OLED_I2C_ADDRESS`を使用する（既定は`0x3C`）。`flush`はページ順の1024バイトを要求し、各バイトは下位ビットから下方向に並ぶ縦8画素を表す。
- 転送元の所有権は呼び出し側にあり、同期転送終了まで有効にする。初期化と画面転送はNACK、不正引数、初期化前呼出しで`false`を返す。設定関数は初期化前には何もせず、転送エラーを呼び出し側へ返さない。
- SH1106の132列RAMに対する128列の可視領域オフセットは2列としてドライバで吸収する。全操作は呼び出し側で直列化する。
- バスはboard設定に従いI2C0、GP0/GP1、400 kHzで初期化する。初期化時のI2C転送はタイムアウト付き同期転送とする。
- `init`はコントローラ設定後、表示を有効にする前に内部ページ転送処理で8ページ全てへ128バイトのゼロを書き込む。`flush`も同じ内部処理を使用する。
- 表示オンコマンド送信後に100 ms待機してから初期化済み状態にし、成功を返す。ページ初期化または表示オン転送が失敗した場合は`false`を返し、未初期化状態を維持する。
- フォント、UI状態、描画用フレームバッファは本ドライバに含めず、別の`lib/graphics`で扱う。

## 処理フロー

```mermaid
sequenceDiagram
    participant UI as UIタスク
    participant Display as SH1106ドライバ
    participant OLED as SH1106
    UI->>Display: driver->init()
    Display->>OLED: 電源・コントローラ設定コマンド
    Display->>OLED: 全8ページへゼロを書き込み
    Display->>OLED: 表示オン
    Display->>Display: 100 ms待機後、初期化済みに設定
    UI->>Display: driver->flush(data, size)
    Display->>OLED: 8ページの列指定とデータ転送
    Display-->>UI: 成否
```

## 検証方法

- 全8ページへ128列のパターンを描画し、端列と上下端を確認する。
- ADS1015とMCP23017をI2C1で同時稼働させ、両バスの正常動作を確認する。

## 未決定事項

- OLEDモジュールごとの列オフセットと初期化コマンドは実機で確認する。現在の実装は列オフセット2、標準的なSH1106電源・走査設定を仮定する。
- Issue #19はI2Cバス共有を完了条件に挙げるが、確定した配線仕様はOLED専用I2C0と入力系I2C1に分離する。
