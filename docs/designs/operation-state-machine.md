# 操作状態ステートマシン設計

## 概要

- 状態: 実装済み
- 対応Issue: #101
- 目的: 通常操作、プリセット選択、設定操作の画面遷移と、Runtimeへ依頼する副作用を一元管理する。
- 背景: Runtimeアーキテクチャで定義した状態遷移を、FreeRTOSおよびハードウェアに依存しないC11モジュールとして実装する。

## スコープ

### 対象

- `BOOT`、通常画面、プリセット選択、設定画面の状態遷移
- 設定画面へ入る前の演奏停止完了待ち
- プリセット反映、演奏停止、保存、設定破棄、工場出荷状態リセットの副作用通知

### 対象外

- UI描画、エンコーダーのデバウンスおよび長押し判定
- Runtimeコマンド、Flash保存、設定データの具体的な実行
- FreeRTOSタスクとQueueの生成

## 責務と依存関係

```mermaid
flowchart LR
    encoder[エンコーダー入力] --> controller[app_controller]
    runtime[Runtime完了通知] --> controller
    controller --> machine[lib/state_machine]
    controller --> runtime
```

- App Controllerが製品固有の状態、イベント、遷移表を所有する。汎用ステートマシンが現在状態を保持し、遷移表に従って更新する。
- 起動時の遷移コールバックは、Runtimeへ初期プリセットの適用と演奏有効化を要求する。Runtimeの応答が失敗した場合は遷移を拒否し、エラーを記録する。
- エンコーダー、設定変更、保存のイベントと遷移先は設計に含める。各イベントの入力元と副作用の実行は今後接続する。

## 公開インターフェース

- `app_controller_start()`はApp ControllerとRuntimeのタスクを生成する。
- App Controllerは`state_machine_init()`で初期状態`BOOT`を指定し、`state_machine_dispatch()`で起動イベントを処理する。

## データ設計

- 操作状態、イベント、遷移表はApp Controllerの内部データとする。
- 永続化するデータはない。

## 処理フロー

```mermaid
stateDiagram-v2
    [*] --> BOOT
    BOOT --> HOME_ACTIVE: BOOT_COMPLETED / APPLY_PRESET
    HOME_ACTIVE --> HOME_PRESET_SELECT: ENCODER_ROTATED
    HOME_PRESET_SELECT --> HOME_APPLYING_PRESET: ENCODER_SHORT_PRESSED / APPLY_PRESET
    HOME_APPLYING_PRESET --> HOME_ACTIVE: PRESET_APPLIED
    HOME_ACTIVE --> HOME_DISABLING_PERFORMANCE: ENCODER_LONG_PRESSED / DISABLE_PERFORMANCE
    HOME_PRESET_SELECT --> HOME_DISABLING_PERFORMANCE: ENCODER_LONG_PRESSED / DISABLE_PERFORMANCE
    HOME_DISABLING_PERFORMANCE --> SETTINGS_MENU: PERFORMANCE_DISABLED
    SETTINGS_MENU --> SETTINGS_EDIT: SETTINGS_EDIT_REQUESTED
    SETTINGS_EDIT --> SETTINGS_MENU: confirm or cancel
    SETTINGS_MENU --> SETTINGS_SAVE: SETTINGS_SAVE_REQUESTED / SAVE_AND_APPLY_SETTINGS
    SETTINGS_SAVE --> HOME_ACTIVE: SETTINGS_SAVE_SUCCEEDED
    SETTINGS_SAVE --> SETTINGS_MENU: SETTINGS_SAVE_FAILED
    SETTINGS_MENU --> SETTINGS_DISCARD_CONFIRM: discard request or long press
    SETTINGS_DISCARD_CONFIRM --> HOME_ACTIVE: SETTINGS_DISCARD_CONFIRMED
    SETTINGS_MENU --> SETTINGS_FACTORY_RESET_CONFIRM: FACTORY_RESET_REQUESTED
    SETTINGS_FACTORY_RESET_CONFIRM --> HOME_ACTIVE: FACTORY_RESET_CONFIRMED
    SETTINGS_FACTORY_RESET_CONFIRM --> SETTINGS_MENU: FACTORY_RESET_FAILED
```

`HOME_DISABLING_PERFORMANCE`はUIに設定画面を表示しない内部状態である。`PERFORMANCE_DISABLED`を受け取るまで`SETTINGS_MENU`へ遷移しないため、設定中にRuntimeがMIDIを生成しないというRuntimeアーキテクチャの条件を満たす。

## RTOS・ハードウェア上の考慮

- 実行コンテキスト: `app_controller_task`のみから呼び出す。
- Queue・通知: エンコーダーイベントとRuntime・保存処理の完了通知を、呼び出し側で逐次処理する。
- メモリとスタック: 動的メモリ、FreeRTOS API、Pico SDK APIを使用しない。

## 検証方法

- Unityのホストテストで、汎用ステートマシンの遷移とコールバック拒否、App Controllerの起動成功とRuntime応答失敗を検証する。
- `cmake --preset host-tests`、`cmake --build --preset host-tests`、`ctest --test-dir build/host-tests --output-on-failure`を実行する。
- `cmake --preset debug`と`cmake --build --preset debug`でファームウェアへの組込みを確認する。

## 未決定事項

- `app_controller`が副作用の失敗をどのUIモデルとLED表示へ反映するか。
