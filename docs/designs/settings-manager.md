# 設定管理モジュール設計

## 概要

- 状態：実装済み
- 対応Issue：#104
- App Controller が本体共通設定と10件のプリセットの確定済みデータと編集用コピーを管理する。

## 責務と依存関係

```mermaid
flowchart LR
    controller["App Controller"] --> manager["設定管理"]
    manager --> model["設定データ型・値検証"]
    manager --> save["呼び出し元が提供する保存コールバック"]
    controller --> runtime["Runtime"]
```

設定データ型と検証は `lib/preset` に配置する。管理インスタンスは App Controller が静的に所有し、同じタスクから直列に操作する。保存形式と2スロットの更新は保存コールバックの実装側が担当する。

## 公開インターフェース

- `settings_manager_init` は起動時に有効な設定をコピーする。設定が未保存または無効なら初期値を使う。
- `settings_manager_get_committed` と `settings_manager_get_draft` はインスタンスが所有する読み取り専用の参照を返す。
- `settings_manager_set_device` と `settings_manager_set_preset` は検証後に編集用コピーを更新する。プリセット番号は1〜10とする。
- `settings_manager_discard` は編集用コピーを確定済み設定に戻す。
- `settings_manager_save` は編集用コピーを保存し、成功時に確定する。失敗時は両方のコピーを保持する。
- `settings_manager_factory_reset` は初期値を保存し、成功時に両方のコピーを初期値へ戻す。失敗時はリセット前の編集内容を保持する。
- 保存コールバックは処理中だけ設定を参照できる。既存の保存済みデータを維持できる方法で同期保存し、結果を `error_code_t` で返す。コールバック未指定の場合、保存操作は `ERROR_CODE_NOT_READY` を返す。

## データ設計

設定の構成と初期値は [Runtimeアーキテクチャ](runtime-architecture.md) に従う。MIDIデータ値は0〜127、チャンネルは1〜16、EXPのMIDI最小値は最大値以下、ADCキャリブレーション最小値は最大値未満とする。ADC値は µV 単位の `uint32_t` で表現する。プリセット選択と演奏時の状態は App Controller と Runtime が管理する。

## 処理フロー

```mermaid
flowchart LR
    init["起動時に確定済み設定と編集用コピーを初期化"] --> edit["値を検証して編集用コピーを更新"]
    edit --> save["保存コールバックを実行"]
    save -->|"成功"| commit["保存した内容を確定"]
    save -->|"失敗"| edit
    edit --> discard["編集用コピーを確定済み設定に戻す"]
```

## 検証方法

ホスト単体テストで初期値、不正値の拒否、上限のプリセット編集、保存、破棄、工場出荷状態リセット、および保存失敗時のコピー保持を確認する。App Controller のテストで起動時に Preset 1 の初期設定が Runtime に渡ることを確認する。
