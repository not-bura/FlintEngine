# バージョン

[← FlintEngine](../README.md)

`cli.exe --version` で本体、言語、アセンブリ、プロジェクト、ネイティブ ABI、シーンレポート、<br>
ショートカット設定の各バージョンを確認できます。`fscript.exe --version` はネイティブ ABI も表示します。<br>
[共通の Version 型](../src/Domain/Version.h) は Major・Minor・Patch をそれぞれ 16・16・32 ビットで保持します。

シーンの check / edit / inspect は JSON の version に文字列 "0.1.0" を出力します。<br>
ショートカットの割り当ては `FlintShortcuts 0.1.0`、個人の有効・無効設定は `FlintShortcutUser 0.1.0` で<br>
始まります。読み込みは現行版との完全一致が必要です。旧設定は自動移行しません。

Editor と Player は FlintProject 0.1.0 専用です。<br>
コンポーネントやプロパティがない場合も件数を 0 として保存します。旧形式のプロジェクトは読み込めません。
