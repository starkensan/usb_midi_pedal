# Pi_Pedalハードウェア仕様

- 状態: 確定
- 対応Issue: #97、#108

## 基板別の入力構成

| 項目 | Tiny 2040 | Pi_Pedal（RP2040-Zero） |
| --- | --- | --- |
| フットスイッチ | MCP23017のGPA0〜GPA5 | GPIO直接入力。スイッチ1〜6の順にGP14、GP13、GP10、GP9、GP12、GP11 |
| スイッチ入力 | 外部プルアップ、押下時Low | 内蔵プルアップ、押下時Low |
| EXP ADC | ADS1015、I2Cアドレス `0x48` | MCP3421、I2Cアドレス `0x68` |
| EXP用I2C | I2C1、SDA GP2、SCL GP3 | I2C1、SDA GP2、SCL GP3 |
| EXP変換 | 連続変換、1.6 kSPS。GP6のALERT/RDYの立下りで変換完了を検出 | 14ビット、ゲイン1倍の連続変換。ADCのReady状態をポーリングして変換完了を検出 |
| EXPサンプリング | 1 ms以下 | 公称60 SPS（約16.7 ms/サンプル） |

実機の診断ログでスイッチ1がGP14、スイッチ2がGP13に接続されていることを確認した。スイッチ3〜6は従来の割り当てを使用し、実機確認を今後行う。Pi_Pedal構成ではMCP23017を使用しない。Pi_Pedalの配線とADC設定は既存ファームウェアで使用している値を採用する。ADS1015とMCP23017の接続の詳細は[Tiny 2040のハードウェア仕様](hardware.md)を参照する。

MCP3421は12ビットに変更した場合も最速で公称240 SPS（約4.2 ms/サンプル）のため、Tiny 2040構成の1 ms以下というサンプリング要件はPi_Pedal構成には適用しない。アプリは新規サンプルが得られたときにEXP値を更新する。

## OLED、エンコーダー、LED

| 項目 | Tiny 2040 | Pi_Pedal（RP2040-Zero） |
| --- | --- | --- |
| OLED | SH1106、I2C0、SDA GP0、SCL GP1、アドレス `0x3c` | SSD1306、I2C0、SDA GP4、SCL GP5、アドレス `0x3c` |
| エンコーダー（A、B、ボタン） | GP27、GP29、GP5 | GP15、GP26、GP27 |
| ステータスLED | 3チャネルの内蔵RGB LED | 内蔵WS2812、GP16 |
| 診断ログ（プリセットの既定） | UART0、TX GP28 | USB CDC |
| DIN MIDI OUT | UART1、TX GP4 | 対象外 |

Pi_Pedalで診断ログにUARTを選択する場合は、UART0のTXにGP0を使用します。
EXPのドライバは基板に応じて選択されます。EXPによるMIDI送信は今後の実装範囲です。

## 共通入力インターフェイス

- ビルド時に対象基板を選択し、基板ごとのGPIO・I2C設定と対応するドライバを組み合わせる。アプリは両構成で同じ入力インターフェイスを使う。
- フットスイッチの読み取りは、スイッチ数と論理番号順の押下状態を返す。電気的な極性はドライバ内で変換する。読み取り失敗は有効な押下状態と区別する。
- EXPの読み取りは、新規サンプル、更新なし、読み取りエラーを区別する。新規サンプルはADCの分解能や符号形式に依存しない共通スケールで渡す。
- デバウンス、長押し判定、EXPのキャリブレーションとデッドバンド、MIDIへの変換は共通処理に置く。更新なしや読み取りエラーは新たな操作として処理しない。
- Pi_Pedal側の実機で、スイッチ番号と押下状態、およびEXPの両端で得られる値を検証する。共通スケールにはADC入力端の非負の電圧（µV）を使用する。公開型とエラー処理は[Pi_Pedal入力ドライバ設計](../designs/pi-pedal-input-drivers.md)を参照する。

## 参照資料

- [Pi_Pedalのピン設定](https://github.com/starkensan/Pi_Pedal/blob/f93301437452a9252d1735099865d505b30c3a1c/include/config.h)
- [Pi_Pedalのビルド設定とOLEDライブラリ](https://github.com/starkensan/Pi_Pedal/blob/f93301437452a9252d1735099865d505b30c3a1c/platformio.ini)
- [Pi_PedalのEXPドライバ](https://github.com/starkensan/Pi_Pedal/tree/f93301437452a9252d1735099865d505b30c3a1c/lib/ExpPedal/src)
- [Pi_Pedalのフットスイッチドライバ](https://github.com/starkensan/Pi_Pedal/tree/f93301437452a9252d1735099865d505b30c3a1c/lib/Pedal/src)
- [Microchip MCP3421の製品仕様](https://www.microchip.com/en-us/product/mcp3421)
