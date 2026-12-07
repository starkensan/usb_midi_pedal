# 設計ドキュメント

このディレクトリでは、アーキテクチャ、設計判断および機能・モジュールごとの設計ドキュメントを管理します。

- [アーキテクチャ](architecture.md)
- [I2C ADC選定記録](adc-selection.md)
- [ボード設定設計](board-config.md)
- [共通エラーコード設計](error-codes.md)
- [RGB LEDドライバ](rgb-led-driver.md)
- [ログ出力](logging.md)
- [Runtimeアーキテクチャ](runtime-architecture.md)
- [設定管理モジュール](settings-manager.md)
- [設定保存モジュール](settings-storage.md)
- [RTOSメールボックス](rtos-mailbox.md)
- [操作状態ステートマシン](operation-state-machine.md)
- [WSL USB自動attach](wsl-usb-auto-attach.md)
- [USB MIDIドライバ](usb-midi-driver.md)
- [DIN MIDI OUT UARTドライバ](din-midi-driver.md)
- [SH1106 OLED表示ドライバ](display-driver.md)
- [SSD1306 OLED表示ドライバ](ssd1306-driver.md)
- [ロータリーエンコーダードライバ](rotary-encoder-driver.md)
- [OLED画面と設定UI](display-ui.md)
- [Pi_Pedal入力ドライバ](pi-pedal-input-drivers.md)
- [内蔵flashストレージドライバ](flash-storage-driver.md)
- [MCP23017フットスイッチ入力ドライバ](footswitch-driver.md)
- [ADS1015 EXP入力ドライバ](expression-driver.md)
- 新規ドキュメントは`<機能名またはモジュール名>.md`の形式で追加します。
- ファイル名は小文字kebab-caseを使用します。
- [設計ドキュメントのテンプレート](../rules/design_document.md)を使用してください。
- 設計判断そのものは、必要に応じて`../decisions/`へ別途記録してください。
