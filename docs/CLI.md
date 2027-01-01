# CLI

[← FlintEngine](../README.md)

リポジトリ直下の PowerShell で実行します。<br>
以下の例で cli.exe を直接呼び出す場合は、実行ファイルのディレクトリを PATH に追加してください。

## UI の検証

```powershell
$bin = "./out/build/windows-x64/bin/Debug"
& "$bin/cli.exe" --help
& "$bin/cli.exe" ui check ./assets/editor/Workspace.fview
& "$bin/cli.exe" ui tree
```

`ui check` は UI の構文、ドックの構造、メニューコマンドを Editor と共通の処理で検証します。<br>
`ui tree` は検証後に要素名、ID、クラスを階層表示します。<br>
ファイル省略時は Editor と同じレイアウトを読みます。終了コードは成功が 0、<br>
読み込み・検証エラーが 1、引数エラーが 2 です。エラーは標準エラー出力に書き込みます。

## CLI の対話モード

`cli.exe` をダブルクリックして専用のコンソールが開くと、入力待ちになります。<br>
既存のターミナルからは `cli.exe --interactive` で起動します。下の例では `flint>` の右側を入力します。

```text
flint> help
flint> command list
flint> ui check
flint> scene check "D:\My Project\main.flint"
flint> exit
```

パスは作業ディレクトリ基準です。終了には quit も使えます。Windows のシェルコマンドは実行しません。<br>
既存シェル内や入出力のリダイレクト時に引数なしで起動すると、ヘルプを表示して終了します。

## コマンドの実行

`cli.exe command list` は登録 ID と操作の種別（query / edit / window）を表示します。<br>
`cli.exe command run ui-tree` と `cli.exe ui tree` は同じ処理です。<br>
バッチコマンドは `editor.exe` と `cli.exe` で共通です。引数なしの Editor は GUI を開きます。<br>
Windows の GUI 実行ファイルで出力や終了を待つ場合はパイプやプロセスのリダイレクトを使います。<br>
query は `command run ID [file]`、edit は `scene edit 入力 出力 ID...` を使います。<br>
window は開いている画面を必要とする操作です。起動中の Editor への接続は行いません。

## シーンの編集と検証

例として `cli.exe scene edit projects/Cube/Cube.flint copy.flint create create-child duplicate undo` は、<br>
読み込んだシーンの選択状態から順に編集し、全操作の成功後に新規ファイルを作ります。<br>
既存ファイルの上書きは拒否します。undo と redo の履歴はその実行中に限ります。<br>
編集には create、create-child、duplicate、delete、 reset、undo、redo のほか、 `select ID`、<br>
`position X Y Z`、`rotation X Y Z`、 `scale X Y Z`、 `add-component 名前`、`remove-component 名前` が使えます。<br>
座標は親に対するローカル値です。

```powershell
cli.exe scene edit projects/Shapes2D/Shapes2D.flint child.flint `
    select square create-child position 1 0 0 add-component Circle `
    add-component "Player Tag"
cli.exe scene inspect child.flint
```

inspect は選択 ID と各エンティティの ID、親 ID、コンポーネント一覧、<br>
ローカル変換、列優先の worldMatrix（位置は添字 12〜14）を JSON で返します。<br>
上の例では親の X 座標が -4.2、倍率が 4.4 なので子のワールド X 座標は約 0.2 です。<br>
単一の軸だけ変更する場合は `set-property Transform 項目名 値` を使います。<br>
`scene inspect` の `properties.Transform` にキー（key）、型（type）、Inspector の操作刻み（step）が<br>
並びます。step は入力値を制限しません。たとえば次の操作は Y と Z を維持します。

```powershell
cli.exe scene edit child.flint moved.flint select square set-property Transform positionX 2.25
```

Transform は全エンティティに必須です。定義のない名前もタグとして保存できます。

## コマンド定義

[assets/command](../assets/command) 直下の UTF-8 の *.command ファイルに、1 行につき「ID 操作名」を書きます。<br>
例えば `outline UITree` を追加すると次回の `cli.exe command run outline` で UI ツリーを出力できます。<br>
Editor では Workspace.fview の @ command に ID を指定します。<br>
既存のキー割り当ては ID を維持すると引き継げます。空行と # で始まる行は無視します。<br>
ID は英小文字、数字、ハイフンのみです。show- はパネル用に予約しています。<br>
重複、未知の操作名、余分な引数は読み込みエラーです。<br>
操作名は Actions.h の操作一覧に限定します。新規の処理には C++ 実装が必要です。<br>
実行ファイル隣の assets/command が存在する場合はそのディレクトリを優先します。
