# SSD1306 OLED表示ドライバ設計

## 概要

- 状態: 実装済み（実機確認待ち）
- 対応Issue: #90
- 目的: 128×64 SSD1306 I2C OLEDを共通表示インターフェースで操作する。

## 責務と依存関係

SSD1306の初期化、画面転送、電源、コントラストおよび表示反転を担当する。描画とフレームバッファは呼び出し側が担当する。

```mermaid
flowchart LR
    app[アプリ] --> interface[display_driver_t]
    ssd1306[SSD1306ドライバ] --> interface
    ssd1306 --> board[基板設定]
    ssd1306 --> pico[Pico SDK I2C]
```

## 公開インターフェース

`drivers/display/ssd1306.h`は`const display_driver_t ssd1306_driver`を公開する。`init`、`flush`、`set_power`、`set_contrast`、`set_invert`の契約とフレーム形式はSH1106と共通とする。`flush`はページ順の1024バイトを同期転送する。画素は各バイトの下位ビットから下方向に並ぶ。

I2C0とアドレスは`board_config.h`を使用し、アドレスは`0x3C`または`0x3D`に対応する。`init`と`flush`は転送失敗または不正な入力時に`false`を返す。設定関数は失敗を返さず、初期化前は何もしない。呼び出し側は全操作を直列化する。

## 処理フロー

```mermaid
sequenceDiagram
    participant App as アプリ
    participant Driver as SSD1306ドライバ
    participant OLED as SSD1306
    App->>Driver: init()
    Driver->>OLED: 表示オフ、電源とページアドレスモードの設定
    Driver->>OLED: 全8ページを消去、表示オン
    Driver-->>App: 成否
    App->>Driver: flush(data, 1024)
    Driver->>OLED: ページと列を指定し各ページを転送
    Driver-->>App: 成否
```

初期化は内蔵チャージポンプ使用、64行、列オフセット0を前提とする。表示オン後は100 ms待機する。I2C転送はタイムアウト付きで、ページごとに最大129バイトの一時バッファを使用する。

## 検証と未決定事項

- ホストテストで初期化、アドレス、フレーム各ページ、設定コマンド、引数と転送失敗を確認する。
- SSD1306モジュールの具体的な型番は未選定であり、電源設定、表示方向と端の画素は実機で確認する。
- 参照: [Solomon Systech SSD1306データシート](https://www.digikey.com/htmldatasheets/production/2097726/0/0/1/ssd1306.pdf)
