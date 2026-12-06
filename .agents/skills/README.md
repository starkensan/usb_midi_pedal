# Skills

プロジェクト固有スキルは、このディレクトリの直下へスキルごとのディレクトリを作成して配置します。

```text
skills/
└── <skill-name>/
    ├── SKILL.md
    ├── scripts/       必要な場合のみ
    ├── references/    必要な場合のみ
    └── assets/        必要な場合のみ
```

| スキル | 用途 |
| --- | --- |
| [Development](development/SKILL.md) | 設計承認を伴う機能開発 |
| [Bugfix](bugfix/SKILL.md) | 不具合の再現、修正、回帰検証 |
| [Design](design/SKILL.md) | 設計案の比較と提案 |
| [Review](review/SKILL.md) | 独立レビュー |

リポジトリを信頼済みとして新しいCodexセッションを開き、依頼に `$development`、`$bugfix`、`$design`、`$review` を添えるとスキルを指定できます。認証にはChatGPTアカウントを利用できます。サブエージェントは親セッションの権限を引き継ぎます。
