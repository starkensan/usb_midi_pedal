# USB MIDI Pedal

Pimoroni Tiny 2040とPi_Pedal（Waveshare RP2040-Zero）を対象とするMIDIフットペダルのファームウェアプロジェクトです。

現在は最小FreeRTOSファームウェアと、USB MIDI OUTおよびDIN MIDI OUTでのProgram Change、Control Change送信を実装済みです。DIN MIDI OUTの実機確認は未実施です。
ADS1015 EXP入力ドライバは実装済みで、実機確認待ちです。

## Tiny 2040のハードウェア

- Pimoroni Tiny 2040（PIM558、RP2040、8 MB flash）
- フットスイッチ × 6
- エクスプレッションペダル × 1
- 128 × 64 I2C OLED
- Tiny 2040内蔵RGB LED
- USB MIDI OUT
- DIN MIDI OUT

Pi_Pedalは旧基板の配線を使用します。基板間の違いは[Pi_Pedalハードウェア仕様](docs/specifications/pi-pedal-input.md)を参照してください。

## ソフトウェア構成

- C
- Raspberry Pi Pico SDK 2.3.0
- FreeRTOS Kernel V11.3.0（単一コア構成）
- TinyUSB
- Pico SDKとFreeRTOS KernelはGit submoduleとして管理

## セットアップ

必要なツールは以下のとおりです。

- Git
- CMake 3.20以降
- Ninja
- Arm GNU Toolchain (`arm-none-eabi-gcc`)
- picotool

Windowsでは、Raspberry Pi Pico VS Code拡張が管理するツールを利用できます。

リポジトリを取得した後、submoduleを初期化します。

```powershell
git submodule update --init --recursive
```

## ビルド

Raspberry Pi Pico VS Code拡張のツールが`%USERPROFILE%\.pico-sdk`にあるWindows環境では、補助スクリプトがツールを自動検出します。

```powershell
.\tools\build.ps1
```

Releaseビルドは次のように実行します。

```powershell
.\tools\build.ps1 -Configuration Release
```

NinjaとArm GNU ToolchainがPATHに設定済みの環境では、CMake Presetを直接利用できます。

```powershell
cmake --preset debug
cmake --build --preset debug
```

Pi_Pedalに切り替えるには、対象のプリセットで構成とビルドを行います。

```sh
cmake --preset pi-pedal-debug
cmake --build --preset pi-pedal-debug
```

Windowsの補助スクリプトでは `.\tools\build.ps1 -Board PiPedal` を使います。
Releaseでは `pi-pedal-release` プリセット、または補助スクリプトの `-Configuration Release` を指定します。

| 基板 | Debug | Release |
| --- | --- | --- |
| Tiny 2040（既定） | `build/debug/src/` | `build/release/src/` |
| Pi_Pedal | `build/pi-pedal-debug/src/` | `build/pi-pedal-release/src/` |

使用する基板に対応するディレクトリの `usb_midi_pedal.uf2` を書き込んでください。

## WSLでのUSB自動接続

Windows上のWSL 2でTiny 2040またはCMSIS-DAPデバッグプローブを使用する場合は、
`usbipd-win`で各デバイスを一度共有した後に、自動attachスクリプトを起動します。
共有には管理者権限が必要ですが、自動attachの開始には不要です。WSLから起動する場合は
次のBashスクリプトを使用します。

```powershell
usbipd bind --busid <BUSID>
.\tools\start-wsl-usb-auto-attach.ps1 -BusId <BUSID>
```

```bash
./tools/start-wsl-usb-auto-attach.sh <BUSID>
```

`<BUSID>`は`usbipd list`で確認します。スクリプトはデバイスの再列挙や抜き差しを
監視してWSLへ再attachするため、起動したPowerShellまたはWSLターミナルは開いたままにしてください。
Tiny 2040本体とCMSIS-DAPデバッグプローブを併用する場合は、それぞれのBUSIDに対して
PowerShellまたはWSLターミナルを1つずつ起動します。

## ドキュメント

設計仕様と設計判断は[ドキュメント一覧](docs/README.md)にまとめています。

- [製品要件](docs/requirements/product-requirements.md)：製品の目的、対象範囲、機能要件
- [アーキテクチャ](docs/designs/architecture.md)：ディレクトリ構成、各層の責務、依存関係
- [ハードウェア仕様](docs/specifications/hardware.md)：電源、入出力回路、使用部品
- [ピン割り当て](docs/specifications/pin_assignment.md)：Tiny 2040のGPIO、I2C、UARTの割り当て
- [Pi_Pedalハードウェア仕様と共通入力インターフェイス](docs/specifications/pi-pedal-input.md)
- [I2C ADC選定記録](docs/designs/adc-selection.md)：ADC候補の比較とADS1015採用理由
- [DIN MIDI OUT UARTドライバ設計](docs/designs/din-midi-driver.md)：UART1からDIN MIDIへProgram ChangeとControl Changeを送信
- [OLED画面と設定UI](docs/designs/display-ui.md)
- 今後追加予定：EXPのサンプル配送・校正、フットスイッチの全割り当てとDIN演奏出力、実機検証

## 現在の状態

- [x] 基本ディレクトリ構成
- [x] Pico SDK submodule
- [x] FreeRTOS Kernel submodule
- [x] CMakeビルド設定
- [x] Pimoroni Tiny 2040公式ボード定義の選択
- [x] 最小FreeRTOS起動とRGB LED点滅タスク
- [x] プロジェクト固有のピン定義
- [x] USB MIDI OUT実装（Program Change、Control Change）
- [x] DIN MIDI OUT実装（Program Change、Control Change）
- [x] OLED描画、画面遷移、設定UIのホストテストとSH1106 UIタスクの組み込み
- [x] エンコーダーとUIのApp Controllerへの接続、演奏停止確認後の設定メニュー表示
- [x] プリセット選択、設定編集とFlash保存・復元の接続
- [x] ADS1015 EXP入力ドライバ（実機確認待ち）
