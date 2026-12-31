# Codex と MCP

[← FlintEngine](../README.md)

Windows でリポジトリ直下から実行します。[MCP の設計とツール仕様](MCP.md)も参照してください。

```powershell
./Setup.ps1 -Build -App MCP -Configuration Release
$server = (Resolve-Path ./out/build/windows-x64/bin/Release/flint-mcp.exe).Path
codex mcp add flint -- $server (Get-Location).Path
codex mcp get flint
```

新しいセッションで「flint で Cube のシーンを調べて」と依頼できます。C++ サーバーが標準入出力で通信し、<br>
保存済みのファイルを操作します。Node.js、CLI、起動中の Editor は不要です。

- `list_projects`、`version`、`commands` でプロジェクトとワールド、バージョン、コマンドを確認できます。
- `scene_check`、`scene_inspect` はリポジトリ相対の `path` を受け取ります。<br>
  `ui_check`、`ui_tree` は `.fview` の `path` を省略できます。

## scene_edit でコピーを作成する

`scene_edit` は既存ディレクトリに新規コピーを作成します。ワールドの出力には `.fworld` を使います。

```json
{
  "path": "projects/Cube/Cube.flint",
  "output": "out/moved.flint",
  "edits": ["select", "cube", "position", "1", "0", "5"]
}
```
