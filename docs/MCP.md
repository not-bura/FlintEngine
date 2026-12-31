# FlintEngine MCP サーバー

## 目的と境界

AI クライアントが保存済みのプロジェクトを調査し、変更を別ファイルへ書き出せるようにする。<br>
Windows x64 のローカル利用を対象に、クライアントがワークスペースごとに 1 プロセスを起動する。<br>
起動時に与えたディレクトリを基準にするため、クライアントの作業ディレクトリには依存しない。

```text
Codex ── stdio ── MCPProtocol ── Presentation/MCP ──┐
CLI ───────────── Presentation/CLI ────────────────┴─ Presentation/Shared ─┐
Editor ────────── Presentation/Editor ────────────────────────────────────┴─ Application/Editor
                                                                              └─ SceneSession
```

- [MCPProtocol](../src/Presentation/MCP/Server.h) は JSON-RPC の解釈、バージョン判定、ツール登録、入力スキーマ生成、<br>
  検証と応答を担当する。入出力は `Serve`、1 件の処理は `Server::Handle` に分ける。<br>
  JSON の解析と出力には Windows SDK の Windows.Data.Json を使う。
- [Presentation/MCP](../src/Presentation/MCP/Tools.cpp) が公開する操作を明示的に選び、検証済みの引数をエンジンの文字列とパスに変換する。<br>
  CLI のプロセス起動やシェル展開は行わない。
- [Presentation/Shared](../src/Presentation/Shared/Operations.cpp) が CLI と MCP の照会、編集トークンの解釈、レポート出力を共有する。<br>
  出力先は呼び出し側から渡し、標準出力に診断文を混ぜない。
- 編集の意味と履歴は [ApplyEdit](../src/Application/Editor/Actions.cpp) と [SceneSession](../src/Application/Editor/SceneSession.h) に集約する。<br>
  各リクエストでファイルからセッションを復元する。選択と Undo 履歴は同じ `scene_edit` 内で有効。

## ビルドと接続

Visual Studio の C++ と CMake を使う。<br>
単独ビルドに Vulkan SDK、Node.js、cli.exe は不要。リポジトリ直下で実行する。

```powershell
./Setup.ps1 -Build -App MCP -Configuration Release
$root = (Get-Location).Path
$server = (Resolve-Path ./out/build/windows-x64/bin/Release/flint-mcp.exe).Path
codex mcp add flint -- $server $root
codex mcp get flint
```

登録後は新しいセッションを開く。以前の Node.js 版から移行する場合も同じ名前で登録する。<br>
配布時は [インストール手順](architecture.md#配布と検証) で MCP コンポーネントを配置し、実行ファイルの隣に assets を保つ。<br>
サーバー実行中に Windows が exe をロックする場合は接続を終了してから更新する。

## 通信

UTF-8 の JSON-RPC 2.0 を 1 行 1 メッセージで送受信する。要求を順に処理し、応答ごとに flush する。<br>
通知には応答せず、標準入力の EOF で終了する。診断は標準エラー出力に送る。

| クライアント | 接続方法 |
| --- | --- |
| [2026-07-28](https://modelcontextprotocol.io/specification/2026-07-28/basic/versioning) | 各要求の `params._meta` に `io.modelcontextprotocol/protocolVersion` と `io.modelcontextprotocol/clientCapabilities` を指定。機能照会は `server/discover` |
| [2025-11-25](https://modelcontextprotocol.io/specification/2025-11-25/basic/lifecycle)、2025-06-18、2025-03-26、2024-11-05 | `initialize` の応答後に `notifications/initialized` を送る。未対応版を提示した場合は 2025-11-25 を提案 |

共通の操作は `ping`、`tools/list`、`tools/call`。ツール実行は直列で、開始間隔は最低 10 ms。<br>
[Tools](https://modelcontextprotocol.io/specification/2026-07-28/server/tools) のみ公開する。HTTP、Resources、Prompts、進捗通知、キャンセル、起動中の Editor との同期は対象外。

### 呼び出し例

次の 3 行を標準入力へ送ると、初期化とシーン検証の 2 件の応答が返る。

```jsonl
{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-11-25","clientInfo":{"name":"example","version":"1"},"capabilities":{}}}
{"jsonrpc":"2.0","method":"notifications/initialized"}
{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"scene_check","arguments":{"path":"projects/Cube/Cube.flint"}}}
```

## ツール

| 名前 | 引数 | 返す内容 |
| --- | --- | --- |
| `list_projects` | なし | projects 以下の .flint と .fworld の相対パス一覧 |
| `version` | なし | エンジンと言語、ファイル形式のバージョン |
| `commands` | なし | 操作 ID と query / edit / window の種別 |
| `scene_check` | path | 検証結果のバージョンとオブジェクト数 |
| `scene_inspect` | path | 選択、エンティティ、コンポーネント、プロパティ、変換行列 |
| `scene_edit` | path, output, edits | 新しいコピーのオブジェクト数とレポートバージョン |
| `ui_check` | path 省略可 | レイアウト、メニュー、ドック検証と要素数 |
| `ui_tree` | path 省略可 | UI 要素の階層 |

`result.content[0].text` にテキストを返す。scene 系の成功結果は JSON 文字列。<br>
パスはワークスペース相対で、絶対パスと親への移動を拒否する。<br>
UI の既定値は Workspace.fview。プロジェクト指定時は [起動ワールド](Worlds.md) を解決する。<br>
信頼できるローカルプロジェクトを対象とし、プロセスの OS 権限は呼び出し元と同じ。

唯一の書き込み操作は `scene_edit`。下の例では cube を選択し、座標を変更して別ファイルへ保存する。

```json
{"path":"projects/Cube/Cube.flint","output":"out/moved.flint","edits":["select","cube","position","1","0","5"]}
```

- edits は空でない文字列の配列で、数値も文字列にする。<br>
  操作 ID に続けて必要な引数を並べる。edit 種別だけを許可する。
- 出力先は既存ディレクトリの新規ファイルに限る。World の保存には .fworld が必要。<br>
  全操作の成功後に ProjectFiles が置換禁止で保存する。失敗時は入力ファイルを保持する。
- JSON 解析失敗は -32700、要求形式は -32600、不明なメソッドは -32601、<br>
  不明なツールや不正な引数オブジェクトは -32602、未対応の新方式バージョンは -32022。<br>
  個別フィールドの検証や操作の失敗は `result.isError = true` と理由を返す。

## 拡張と検証

新規ツールは `RegisterTools` に名前、説明、フィールド、ハンドラーを登録する。<br>
変更を伴う場合は readOnly を false にする。現状のフィールドは文字列と文字列配列に限定する。<br>
型を増やす場合はスキーマ生成と検証を同時に拡張する。<br>
新しい編集操作は先に Application の Action と ApplyEdit に追加する。

```powershell
./Setup.ps1 -Build -App MCP
ctest --test-dir out/build/windows-x64/obj -C Debug -R MCPStdio --output-on-failure
```

[MCPStdio](../tests/MCP.cmake) は一時ワークスペースと実際の exe で、両方式の接続、全ツール、<br>
コピーの読み戻し、上書き拒否、不正な要求からの復帰を検査する。
