# エージェント向け開発ガイド

## プロジェクト概要

このリポジトリは、Pimoroni Tiny 2040（RP2040）を使用したUSB/DIN MIDIフットペダルのファームウェアです。

- 実装言語：C11
- ビルドシステム：CMakeおよびNinja
- SDK：Raspberry Pi Pico SDK 2.3.0
- RTOS：FreeRTOS Kernel V11.3.0（単一コア構成）
- 主な機能：フットスイッチ6個、EXPペダル1個、128 × 64 I2C OLED、RGB LED、プリセット保存、USB MIDI、DIN MIDI OUT

## 参照ドキュメント

作業前に、変更内容に応じて次のドキュメントを確認してください。

- `README.md`：プロジェクト概要、セットアップ、ビルド方法
- `docs/README.md`：設計ドキュメントの一覧と記述方針
- `docs/designs/architecture.md`：ディレクトリ構成、各層の責務、依存関係
- `docs/rules/README.md`：実装、検証、ドキュメント、GitHub運用の作業ルール

実装と仕様が変わる場合は、関連するドキュメントも同時に更新してください。

## アーキテクチャ

- 製品固有の制御、FreeRTOSタスク、状態管理は`src/app/`へ配置します。
- ハードウェア非依存の処理とデータ型は`src/lib/`へ配置します。
- Pico SDKやデバイスへ依存する処理は`src/drivers/`へ配置します。
- 基板固有のピン割り当てと初期化は`src/board/`へ配置します。
- `lib`から`app`およびPico SDKへ依存させないでください。`lib`から`drivers`への依存は許可します。FreeRTOSへの依存は、FreeRTOS機能を抽象化する`lib/rtos_wrapper`内に限定します。
- Pico SDK APIは原則として`drivers`と`board`の内部に閉じ込めてください。
- Pico SDKとFreeRTOS Kernelは`external/`のGit submoduleとして管理し、直接編集しないでください。

## 作業ルール

新たな変更作業は、次のフローに従って進めてください。

```mermaid
flowchart TD
    start([作業開始]) --> select[作業内容を確認]
    select --> rules[AGENTS.mdの対応表から\n適用ルールを確認]
    rules --> change{リポジトリを\n変更するか}
    change -- いいえ --> report([結果を報告])
    change -- はい --> issue_permission{Issue作成について\nユーザー確認済みか}
    issue_permission -- いいえ --> ask_issue[ユーザーへ確認]
    ask_issue --> issue_permission
    issue_permission -- はい --> issue[GitHub Issueを作成]
    issue --> branch[origin/developから\nfeature-xxxxブランチを作成]
    branch --> design_needed{新機能・新モジュール・\n公開データ型を実装するか}
    design_needed -- はい --> design[設計ドキュメントを\n作成または更新]
    design --> work[実装・設定・文書を変更]
    design_needed -- いいえ --> work
    work --> source{ソースコードを\n変更したか}
    source -- はい --> verify[Debugビルドと\nすべてのテストを実行]
    source -- いいえ --> review[差分と適用ルールを確認]
    verify --> pass{ビルドとテストが\n成功したか}
    pass -- いいえ --> fix[原因を修正]
    fix --> verify
    pass -- はい --> review
    review --> commit_permission{コミットを\n依頼されたか}
    commit_permission -- いいえ --> report
    commit_permission -- はい --> commit[refs #Issue番号付きで\nコミット]
    commit --> remote_permission{push・PR作成について\nユーザー確認済みか}
    remote_permission -- いいえ --> ask_remote[ユーザーへ確認]
    ask_remote --> remote_permission
    remote_permission -- はい --> push[作業ブランチをpush]
    push --> pr[develop向けPRを作成]
    pr --> merge[PRがdevelopへマージ]
    merge --> close[Actionsが対応Issueを\n自動クローズ]
    close --> report
```

作業を始める前に、該当する行のルールをすべて確認してください。

| 作業内容 | 確認するルール |
| --- | --- |
| CまたはFreeRTOSのソースコードを変更する | [実装規約](docs/rules/implementation.md)、[ビルドと検証](docs/rules/build_and_test.md)、[ドキュメント規約](docs/rules/documentation.md)、[Git規約](docs/rules/git.md)、[GitHub IssueとPull Requestの運用](docs/rules/github.md) |
| CMake、ビルドスクリプト、SDKやツールチェーンの設定を変更する | [ビルドと検証](docs/rules/build_and_test.md)、[Git規約](docs/rules/git.md)、[GitHub IssueとPull Requestの運用](docs/rules/github.md) |
| 設計書、README、作業ルールなどのドキュメントを変更する | [ドキュメント規約](docs/rules/documentation.md)、[Git規約](docs/rules/git.md)、[GitHub IssueとPull Requestの運用](docs/rules/github.md) |
| コミット、履歴の書き換え、ブランチ操作を行う | [Git規約](docs/rules/git.md)、[GitHub IssueとPull Requestの運用](docs/rules/github.md) |
| Issue、Pull Request、pushなどGitHub上の操作を行う | [GitHub IssueとPull Requestの運用](docs/rules/github.md) |

複数の作業内容に該当する場合は、該当するすべてのルールを適用してください。

## Codexでの作業分担

親エージェントがユーザー対応、作業規模の判定、作業の分解と依存順、委譲と進捗管理、差分の統合、検証結果の確認、承認依頼、最終報告を担当します。変更時は上記の作業ルールを適用してください。

| 規模 | 目安と担当 |
| --- | --- |
| Small | 質問、事実確認のための読み取り調査、局所的で影響の明確な修正は親が直接処理する。 |
| Medium | 既存設計の範囲で実装や回帰検証が必要なら、Developer、Tester、Reviewerから必要な担当だけに委譲する。 |
| Large | 新機能、責務や公開インターフェースの変更、複数層にまたがる変更は、Architectを含む [Development](.agents/skills/development/SKILL.md) で進める。 |

不具合修正には [Bugfix](.agents/skills/bugfix/SKILL.md)、設計提案には [Design](.agents/skills/design/SKILL.md)、独立レビューには [Review](.agents/skills/review/SKILL.md) を使用します。スキルが委譲を必須とする工程では、作業規模にかかわらず指定された役割を使います。

- 委譲時は目的、必要な背景と入力、担当範囲、制約、成果物と完了条件を渡します。関連ファイルと差分を指定し、会話全体の引き継ぎは必要な場合に限ります。
- 独立した作業だけを必要最小限のエージェント数で並行し、依存する作業は先行結果を確認してから開始します。編集担当ごとにファイルを割り当て、同一ファイルの並行編集を禁止します。競合調整と成果物の統合は親が担当します。空き枠が足りない場合は、結果を回収済みのスレッドを閉じます。
- 委譲は原則として親から行います。サブエージェントは、範囲の追加や別ロールの作業が必要になったら親へ依頼します。ユーザー承認とリモート操作は親が扱います。
- 成果は親への報告にまとめ、将来の開発で参照する情報だけを該当する文書に残します。

## プロジェクト固有スキル

プロジェクト固有のスキルは`.agents/skills/<skill-name>/SKILL.md`へ配置します。追加方法は`.agents/README.md`を参照してください。
