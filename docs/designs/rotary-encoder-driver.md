# ロータリーエンコーダードライバ設計

## 概要

対応 Issue は #94。Pi_Pedal の回転と押し込みボタンのポーリング API を C11 に移植する。

## 責務と依存関係

ドライバはボードのピン定義を使い、GP27（A 相）、GP29（B 相）、GP5（押し込みボタン）をプルアップ入力に設定する。GPIO と単調時刻の取得には Pico SDK を使う。入力判定は `lib/input` に置き、サンプルと時刻で駆動する。

## 公開インターフェース

呼び出し側は `rotary_encoder_init()` で初期化し、`rotary_encoder_attach_rotary_callback()` と `rotary_encoder_attach_switch_callback()` で必要なコールバックを登録する。回転は `rotary_encoder_check_encoder()`、ボタンは `rotary_encoder_check_switch()` でポーリングする。コールバックはポーリング呼び出し中に実行する。初期化後の各操作は同じタスクから行う。

`rotary_encoder_is_switch_pressed()` は直近のポーリングで確定したボタンの押下状態を返す。短押し・長押しの分類とUIへの配送は入力タスクが担当する。[OLED画面と設定UI](display-ui.md)

回転では方向（右 +1、左 −1）と更新後の累積カウントを通知する。方向は初期値 0 で、最後に検出した方向を保持する。カウントは取得、設定、ゼロクリアできる。カウントは符号付き 32 ビットで、範囲の端に達すると飽和する。

回転判定は A/B の `10 → 00` と `01 → 00` を使い、既定のデバウンス時間は 1 ms とする。両相が同時に変化したサンプルからは回転を判定しない。押し込みボタンは active-low とし、既定 100 ms のデバウンスを経た押下後の解放で通知する。

## 処理フロー

```mermaid
sequenceDiagram
    participant Caller as 呼び出し側
    participant Driver as GPIOドライバ
    participant Input as 入力判定
    Caller->>Driver: 回転またはボタンをポーリング
    Driver->>Input: GPIOレベルと時刻
    Input-->>Driver: 判定結果
    opt 回転またはボタン解放を検出しコールバックが登録済み
        Driver-->>Caller: コールバックを実行
    end
```

## 検証方法

両方向の回転、無効な遷移、チャタリング、ボタン解放時の通知およびカウント操作をホストで検証する。Debug ビルドと全ホストテストを実行する。実機では回転方向、クリックあたりの通知数、押し込みボタンの解放通知を確認する。
