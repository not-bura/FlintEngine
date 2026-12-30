# FlintEngine
Windows の通常構成は編集用の `editor.exe` と自動化用の `cli.exe`、AI 連携用の `flint-mcp.exe` です。Vulkan 描画デモは任意の `Samples.exe`、Android は Gradle でビルドします。

[ツールの依存関係・機能追加・配布方法](docs/architecture.md)

[プロジェクトと World の保存形式・WorldComponent](docs/Worlds.md)

[ブランチ運用とリリース手順](docs/Branching.md)

[FTexture の変換方法とファイル仕様](docs/FTexture.md)

## Windows クイックスタート

Visual Studio 2026 の C++ デスクトップ開発と CMake ツールを導入し、リポジトリ直下で実行します。既定の Editor は Vulkan SDK を使用します。実行には Vulkan 1.3 と Dynamic Rendering に対応した GPU とドライバーが必要です。CLI または MCP 単独のビルドには Vulkan SDK は不要です。

```powershell
./Setup.ps1 -Build
$bin = "./out/build/windows-x64/bin/Debug"
& "$bin/cli.exe" ui check
& "$bin/editor.exe"
```

| 操作 | コマンド |
| --- | --- |
| Editor だけ | `./Setup.ps1 -Build -App Editor` |
| 2D Player | `./Setup.ps1 -Build -App Player -Configuration Release` |
| サンプル対応 Player | `./Setup.ps1 -Build -App Player -PlayerProfile Scene -Configuration Release` |
| CLI だけ | `./Setup.ps1 -Build -App CLI` |
| MCP だけ | `./Setup.ps1 -Build -App MCP` |
| 通常構成の Release | `./Setup.ps1 -Build -Configuration Release` |
| 全ターゲットのビルドとテスト | `./Setup.ps1 -Test` |
| Vulkan サンプルもビルド | `./Setup.ps1 -Build -Samples` |

`-Test` は Editor、CLI、MCP、Player とテストをビルドして CTest を実行します。`-App` は通常の Windows ビルド対象を絞るオプションです。`-Samples` を省いて再構成するとサンプルが外れます。

### Codex から MCP で操作する

Windows でリポジトリ直下から実行します。[MCP の設計とツール仕様](docs/MCP.md)も参照してください。

```powershell
./Setup.ps1 -Build -App MCP -Configuration Release
$server = (Resolve-Path ./out/build/windows-x64/bin/Release/flint-mcp.exe).Path
codex mcp add flint -- $server (Get-Location).Path
codex mcp get flint
```

新しいセッションで「flint で Cube のシーンを調べて」と依頼できます。
C++ サーバーが標準入出力で通信し、保存済みのファイルを操作します。Node.js、CLI、起動中の Editor は不要です。

- `list_projects`、`version`、`commands` でプロジェクトとワールド、バージョン、コマンドを確認できます。
- `scene_check`、`scene_inspect` はリポジトリ相対の `path` を受け取ります。`ui_check`、`ui_tree` は `.fview` の `path` を省略できます。
- `scene_edit` は既存ディレクトリに新規コピーを作成します。ワールドの出力には `.fworld` を使います。

```json
{"path":"projects/Cube/Cube.flint","output":"out/moved.flint","edits":["select","cube","position","1","0","5"]}
```

### CLI の対話モード

`cli.exe` をダブルクリックして専用のコンソールが開くと、入力待ちになります。
既存のターミナルからは `cli.exe --interactive` で起動します。下の例では `flint>` の右側を入力します。

```text
flint> help
flint> command list
flint> ui check
flint> scene check "D:\My Game\main.flint"
flint> exit
```

パスは作業ディレクトリ基準です。終了には quit も使えます。Windows のシェルコマンドは実行しません。
既存シェル内や入出力のリダイレクト時に引数なしで起動すると、ヘルプを表示して終了します。

### Player の配布

File → Build... でドッキング可能な Build パネルを開きます。各設定をクリックして切り替え、Build で保存済みのプロジェクトをビルドします。出力先は `out/dist/<プロジェクト名>/<Player>/<モード>/` です。同名のプロジェクトは出力先を共有します。ソースツリーと各プラットフォームのビルド環境が必要です。

- Windows x64 は Release 版です。Graphics API は Vulkan が既定です。クリックすると DirectX 11 と OpenGL 4.5 に切り替わり、出力先の末尾に `DirectX` または `OpenGL` が付きます。プロジェクトの `Shaders/flat.fshader` と `Shaders/mesh.fshader` を自動変換します。[環境別のビルド手順と対応範囲](docs/FShader.md) を参照してください。Scene は Interpreter、JIT、AOT、2D はさらに Off を選べます。Scene の AOT はプロジェクトと同じフォルダの Game.fscript を player.exe に組み込みます。2D のスクリプトには同じフォルダの Game.fscript と BackgroundBlue が必要です。AOT は信頼できるコードにのみ使用してください。
- Android は現在のプロジェクトを assets/main.flint として Debug APK に含め、OpenGL ES 3.0 で 2D と 3D を描画します。シーンの更新には Interpreter または AOT、スクリプトなしなら Off を選べます。初回の SDK セットアップは事前に済ませてください。
- macOS は Mac 上の CMake ビルドで Metal 用シェーダーと Player.app を生成します。

既定の `2D` は Rectangle、Triangle、Circle と Camera を描画します。
それ以外の要素は読み飛ばし、描画できる図形がない場合はエラーになります。Vulkan の 2D 専用描画モジュールは 3D 用シェーダーを含みません。
`Scene` は [FlintScript によるシーンの一括ビルド](docs/ScenePrograms.md) に対応します。Windows 版で Vulkan を選択した場合は Vulkan 1.3 が必要です。

```powershell
./Setup.ps1 -Build -App Player -Configuration Release
./out/build/windows-x64/obj/player/Release/player.exe
cmake --install out/build/windows-x64/obj --config Release --component Player --prefix out/dist/player
```

配布時は `player.exe` と `main.flint` に加え、Scene 構成では `Scenes` フォルダも含めます。初期シーンは Shapes2D です。
別のシーンは `player.exe path/to/game.flint` で指定するか、CMake の `FLINT_PLAYER_SCENE` に設定します。
ビルド先の main.flint は Player のビルド時に更新されるため、編集には元のファイルを使います。
`--smoke` を先頭に指定すると非表示でフレームを描画し、成功時に終了値 0 を返します。

### バージョン

`cli.exe --version` で本体、言語、アセンブリ、プロジェクト、ネイティブ ABI、シーンレポート、ショートカット設定の各バージョンを確認できます。`fscript.exe --version` はネイティブ ABI も表示します。[共通の Version 型](src/Domain/Version.h) は Major・Minor・Patch をそれぞれ 16・16・32 ビットで保持します。

シーンの check / edit / inspect は JSON の version に文字列 "0.1.0" を出力します。ショートカットの割り当ては `FlintShortcuts 0.1.0`、個人の有効・無効設定は `FlintShortcutUser 0.1.0` で始まります。読み込みは現行版との完全一致が必要です。旧設定は自動移行しません。

### コマンド定義

`cli.exe command list` は登録 ID と操作の種別（query / edit / window）を表示します。
`cli.exe command run ui-tree` と `cli.exe ui tree` は同じ処理です。
バッチコマンドは `editor.exe` と `cli.exe` で共通です。引数なしの Editor は GUI を開きます。
Windows の GUI 実行ファイルで出力や終了を待つ場合はパイプやプロセスのリダイレクトを使います。
query は `command run ID [file]`、edit は `scene edit 入力 出力 ID...` を使います。
window は開いている画面を必要とする操作です。起動中の Editor への接続は行いません。

例として `cli.exe scene edit projects/Cube/Cube.flint copy.flint create create-child duplicate undo` は、
読み込んだシーンの選択状態から順に編集し、全操作の成功後に新規ファイルを作ります。
既存ファイルの上書きは拒否します。undo と redo の履歴はその実行中に限ります。
編集には create、create-child、duplicate、delete、reset、undo、redo のほか、
`select ID`、`position X Y Z`、`rotation X Y Z`、`scale X Y Z`、
`add-component 名前`、`remove-component 名前` が使えます。座標は親に対するローカル値です。

```powershell
cli.exe scene edit projects/Shapes2D/Shapes2D.flint child.flint select square create-child position 1 0 0 add-component Circle add-component "Player Tag"
cli.exe scene inspect child.flint
```

inspect は選択 ID と各エンティティの ID、親 ID、コンポーネント一覧、ローカル変換、
列優先の worldMatrix（位置は添字 12〜14）を JSON で返します。上の例では親の X 座標が -4.2、
倍率が 4.4 なので子のワールド X 座標は約 0.2 です。
単一の軸だけ変更する場合は `set-property Transform 項目名 値` を使います。
`scene inspect` の `properties.Transform` にキー（key）、型（type）、Inspector の操作刻み（step）が並びます。
step は入力値を制限しません。たとえば次の操作は Y と Z を維持します。

```powershell
cli.exe scene edit child.flint moved.flint select square set-property Transform positionX 2.25
```

Transform は全エンティティに必須です。定義のない名前もタグとして保存できます。

### 独自コンポーネント

`assets/component/Health.component` のように UTF-8 のファイルを置きます。拡張子を除いたファイル名がコンポーネント名になります。実行ファイル隣の assets/component を優先し、変更は次回起動時に反映します。

```text
# key type default min max label
points int 100 0 1000 "Hit points"
regen float 0 0 100 "Regen per second"
invincible bool 0 0 1 "Invincible"
```

キー、型、初期値、最小値、最大値、表示名の順です。int は整数、float は単精度、bool は 0 または 1 を入力します。範囲は両端を含み、±10000000 以内です。1 エンティティにつき合計 256 項目まで保存できます。

```powershell
cli.exe scene edit projects/Cube/Cube.flint hero.flint select cube add-component Health set-property Health points 75
cli.exe scene inspect hero.flint
```

JSON の `properties.Health` に定義、`entities[].values` にコンポーネント名・キー・数値を返します。Editor のコンソールでは `select cube`、`add-component Health`、`set-property Health points 75` を1行ずつ実行できます。Inspector は Next で項目を切り替え、値をクリックして入力し Enter で確定します。

追加時に初期値を保存します。未保存の項目には定義の初期値を表示し、既存値は定義を変更・削除しても保持します。コンポーネントを削除すると対応する値も削除されます。定義は編集用で、回復などのゲーム処理は別途実装が必要です。

Editor と Player は FlintProject 0.1.0 専用です。コンポーネントやプロパティがない場合も件数を 0 として保存します。旧形式のプロジェクトは読み込めません。

MSVC の Release は編集系ターゲットでサイズ最適化を有効にします。速度優先の比較には CMake で `-DFLINT_COMPACT_TOOLS=OFF` を指定します。

[assets/command](assets/command) 直下の UTF-8 の *.command ファイルに、1 行につき「ID 操作名」を書きます。
例えば `outline UITree` を追加すると次回の `cli.exe command run outline` で UI ツリーを出力できます。
Editor では Workspace.fview の @ command に ID を指定します。既存のキー割り当ては ID を維持すると引き継げます。
空行と # で始まる行は無視します。ID は英小文字、数字、ハイフンのみです。show- はパネル用に予約しています。
重複、未知の操作名、余分な引数は読み込みエラーです。操作名は Actions.h の操作一覧に限定します。
新規の処理には C++ 実装が必要です。実行ファイル隣の assets/command が存在する場合はそのディレクトリを優先します。

### 編集処理の計測

`cmake --build out/build/windows-x64/obj --config Release --target EditorBenchmark` で計測用ターゲットをビルドし、
`./out/build/windows-x64/obj/tests/Release/EditorBenchmark.exe` を実行します。各列は 1 回あたりの平均時間（µs）です。

1. ウィンドウ幅を変えたワークスペースの再配置
2. 128 オブジェクトのシーンをメモリ上のテキストから検証・復元
3. 変更のないシーンの Snapshot 取得と内容比較
4. 選択を交互に変更した後のシーンの文字列化
5. 再生セッションの作成（履歴なし、データ共有）
6. 再生セッションの作成と初回の位置変更（配列のコピーを含む）

同じマシンで他のビルドが終了してから各構成を交互に実行し、複数回の中央値を比較します。
ディスク読み込み、GPU 描画、アプリの起動時間は含みません。
`FLINT_COMPACT_TOOLS=ON` のときに `FLINT_FAST_EDITING=ON` を併用すると、UI とレイアウト、シーン処理に速度優先の設定を適用できます。

### CLI

```powershell
& "$bin/cli.exe" --help
& "$bin/cli.exe" ui check ./assets/editor/Workspace.fview
& "$bin/cli.exe" ui tree
```

`ui check` は UI の構文、ドックの構造、メニューコマンドを Editor と共通の処理で検証します。`ui tree` は検証後に要素名、ID、クラスを階層表示します。ファイル省略時は Editor と同じレイアウトを読みます。終了コードは成功が 0、読み込み・検証エラーが 1、引数エラーが 2 です。エラーは標準エラー出力に書き込みます。

## Flint Editor（Windows x64）

下記のセットアップ後、PowerShell で実行します。Win32 でウィンドウを管理し、Vulkan で UI を描画します。文字の整形とマスク生成には Windows 標準の DirectWrite を使い、マスクを Vulkan テクスチャにキャッシュします。Scene と Game はそれぞれドッキング領域内に Vulkan の描画面を持ちます。

### サンプルプロジェクト

通常の Editor ビルドで全サンプルを実行できます。Ctrl+O で下表のファイルを開き、Scene または Hierarchy でオブジェクトを選び、Inspector で編集します。Ctrl+S で保存できます。

| キー | プロジェクト | 内容と編集対象 |
|---|---|---|
| 2 | [Shapes2D](projects/Shapes2D/Shapes2D.flint) | 四角・三角・円。位置 XY、回転 Z、スケール XY |
| 3 | [Cube](projects/Cube/Cube.flint) | 回転する立方体と床の Transform |
| 4 | [Mixed](projects/Mixed/Mixed.flint) | 2D 図形と立方体と床の合成 |
| 5 | [Terrain](projects/Terrain/Terrain.flint) | ストリーミング地形全体の Transform。初期カメラでは自動移動 |
| 6 | [City](projects/City/City.flint) | 129 × 129 個のインスタンス群全体の Transform |
| 7 | [Cornell](projects/Cornell/Cornell.flint) | パストレーシング。球の位置 XZ と直径（スケール X）。球は箱の内側に配置 |
| 8 | [StudioPBR](projects/StudioPBR/StudioPBR.flint) | トーラス、四面体、円柱の Transform と PBR 表示 |
| 9 | [StudioToon](projects/StudioToon/StudioToon.flint) | 同じ3モデルをトゥーン表示 |
| — | [Android](projects/Android/Android.flint) | Android の上下2色の画面を Windows の矩形で再現 |

**Scene** と **Game** は同じ Vulkan レンダリングパイプラインを使います。3D の Scene では右ドラッグで視線を変え、右ボタンを押しながら WASD と QE で移動し、ホイールで画角を調節します。Scene での視点移動はプロジェクトの Camera を変更しません。クリック選択は 2D 図形の形状と 3D モデルの投影範囲を使います。個々の三角形やインスタンスは判定しないため、重なったモデルは Hierarchy から選択できます。

**Play** で未保存の編集を含むシーンを1つ複製し、Game タブに切り替えます。再生中は Scene と Game が同じオブジェクトと時間を共有します。カメラは独立しており、Scene だけを表示しても再生は続きます。Game をクリックすると入力がゲームに移り、Esc で Editor に戻ります。Pause と 1/60 秒ずつのコマ送りは両方のビューに反映されます。

再生中の Hierarchy と Inspector は再生用のシーンを編集します。**Stop で再生中の変更を破棄し、再生前の編集状態と Undo 履歴に戻ります。** 保存と下書きの対象は再生前の編集データです。Android の実機版は従来の Gradle ビルドを使います。

単体実行も必要なら `./Setup.ps1 -Build -Samples` で `Samples.exe` を追加します。例として `./out/build/windows-x64/obj/samples/Release/Samples.exe ./projects/StudioPBR/StudioPBR.flint` を実行します。

```powershell
cmake --preset windows-x64
cmake --build --preset windows-debug --target Editor
./out/build/windows-x64/bin/Debug/editor.exe
```

### プロジェクトと下書き

初回は Empty で起動します。Hierarchy の「+ Create Scene」でカメラ、ライト、キューブを含むシーンを作成し、保存先を決めずに編集できます。タイトルの `*` は未保存の変更を示します。

| File メニュー | 操作 |
| --- | --- |
| New Project（Ctrl+N） | 新しい `.flint` ファイルに初期シーンを作成。既存ファイルへの上書きは拒否 |
| Open Project（Ctrl+O） | 同じ Editor 内でプロジェクトを開き、対応する下書きがあれば復元 |
| Save Project（Ctrl+S） | 編集内容を保存。未指定なら保存先を選択 |
| Save As（Ctrl+Shift+S） | 名前を付けて保存して切り替え |
| Close Project | プロジェクトを閉じ、プロジェクト未指定の下書きに戻る |

編集後約600ms、切り替え時、終了時に `editor.exe` と同じ階層の `Recovery/` に下書きを退避します。書き込み可能な場所に ZIP を展開してください。起動時は `Empty.draft` を復元します。Editor 配下のプロジェクトは相対パスで識別するため、`Recovery/` と一緒にフォルダごと移動しても復元できます。外部のプロジェクトは絶対パスで識別します。保存後に外部で内容が変わった場合や下書きの破損時は、該当する下書きを `.bak` として残します。

他の人に配布する ZIP には個人の下書きが入らないよう、`Recovery/` を含めないでください。`cmake --install` は下書きをコピーしません。

プロジェクトにはシーンの有無、各オブジェクトの ID・名前・親子関係・コンポーネント名・Transform と選択位置を保存します。すべて形式 0.1.0 で保存し、追加コンポーネントと数値プロパティも保持します。Undo 履歴とドッキング配置は保存対象外です。

開発時は [assets/editor/Workspace.fview](assets/editor/Workspace.fview) を直接読みます。実行ファイルの隣に `assets/editor/Workspace.fview` があれば、そちらが優先されます。
UTF-8 で保存し、F5 で再読み込みします。選択・編集値・履歴は維持され、構文エラーの場合は行番号を表示して元の配置を維持します。

```text
row#root.dark
    div#hierarchy
        @ width 220px
        button#camera "Camera"
            @ height 30px
    viewport#grid
        @ background #161a21
    label#selection "No selection"
        @ width 25%
```

- ルートは1つ、インデントは4スペースです。`row` は横、それ以外は縦に配置します。要素名の後に任意の一意なID、クラス、引用符付き文字列を書けます。
- ルートの前に `style "Workspace.fstyle"` と書くと、同じディレクトリのスタイルを各パネルにも適用します。複数ファイルを順に指定でき、F5 で再読み込みできます。
- 例として `button#save.primary` には `button { height: 24px; }`、`.primary { color: #ffffff; }`、`#save { background: #245080; }` が適用されます。対応するプロパティは `width`、`height`（px または %）、`background`、`color`（#RRGGBB）、`border-radius`（0 以上の整数 px）です。角丸は `.fview` の `@ border-radius 6px` または `.fstyle` の `.primary { border-radius: 6px; }` で指定します。半径の上限は短辺の半分です。優先順位はプロパティごとに `@`、ID、クラス、要素名の順で、同順位なら後の指定が優先されます。
- `@ 名前 値` は子要素より前に1行ずつ書きます。幅と高さには非負の整数pxか0〜100%を指定できます。並び方向のサイズを省略した子は残りを均等に分けます。色は `color` と `background` に #RRGGBB で指定します。
- File → Reload UI または F5 で再読み込みできます。`@ enabled false` でボタンを無効化できます。
- 各ドックの内部は [Panels](assets/editor/Panels) 内の同名のファイルに定義します。Workspace.fview の各 panel の子に `include "Panels/Hierarchy.fview"` のように書きます。パスは Workspace.fview 基準で、展開後の ID は全パネルで一意にします。配布時は Panels も同梱します。

### パネルの操作

| パネル | 操作 |
| --- | --- |
| Hierarchy | + New でルート、+ Child で選択中の子を作成。名前の左の三角で折りたたみ・展開できます。Copy と Delete は子孫もまとめて複製・削除します。 |
| Inspector | 名前のクリックで改名、軸の Shift+クリックで数値入力。最初の入力で全体を置換し、Enter または同じウィンドウの別の場所をクリックして確定、Esc でキャンセルします。 |
| Project | 開いた .flint のあるフォルダーを起点に、フォルダーのクリックで移動、Up で上へ移動、Refresh で再取得。ファイルを選ぶと名前とバイト数を表示します。 |
| Console | 編集や保存、入力エラーなどを新しい順に最大 512 件表示。All / Errors で絞り込み、Clear で消去します。 |

現在の上限はシーンあたり 4,096 オブジェクト、ルートからの深さ 64、オブジェクト名は UTF-8 で 128 バイトです。親子関係はツリーの構造と編集単位に使います。
- Raw文字列、プロパティブロック、言語命令、コメントは未対応です。

### ショートカット

Edit → Shortcuts... で開きます。初回は分離ウィンドウに表示され、他のタブと同様にドラッグでドッキング、ダブルクリックで分離できます。ドッキング後にもう一度メニューから開くと該当タブを選択します。

Personal、Project、Editor、Default の順で最初の有効な層を採用し、その層に登録された複数のキーを使えます。青緑は有効なキー、赤は上位の別コマンドと競合したキーです。同じ層の重複は登録時に拒否します。メニューには最初の有効なキーと残りの件数を表示します。

| 操作 | 動作 |
| --- | --- |
| 列見出しをクリック | 層の全コマンドを一括でオン・オフし、行ごとの例外をリセット。幅が狭いときは左クリックで列を選択、右クリックで一括切り替え |
| 先頭行の左端の On / Off | コマンド別にその層を切り替え。列が Off でも特定のコマンドだけ On にできます |
| ＋ | 同じコマンドに別のキーを追加 |
| キー直前の On / Off（Default はキー名も可） | そのキーだけをプロジェクト別の User 設定でオン・オフ。他のキーの状態は保持 |
| セルを右クリック | 自分だけそのコマンドの層をオン・オフ |
| キー名を左クリックして入力 | そのキーを置換。Ctrl・Alt・Shift を任意に組み合わせて A～Z、0～9、F1～F12、マウスの戻る／進むボタンと同時押しできます。例は Ctrl+Alt+Shift+K。F10 と Alt+F4 は予約 |
| 入力待ちで Delete | そのキーを削除。最後のキーを削除すると下位の設定を継承 |
| 入力待ちで Backspace | 選択中の層の当該コマンドを Unbound に置き換え、下位の割り当ても使わない |
| 入力待ちで Esc | 変更をキャンセル |

変更は即時保存されます。Default は読み取り専用です。キーボードの Ctrl+Z / Ctrl+Y に加えて、マウスの戻る（MouseBack）で Undo、進む（MouseForward）で Redo できます。

| 保存対象 | 保存場所 |
| --- | --- |
| Editor の割り当て | editor.exe 横の `Settings/Shortcuts.cfg` |
| Personal の割り当て | `Settings/Users/<Windows SID>/Shortcuts.cfg` |
| Project の割り当て | 例として `Demo.flint` の隣の `Demo.flint.shortcuts` |
| プロジェクト別の有効・無効 | `Demo.flint.user/<Windows SID>/Shortcuts.cfg` |
| プロジェクト未指定時の有効・無効 | `Settings/Users/<Windows SID>/Shortcuts.cfg.state` |

各層の割り当てには変更したコマンドだけを記録し、既定のキーを保つ場合は追加・削除の差分を保存します。層の設定、コマンドごとの例外、キーの無効化は User 設定に分けて記録します。従来の個人設定に含まれていたオン・オフはプロジェクト未指定時の設定として読み込みます。共有する ZIP からは `Settings/Users/` と `*.flint.user/` を除外してください。

### ドッキングとメニュー

下段の History タブまたは Window → History で作成・複製・削除・改名・Transform の編集履歴を開けます。現在位置は青緑色、Redo できる操作は薄い文字で表示します。任意の行をクリックするとその操作直後の状態に移動し、Initial State で最初の編集前に戻ります。マウスホイールで履歴をスクロールできます。途中の状態から編集すると、その先の Redo 履歴は破棄されます。

File、Edit、Window のドロップダウンは専用の Win32 ポップアップに Vulkan で描画します。親ウィンドウの外にも展開でき、メニュー見出しのあるモニターの作業領域に配置します。F10 と矢印キーで移動し、Enter で選択、Esc で閉じます。

タブをドラッグすると水色の枠で移動先を確認できます。中央に落とすとタブに加わり、四辺では領域を分割します。最後のタブを移すと空の領域は自動で閉じます。境界をドラッグすると比率が変わります。Esc でドラッグを取り消せます。

Window → List は分離中のタブを含めて表示し、選択したタブを前面に出します。Add でパネルを追加し、Delete で指定したタブだけを閉じます。同じ種類のパネルを複数開くこともできます。

Window → Layout と Package は管理画面のプレビューです。レイアウトの保存やパッケージのインストールは未実装です。Window → Reset Layout で読み込み時の配置に戻ります。配置変更はメモリ内のみで、F5 と再起動時には [Workspace.fview](assets/editor/Workspace.fview) の配置になります。

#### ウィンドウ分離

- メインのタブをダブルクリックするか、ウィンドウ外の空き領域にドラッグすると分離できます。選択・Transform・Undo履歴は全ウィンドウで共有します。
- メインと分離先のどちらもドロップ先にできます。パネル中央またはタブ列へのドロップでタブを追加し、四辺へのドロップで分割します。分離先同士でも移動でき、最後のパネルを移すと空のウィンドウは閉じます。
- メインではメニュー、分離先ではタブがウィンドウ操作ボタンと同じ段に並びます。余白をドラッグするとウィンドウが移動し、余白のダブルクリックで最大化・復元できます。角の丸みはWindowsの標準設定に従います。
- 分離先のタブをダブルクリックするとそのパネルだけがメインに戻ります。分離ウィンドウ右上の「×」はそのウィンドウ内のタブをすべて閉じます。
- タブの右クリックメニューから Close を選ぶと、そのタブを閉じます。分離ウィンドウの最後のタブを閉じると、そのウィンドウも閉じます。

```text
div#workspace
    row
        @ height 28px
        menu "Window"
            @ width 96px
            menuitem "Scene"
                @ command "show-scene"
            menuitem "Reset Layout"
                @ command "layout"
        div
    dock#main
        horizontal
            @ ratio 0.75
            tabs
                panel#scene "Scene"
                    viewport#grid
                panel#game "Game"
                    viewport#gameView
            tabs
                panel#inspector "Inspector"
                    label#selection
```

- `dock` の直下には1要素を置きます。`horizontal` は左右、`vertical` は上下に2要素を分けます。`ratio` は最初の領域の割合で、既定値は0.5です。`tabs` にはIDとタイトルを持つ `panel` を1つ以上並べます。
- `menu` の下に `menuitem` を置きます。`@ command` は `reload`、`exit`、`undo`、`redo`、`reset`（Transform）、`layout`（配置）、`show-パネルID` に対応します。処理は [Menu.cpp](src/Presentation/Editor/Menu.cpp) で解決します。
- F10 でメニューを開き、左右でメニュー、上下で項目を選択します。Enter で実行、Esc で閉じます。履歴のない Undo / Redo は選択できません。

Scene / Game と Project / Console は独立して切り替えられます。
Inspectorの各軸は左クリックで増加、右クリックで減少します。移動は0.5単位、回転は5度、拡縮は0.1単位です。Resetで初期姿勢に戻し、Ctrl+ZとCtrl+Yで編集を取り消し・再実行できます。

シーンの型は `src/Domain/Scene`、サンプルシーンと編集履歴は `src/Application/Editor`、画面と入力は `src/Presentation/Editor` にあります。Editor と単体版は `FlintViewport` を共有し、Editor 内の再生は同じプロセスで行います。

### UIの所有関係と描画

[Workspace.fview](assets/editor/Workspace.fview) の `row#menubar` の背景色は File、Edit、Window と分離ウィンドウのヘッダーで共有します。Shortcuts のヘッダー、一覧、フッターは通常の要素です。配置後の矩形は `Tree::BoundsOf` で参照できます。

履歴やキー割り当てのように件数が変わる部分は `template#ID` に行の寸法や色を指定します。テンプレート自体は配置、描画、クリック判定の対象外です。各パネルは `Tree::StyleOf` からスタイルを取得し、表示範囲の行を `DrawCommandBuffer::Add` で描画します。例えば `historyRow` の高さを変えると、履歴の表示件数とクリック判定も変わります。変更は F5 で再読み込みできます。

```text
list#historyList
    template#historyRow
        @ height 24px
        @ background #1f232b
        @ color #e2eaf1
```

[FlintUI](src/Presentation/UI/UI.h) はOSや描画APIに依存しません。[読み込み側](src/Presentation/Editor/Layout.cpp) が生成した定義を複数のツリーで共有できます。
定義は親が先に現れる順の要素配列と、クラス・プロパティの配列、文字列表を所有します。
各ツリーは子と兄弟のインデックス、状態、計算済み矩形を持ちます。ハンドルは生成元のツリーでのみ有効です。

```cpp
using namespace FlintEngine::UI;
Tree _tree(FlintEngine::Editor::Parse("div\n    @ background #204060"));
DrawCommandBuffer _buffer;
_tree.Arrange({ 0, 0, 320, 200 });
_tree.Emit(_buffer);
```

[UI Showcase](projects/UIShowcase/README.md) は File → Open Project... から `projects/UIShowcase/UIShowcase.flint` を開くか、`./projects/UIShowcase/Preview.ps1` で起動します。プロジェクト直下に `Main.fview` がある場合、Editor の Game タブにはその UI がシーンの代わりに表示されます。F5 で再読み込みできます。単独のビューは `editor.exe ui preview projects/UIShowcase/Main.fview` で表示できます。`box-shadow: 0px 4px 8px #14274740;` の順は横移動、縦移動、ぼかし幅、色です。`none` で影を解除できます。余白や文字の背景には `background: transparent;` を使えます。

`Emit` はバッファを毎回クリアし、確保済みの容量を再利用します。`rectangles` には矩形の位置・寸法・色だけを格納します。`shadows` は影のある矩形の番号と影の設定、`corners` は角丸のある矩形の番号と半径、`labels` は文字とその直前までの矩形数、`labelOptions` はクリップや回転が必要な文字の設定を保持します。`Append` は各番号を補正して描画順を保ちます。角丸も影もないフレームでは四角形のインデックスを再利用します。
バッファが定義を共有するためツリー破棄後も文字列を参照できます。命令への参照はバッファの更新・破棄まで有効です。
[テスト](tests/EditorLayout.cpp) に最小構成の動作例があります。

## エンジン開発環境のセットアップ

Windows x64 の PowerShell でリポジトリ直下から実行します。引数なしでは Windows を選択します。

> [!NOTE]
> 初回実行時に「このシステムではスクリプトの実行が無効になっているため」と表示された場合は、[PowerShell の実行ポリシーで停止した場合](#powershell-policy)を参照してください。

~~~powershell
./Setup.ps1 -Target Windows
./Setup.ps1 -Target Android
./Setup.ps1 -Target All
~~~

必要な行を一つ選びます。`-Build` を付けると準備後に Debug ビルドまで実行します。

- Windows では Visual Studio 2026 または Build Tools の「C++ によるデスクトップ開発」(v145、Windows SDK) と CMake を使用します。Vulkan SDK を初回取得する場合は 7z 対応の tar.exe も必要です。配布ファイルを SHA-256 で検証して必要なファイルを展開します。
- Android SDK と NDK は `External/Android` に取得します。`android/local.properties` に SDK、NDK、CMake のパスを指定している場合は解除してください。各 SDK の規約を確認し、同意する場合のみ進めてください。
- JDK 17 は JAVA_HOME または PATH から探します。不足時の Temurin JDK 17 とプロジェクト用 Gradle 8.9 は `External/` に取得します。Setup.ps1 は Gradle のキャッシュ、Android の設定とデバッグ署名鍵、一時ファイルの保存先を `External/` 内に設定し、終了時に環境変数を戻します。直接 Gradle や Android Studio を使う場合は各ツールの保存先設定が適用されます。

<a id="powershell-policy"></a>

### PowerShell の実行ポリシーで停止した場合

次のエラーは、PowerShell が `Setup.ps1` の読み込みを拒否したときに表示されます。セットアップ処理はまだ始まっていません。

> このシステムではスクリプトの実行が無効になっているため、ファイル …\Setup.ps1 を読み込むことができません。

リポジトリの入手元と `Setup.ps1` の内容を確認し、信頼できる場合はリポジトリ直下で次のコマンドを実行してください。

~~~powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Setup.ps1 -Target All
~~~

この指定は起動した PowerShell プロセスの終了時に失効します。管理者権限や PC 全体の設定変更は不要です。PowerShell 7 を使う場合は `powershell.exe` を `pwsh` に置き換えてください。`-Target Windows`、`-Target Android`、`-Build` も同様に使えます。

- ZIP から展開したファイルなどで「デジタル署名されていません」と表示される場合は、信頼できることを確認したうえで `Unblock-File -LiteralPath .\Setup.ps1` を実行し、上のコマンドを再試行してください。ブロック解除はこのファイルに残ります。
- 引き続き実行できない場合は `Get-ExecutionPolicy -List` で設定を確認してください。`MachinePolicy` または `UserPolicy` が `Undefined` 以外の場合は組織のポリシーが優先されます。実行が制限されている場合は管理者に相談してください。

詳細は Microsoft の [PowerShell の実行ポリシーについて](https://learn.microsoft.com/ja-jp/powershell/module/microsoft.powershell.core/about/about_execution_policies)を参照してください。

## Windows の CMake ビルド

Windows 版のビルド定義はリポジトリ直下の `CMakeLists.txt` で管理します。Visual Studio 2026 の「Windows 用 C++ CMake ツール」を導入し、次を実行してください。

~~~powershell
./Setup.ps1 -Target Windows -Build
~~~

Visual Studio では生成された `out/build/windows-x64/FlintEngine.slnx` を開きます。テストやベンチマークを含む全ターゲットを見る場合は `obj/FlintEngine.slnx` を使います。`.vcxproj` は CMake が生成するため、ターゲットやソースの変更は CMakeLists.txt または cmake/ 配下で行います。`-Build` を省くとソリューションの生成まで行います。リポジトリを「フォルダーを開く」で開き、CMake プリセットを選択して開発することもできます。

- 共通ライブラリと両アプリは [CMakeLists.txt](CMakeLists.txt)、描画とシェーダー生成は [cmake/Vulkan.cmake](cmake/Vulkan.cmake)、テストは [tests/CMakeLists.txt](tests/CMakeLists.txt) に定義します。
- Editor と CLI は `FlintWorkspace` を共有します。Win32 のウィンドウ管理は `FlintEditorWindow`、UI の描画データ生成は `FlintEditorRenderer` が担当します。CLI 単独では `-DFLINT_BUILD_EDITOR=OFF -DFLINT_BUILD_SAMPLES=OFF -DBUILD_TESTING=OFF` を指定します。Visual Studio の起動プロジェクトは Editor です。
- 生成済みの .vcxproj や .slnx は再生成されるため、ファイル追加や設定変更は CMakeLists.txt に記述します。

Visual Studio 2026 付属の CMake を優先し、見つからなければ PATH 上の CMake を使います。プリセットは Visual Studio 18 2026 ジェネレーターと x64 を使用します。CMake が PATH にある開発者用 PowerShell では、セットアップ後に次のコマンドを直接実行できます。

~~~powershell
cmake --preset windows-x64
cmake --build --preset windows-debug
ctest --preset windows-debug
cmake --build --preset windows-release
ctest --preset windows-release
cmake --install out/build/windows-x64/obj --config Release --prefix out/build/package
~~~

`out/build/windows-x64/` 配下で、Editor と CLI は `bin/<構成>/` に出力します。Visual Studio のプロジェクトファイル、CMake の生成物、ライブラリ、テスト、Player、サンプルは `obj/` にまとめます。`cmake --install` はEditor、CLI、MCP と共通アセットだけを指定先にまとめます。CTest は `-DBUILD_TESTING=OFF` で除外できます。Android の APK は Gradle から `android/CMakeLists.txt` を使います。

Ninja を使う場合は、セットアップ後に x64 の開発者用 PowerShell で次を実行します。日本語版 MSVC のヘッダー依存情報を正しく認識できるよう、構成とビルドは UTF-8 のシェルで行います。すでに別のコードページで構成した場合は、初回のみ `cmake --fresh --preset windows-ninja` で再構成してください。

~~~powershell
chcp 65001
cmake --preset windows-ninja
cmake --build --preset windows-ninja-debug
ctest --preset windows-ninja-debug
~~~

## Editor の状態と文字列

[EditorHost](src/Presentation/Editor/EditorHost.h) がシーン、プロジェクト、ワークスペース、分離ウィンドウとドラッグ状態を所有します。Win32 のコールバックは各ウィンドウから所有元を取得します。メッセージループの終了は起動側が決めます。

- [UTF8Text](src/Domain/UTF8/UTF8Text.h) は検証済み UTF-8 を所有します。`View()` で取得した参照は所有元の寿命内で使用します。従来の `UTF8String` は元のバッファを参照します。
- [Path](src/Domain/IO/Path.h) は `FromUTF8()` または `FromNative()` で作成します。UI 表示には `ToUTF8()`、OS やファイル API には `Native()` を使います。
- 文字列から Win32 の UTF-16 への変換は [Win32Text.h](src/Presentation/Editor/Win32Text.h) にまとめています。

## Editor の描画構成

メイン、分離ウィンドウ、ドラッグプレビューはそれぞれ同じ描画経路を使います。

1. `Workspace` やウィンドウが矩形と文字を `UI::DrawCommandBuffer` に記録します。
2. [EditorRenderer](src/Presentation/Editor/EditorRenderer.cpp) は `TextRasterizer` から取得した文字マスクをアトラスにまとめ、頂点とインデックスを生成します。
3. [Surface](src/Presentation/Editor/EditorRenderer.h) はアトラス変更時に `UpdateAtlas` を受け取り、毎フレーム `Present` で描画します。座標は左上原点のピクセル、UV は左上原点の正規化座標です。入力の span は呼び出し中だけ有効です。
4. [VulkanSurface](src/Presentation/Editor/VulkanRenderer.cpp) が GPU リソースと描画先を管理します。現時点で実装済みの描画 API は Vulkan のみです。

DirectX や OpenGL を追加する場合は `Surface` を実装し、[Windows の生成処理](src/Presentation/Editor/Win32Renderer.h) とビルド対象に接続します。Metal で macOS に対応する場合はウィンドウ管理と `TextRasterizer` の実装も必要です。Scene と Game は [VulkanViewport](src/Presentation/Editor/VulkanViewport.cpp) から [SceneViewport](src/Presentation/Scene/SceneViewport.cpp) を呼び、各パネルの Vulkan スワップチェーンに描画します。

## Vulkan サンプル（任意）

```powershell
./Setup.ps1 -Build -Samples
./out/build/windows-x64/obj/samples/Debug/Samples.exe
```

Windows x64、Visual Studio (v145)、Vulkan SDK、Dynamic Rendering 対応の Vulkan 1.3 GPU と描画・Compute・表示を兼ねるキュー を使用します。
Visual Studio からも `External/Vulkan/1.4.370.0` を参照します。
2D と 3D メッシュの描画では [FShader](docs/FShader.md) を使います。`shader/flat.fshader` と `shader/mesh.fshader` を編集すると、次のビルドで対象プラットフォームのシェーダーが再生成されます。Windows は glslc で SPIR-V に変換し、Android は GLSL ES を埋め込みます。`FlintShaderExport` ターゲットで DirectX 向け HLSL、デスクトップ OpenGL 向け GLSL、Metal 向け MSL も生成できます。

## サンプルと起動処理

Windows と Android のサンプルは `src/Presentation/Application.h` の `RunApplication(Window&)` を実装します。共通のフレームループは `return window.Run([&]() { /* 描画 */ });` です。

Windows では `src/Presentation/Entry.cpp` の wWinMain がウィンドウを作成します。`Window::TryCreate` はタイトルの UTF8String を呼び出し中に UTF-16 に変換し、幅と高さをクライアント領域のピクセル数として扱います。Windows 専用の `Run(onMessage, onFrame)` では MSG を処理できます。最小化中は描画を休止します。

### Android

Android SDK 35、NDK 27.0.12077973、CMake 3.22.1 を使います。APK は `android/build/outputs/apk/debug/` に生成されます。

~~~powershell
./Setup.ps1 -Target Android -Build
~~~

Android 8.0 以降が対象です。`AndroidEntry.cpp` の android_main からアプリを呼び出します。起動直後には描画面がない場合があります。`Window::Run` は Activity が再開済みで描画面がある間だけフレームを実行します。`NativeHandle()` の ANativeWindow* は OS から借りたもので、フレームごとに取得してください。

Setup.ps1 からの Android ビルドは既定で `projects/Android/Android.flint` と同じフォルダの `Game.fscript` を使用します。Windows ホストで fscript をビルドして C++ を生成し、NDK でコンパイルします。

### Windows Vulkan サンプル

| ファイル | 担当 |
| --- | --- |
| SampleApplication.cpp | 単体起動、プロジェクト読込、メッセージループ |
| SceneViewport.cpp | Editor と単体版で共有する入力、描画パス選択、フレーム進行 |
| Cursor.cpp | 2D 図形とカーソル |
| MeshPass.cpp | キューブ、透明面、インスタンス群 |
| SurfacePass.cpp | プリミティブ、PBR・Toon、動的グラフ |
| TraceControls.cpp | コーネルボックスの操作と診断表示 |
| TerrainPass.cpp | 地形の生成・ストリーミング描画 |
| GraphicsControls.cpp | 画質設定と診断表示 |

独自のアプリをリンクする際は、サンプル側のソースをビルド対象から外して `src/Presentation/Application.h` の RunApplication を実装します。

## 変換行列

`src/Domain/Math` の Matrix4x4 と Matrix3x3 は既定で単位行列です。列優先で列ベクトルに掛けるので、積 A × B では B から適用します。回転角はラジアンです。TransformPoint はアフィン変換の位置、TransformDirection は平行移動を含まない方向を扱います。透視除算は行いません。

~~~cpp
const auto _view = camera.View();
const auto _model = Matrix4x4::Translation(0, 0, 5) * Matrix4x4::RotationY(angle);
draw.Mesh(mesh, _view.MultiplyAffine(_model), material);
~~~

Matrix4x4 は GLSL の mat4 と同じ 64 バイトで、GPU 転送時の並べ替えは不要です。一般の積には `operator*`、両方の最終行が (0, 0, 0, 1) の場合は `MultiplyAffine` が使えます。x64 の実行時は SSE2、非対応環境ではスカラーで計算します。一般の積は定数評価にも対応します。

~~~cpp
draw2D.SetTransform(Matrix3x3::Translation(320, 180) * Matrix3x3::Rotation(angle));
draw2D.Rect({ -40, -20 }, 80, 40, color);
draw2D.ResetTransform();
~~~

SetTransform は以降に追加する図形の頂点に適用され、線幅や円の輪郭も一緒に変換されます。ResetTransform または Clear で解除されます。

x64 Native Tools Command Prompt で行列積の比較を実行できます。1,024 組を 2,000 回処理し、計測順を変えながら 9 回の中央値を表示します。アプリのフレーム時間とは別の CPU 単体テストです。

~~~bat
cl /std:c++20 /O2 /GL /DNDEBUG /EHsc /Isrc /Fox64\ /Fex64\MatrixBench.exe tests\MatrixBenchmark.cpp src\Domain\Math\Matrix4x4.cpp /link /LTCG && x64\MatrixBench.exe
~~~

## Debug と Release

| 項目 | Debug | Release |
| --- | --- | --- |
| GPU タイムスタンプ、P、V、タイトルの統計、カリング結果の CPU 読み戻し | 有効化可能 | ビルドから除外 |
| GLSL | FLINT_DEBUG を定義 | 診断用の分岐を除外し -O で最適化 |
| ゲーム側の画質設定、デモ、RenderGraph、入力検証 | 有効 | 有効 |

以下の GPU 時間・デバッグ表示・タイトルの説明は Debug 用です。GraphicsSettings と DisplayInfo の診断用メンバーは _DEBUG のときだけ定義されるので、利用側も構成をそろえてください。Vulkan Validation は外部から有効化できます。

## プリミティブとマテリアル比較

`8` で PBR、`9` で Toon を表示します。`0` で全体 → ドーナツ → 三角錐 → 円柱の順に切り替えます。初回に生成したメッシュを GPU に保持します。

| Forward PBR | Deferred Toon ＋ SSAO・輪郭線・周辺減光 |
| --- | --- |
| ![PBR](docs/shapes-pbr.png) | ![Toon](docs/shapes-toon.png) |

- `X` で輪郭線、`Z` で周辺減光、`F` で SSAO を切り替えます。初期状態はすべてオフです。輪郭線は Deferred で深度差と法線の角度、Forward で色差を使います。
- SSAO は Deferred 専用です。`F8` で経路を変更しても有効設定を保持します。`P` の Post 欄は追加パス全体の GPU 時間です。
- `M` で PBR と Toon を切り替え、`O` でモデルを 22.5° 回転します。カメラは WASD、QE、右ドラッグ、ホイールで操作し、`R` で戻します。
- PBR では `U` で金属度を 0 / 1、`I` で粗さを 0.35 / 0.75 / 0.15 に変更します。`Y` でカメラ基準の簡易環境光とソフトボックス反射を切り替えます。強度は `Renderer3D::studioIntensity` で指定します。既定値は 0 です。
- `F8` は Forward / Deferred、`L` は点光源、`V` はデバッグ表示です。

~~~cpp
#include "Infrastructure/GL/Primitives.h"

const auto _data = MakeTorus(96, 40);
const auto _mesh = context.CreateMesh(_data.vertices, _data.indices);

// NOTE: Reuse the handle across frames.
draw.Mesh(_mesh, camera.Apply(model), Material{ .shading = ShadingModel::Toon });
~~~

`LoadObj` は座標とスケールを保持します。三角形と凸多角形、負のインデックス、UV、頂点法線に対応し、V 座標を反転します。法線がない頂点は位置インデックスごとに面積加重で補います。凹多角形は事前に三角形化してください。MTL とスムージンググループは読み込みません。手続き生成では `Vertex3D::normal` を省略すると従来どおり面法線を使います。

## 動的 RenderGraph と RenderTarget

`8` または `9` の図形デモで `1` を押すと周辺ぼかしを切り替えます。中央を鮮明に保つ画面座標ベースの効果です。`.` キーで最終合成を Fragment / Compute に切り替えます。横・縦ぼかしはどちらも Compute です。

![動的グラフでマスクと半解像度ぼかしを合成](docs/dynamic-focus.png)

`RenderPipeline::Graph()` はパイプラインごとに保持する動的グラフです。シーン内 2D の描画後、既存の AddPostPass チェーンに入る前に実行します。グラフと通常の追加パスは GPU 計測の Post に含めます。

### パスとリソースの宣言

`Record` で処理をまとめて登録します。セットアップ用のラムダは登録時に実行され、毎フレームの実行にはコンパイル済みの計画を使います。以下はデモのぼかしを 2 段に簡略化した例です。

~~~cpp
using RenderGraph::Target;
const auto _blur = context.CreatePostShader(blurCode, TargetFormat::RGBA16Float, PostStage::Compute);
const auto _maskShader = context.CreatePostShader(maskCode, TargetFormat::R8Unorm);
const auto _focus = context.CreatePostShader(focusCode);

pipeline.Graph().Record([&](RenderGraph::DynamicGraph& graph)
{
    const auto _x = graph.CreateTexture({ { .divisor = 2 } });
    const auto _y = graph.CreateTexture({ { .divisor = 2 } });
    const auto _mask = graph.CreateTexture({ { 256, 256 }, TargetFormat::R8Unorm });

    graph.AddRasterPass("Focus composite", _focus, [&](auto& pass)
    {
        pass.UseTexture(Target::Scene);
        pass.UseTexture(_y, 1);
        pass.UseTexture(_mask, 2);
        pass.SetRenderAttachment(Target::Result);
        pass.SetParameters(1.f);
    });
    graph.AddComputePass("Blur X", _blur, [&](auto& pass)
    {
        pass.UseTexture(Target::Scene);
        pass.WriteTexture(_x);
        pass.SetParameters(4.f, 0.f);
    });
    graph.AddComputePass("Blur Y", _blur, [&](auto& pass)
    {
        pass.UseTexture(_x);
        pass.WriteTexture(_y);
        pass.SetParameters(0.f, 2.f);
    });
    graph.AddRasterPass("Focus mask", _maskShader, [&](auto& pass)
    {
        pass.SetRenderAttachment(_mask);
        pass.SetParameters(0.2f, 0.43f);
    });
});
~~~

- `UseTexture` は入力とバインディング番号、`SetRenderAttachment` と `WriteTexture` は出力を指定します。Raster の `UseGBuffer()` は Deferred 入力を要求します。
- `Record` の構造検証に失敗すると変更前のグラフを維持します。成功後は以前の一時テクスチャハンドルを再利用しないでください。シェーダーと出力形式の互換性は描画時に検証します。
- 最終出力から依存関係をたどり、各一時画像を最後に読むパスを計算します。最後の読み取りが終了し、サイズ指定・フォーマット・パス種別が一致する画像を再利用します。従来の `AddPass` も利用できますが、グラフ内の画像共有は明示的な Raster / Compute 宣言が対象です。
- デモの 4 段のぼかしは半解像度 HDR 画像 2 枚を交互に使用します。マスクを含めると中間テクスチャ 5 個に対して Vulkan 画像は 3 枚です。シーンと最終出力は別です。
- Debug で `8` → `1` → `F11` を押すと、動的グラフのパス名・実行順・解像度・入力元・共有画像・最終読み取り位置を表示します。ダイアログを閉じると描画が再開します。
- シェーダー例は `shader/soften.comp`、`shader/mask.frag`、`shader/focus.frag` です。入力配列の順に set 0 binding 0〜2 を使います。省略した入力は元の HDR シーンを参照します。Fragment の set 1 は通常の追加パスと同じ G-Buffer です。
- 各パスは全画面フラグメント描画または Compute で 1 枚のカラー画像を出力します。最終出力の Target::Result はシーンと同じ解像度の RGBA16Float です。途中の画像は RGBA16Float、RGBA8Unorm、R8Unorm、R16Float、RG16Float を指定できます。出力先とシェーダー作成時に同じ形式を指定してください。非対応形式は作成時に拒否します。
- CreateTarget() はシーン等倍、幅・高さの指定は固定、divisor は幅と高さを個別に切り上げ除算します。GPU 画像は有効なフレームで確保し、サイズと形式が一致するスロットを再利用します。画像内容はフレームをまたいで保持しません。
- Result から到達するパスだけを依存順に並べ、共通の入力を生成するパスは 1 回だけ実行します。多重書き込み、自己参照、循環、必要な入力の書き手不足は例外になります。構造に変更がなければ実行順を再利用します。
- フレーム間に SetEnabled(false) でグラフ全体を停止、RemovePass(出力先) で書き手を解除、Clear() で全ターゲットと登録を破棄できます。Result の登録がない場合、デバッグ表示中、または必要な G-Buffer がない場合はグラフをスキップします。

### Compute パス

`PostStage::Compute` は動的グラフの中間ターゲットと Result に使用できます。通常の AddPostPass は Fragment 専用です。Compute は同一キューで実行し、画像の読み書きに応じたバリアとレイアウト遷移をバックエンドが記録します。

- set 0 binding 0〜2 は sampler2D、binding 3 は rgba16f の writeonly image2D です。GPU に RGBA16Float ストレージ画像のサポートが必要です。G-Buffer の直接参照には未対応です。
- プッシュ定数は vec4 ひとつです。ローカルサイズを 8×8×1 にし、出力範囲外のスレッドは imageSize で判定して終了してください。出力先は毎回全画素を書き込みます。
- 実装例は `shader/soften.comp` と `shader/focus.comp` です。後者は同じグラフの `shader/focus.frag` と切り替えできます。

## パイプラインの追加パス

`BeforeScene` → `SetOpaquePass` のコールバック → `AfterScene` で同一の Renderer3D に描画を登録します。これは CPU 上の登録順で、GPU 上の不透明・透明描画の分類とソートは従来どおりです。カメラと照明はフレーム開始時に初期化され、全メッシュで共有されます。

`AddPostPass` は透明描画とシーン内 2D を含む HDR カラーに対し、Bloom と合成の前に全画面描画を実行します。オーバーレイは合成後に重ねます。Bloom 無効時も実行し、デバッグ表示ではスキップします。通常の AddPostPass チェーンではシーン画像と追加画像 1 枚を交互に使います。

~~~cpp
RenderPipeline _pipeline({});
const auto _light = _pipeline.AddPass(RenderPipeline::Event::BeforeScene, [](Renderer3D& draw)
{
    draw.studioIntensity = 0.85f;
}, 10);

const auto _shader = context.CreatePostShader(spirv);
const auto _pass = _pipeline.AddPostPass({ _shader, { 0.8f } }, 20);
_pipeline.SetPostParameters(_pass, 0.65f);
_pipeline.SetEnabled(_pass, true);
~~~

同じ挿入位置では優先度の数値が小さい順、同値なら登録順です。追加と `RemovePass(id)` はフレームの間に行います。ID は登録先パイプライン内で使用します。シェーダーはコンテキスト所有で、共有先すべての登録を解除した後に `context.DestroyPostShader(shader)` で早期解放できます。

`spirv` は信頼できるフラグメントシェーダーの SPIR-V（ui4 配列）です。`shader/post.glsl` に共通の入力と復元関数があります。location 0 に vec2 UV を受け取り、location 0 に vec4 を出力します。

| set | binding | sampler2D |
| --- | --- | --- |
| 0 | 0 | 直前の HDR カラー |
| 1 | 0 | 不透明面のアルベド |
| 1 | 1 | RG に八面体符号化したカメラ空間法線、B に粗さ、A に材質コード |
| 1 | 2 | 非線形深度。背景は 1 |

プッシュ定数は offset 0 にユーザー指定の vec4、16 に投影係数 vec4、32 に G-Buffer の有無を表す uint です。set 1 は `settings.deferred != 0u` の場合のみ参照できます。既存のカラー専用シェーダーは先頭の vec4 だけで動作します。

~~~cpp
const auto _ao = _pipeline.AddPostPass({ _shader, { 1.2f, 4.f }, PostInput::RequireGBuffer }, 0);
~~~

`RequireGBuffer` は G-Buffer のないフレームでパスを省略します。`shader/ssao.frag` は半径と強度を受け取り、各画素の周囲を 48 点サンプリングして遮蔽を推定します。合成済みの色に掛けるため、透明物やシーン内 2D も背後の形状の影響を受けます。オーバーレイは対象外です。

CPU テストは x64 Native Tools Command Prompt で次のように実行できます。

~~~bat
cl /EHsc /std:c++20 /Isrc /Fox64\ /Fex64\PipelineChecks.exe tests\PipelineChecks.cpp src\Infrastructure\GL\Primitives.cpp src\Infrastructure\GL\Renderer2D.cpp src\Domain\Math\Vector3.cpp src\Domain\Math\Matrix4x4.cpp && x64\PipelineChecks.exe
~~~

## コーネルボックスのパストレーシング

起動後に **7** で切り替えます。視点を止めると 1 フレームごとに 1 画素あたり 1 サンプルを追加します。タイトルの spp で蓄積の進み具合を確認できます。**R** で初期視点、**2** で通常の 2D 描画に戻ります。

![コーネルボックスの実機描画、600×600、2048 spp](docs/cornell.png)

| 操作 | デモでの効果 |
| --- | --- |
| WASD / Q / E、右ドラッグ、ホイール | 平行移動、視点回転、画角変更 |
| M | ガラス → 鏡面 → 拡散反射 |
| U | 球の屈折率を 1.5 → 1.33 → 2.4 に変更 |
| O | 被写界深度の切り替え。焦点距離はカメラ前方 3.53 単位 |
| I | 拡散反射の上限を 8 → 1 → 4 に変更 |
| J / L | 天井の発光強度 / 面光源の大きさを切り替え |
| Y | 蓄積上限を 2048 → 1 → 64 spp に変更 |
| Page Up / Down、H、B | 露出、トーンマッピング、Bloom |
| P | 追跡と HDR 画像への出力を合わせた GPU 時間 |

Vulkan の Compute Shader で壁、回転した箱、球と光線の交差を計算します。面光源の直接サンプリング、拡散反射による色移り、ガラスのフレネル反射、屈折、全反射、内部吸収を扱います。鏡面と透過を含む経路は拡散反射上限に加えて最大 6 ステップ追跡します。画素ごとの平均を RGBA32F に保持し、上限到達後は追跡を止めて蓄積結果を再利用します。

カメラ、内部解像度、光源、材質の変更で蓄積を初期化します。露出など合成時の設定変更は蓄積を維持します。上限を蓄積数より低く設定すると再計算します。部屋を離れると履歴画像を解放します。

[Cornell の Game.fscript](projects/Cornell/Game.fscript) の TraceInit と TraceParameters が描画パラメーターを決めます。定数配置は [シーン実行 API](docs/ScenePrograms.md) を参照してください。

この経路は専用のレイトレーシング拡張を必要としません。部屋と箱は projects/Cornell/Trace.comp で定義し、カメラと対象物の配置は .flint、光源や材質は Game.fscript で調整できます。任意の三角形メッシュや BVH は対象外です。通常の 3D メッシュとは同一フレームで混在できません。2D とオーバーレイ、HDR 合成は既存の経路を共有します。MSAA は 1× 固定で、画素内のサンプル位置を変えてアンチエイリアシングします。

## RendererList と Forward 専用の深度プリパス

`Renderer3D::Mesh` と `Instances` の最後の引数でレイヤーのビットマスクと影の投影可否を指定します。既定はビット 0、投影ありです。描画側のフィルターは各フレームの BeforeScene で指定できます。

~~~cpp
pipeline.AddPass(RenderPipeline::Event::BeforeScene, [](Renderer3D& draw)
{
    draw.filter.opaque = 0b001;
    draw.filter.transparent = 0b010;
    draw.filter.shadow = 0b101;
});

pipeline.SetOpaquePass([&](Renderer3D& draw)
{
    draw.Mesh(mesh, view, material, { 0b001, false });
    draw.Mesh(caster, casterView, material, { 0b100 });
});
~~~

- 不透明・透明・影の各リストはビットが 1 つでも重なる描画を選択します。上の例では不透明マテリアルを想定し、mesh は本描画のみ、caster は影のみです。影を無効化した場合、影専用の描画は送信しません。
- カメラと影で頂点データやインスタンスバッチを共有します。透明描画はカメラ空間の奥から手前に並べ、同じ深度では登録順を保ちます。透明物は影と深度プリパスから除外します。
- 図形デモの `0` はレイヤーで表示対象と影の対象を一緒に切り替えます。
- `,` キーで `GraphicsSettings::forward.depthPrepass` を切り替えます。既定はオフです。Forward の Scene 内で不透明リストの深度だけを先に描き、同じ深度のサンプルだけに色を付けます。Deferred では Geometry が深度を出力するため、この設定を使用しません。
- 同一深度の不透明面は後から描いたものが優先されます。プリパスは頂点処理と描画回数を増やすため、手前の物体に隠れる画素が多いシーンで Debug の `P` を使い、Scene 時間を比較してください。

## 3D カメラと描画経路

**3** でキューブ、**4** で 2D との混合、**5** で地形、**6** でインスタンシングデモを表示します。キューブと地形は別々の Camera3D を保持します。地形では移動または視点回転で自動移動を止め、同じビュー行列で可視判定と描画を行います。

| 操作 | 動作 |
| --- | --- |
| W / S、A / D、Q / E | 前後、左右、下降・上昇 |
| Shift | 移動速度を 4 倍にする |
| 右ドラッグ、矢印キー | 視点を回転 |
| ホイール | 垂直画角を変更 |
| R | カメラを初期化し、地形では自動移動に復帰 |

GraphicsSettings::path で RenderingPath::Forward または Deferred を選びます。どちらもカメラ空間の頂点法線または面法線を使い、環境光、平行光 1 灯、点光源最大 8 灯を計算します。Forward はメッシュ描画時に照明を計算します。Deferred は色と法線を RGBA8 の 2 枚に保存し、全画面パスで照明を計算してから 2D を重ねます。Deferred の 3D 描画は 1× 固定です。Forward に戻すと MSAA の指定が復帰します。

## 光源とシャドウマップ

**3** で立方体と床を表示し、**Space** を押したまま **L** で赤と青の点光源を切り替えます。**F9** で平行光の影、**F8** で描画経路を比較できます。点光源は地形デモでも切り替えられます。

Renderer3D::lighting は描画パスごとに保持されます。位置と方向はカメラ空間です。ワールドに固定する場合はビュー行列で位置と方向を変換してから渡してください。方向は面から光源へ向かうベクトルです。

~~~cpp
auto& _lights = draw.lighting;
_lights.sunDirection = { -0.4f, 0.7f, -0.6f };
_lights.sunColor = { 1.f, 0.95f, 0.9f };
_lights.sunIntensity = 1.f;
_lights.shadowExtent = 16.f;
_lights.points[0] = { { 2, 0, 3 }, 5.f, { 0.1f, 0.4f, 1.f }, 2.f };
_lights.count = 1;
~~~

点光源は位置、半径、RGB、強度の順に指定します。先頭から count 個を計算し、半径の外では寄与がゼロになります。上限は 8 灯です。Deferred は深度と投影係数からカメラ空間の位置を復元します。

GraphicsSettings::shadowResolution が 0 なら影パスを省きます。有効時はカメラを中心とする正射影で平行光の深度を記録し、3×3 PCF で影を判定します。shadowExtent は投影範囲の半幅です。影の対象は本描画に提出されたメッシュに限られます。地形の視錐台カリングで除外された区画は影を落としません。点光源の影とカスケードには未対応です。

## Render Graph

RenderGraph.h で各パスの入力画像と出力画像を宣言し、C++20 の定数評価で依存順に並べます。フレームごとに 3D 描画の有無、描画経路、MSAA の有無から実行計画を選びます。

- 2D / Forward は Scene → Composite → Present の順です。
- Deferred は Geometry → Lighting → Composite → Present の順です。
- 実行可能な追加パスがあれば、最初のシーンカラー読み取りの直前に PostProcess が入ります。Bloom が有効ならその前です。
- 7 のデモは PathTrace → Composite → Present の順です。Bloom が有効な場合、Composite の前に 2 パスを追加します。
- シーン内 2D は Scene または Lighting の末尾、オーバーレイは Composite の末尾に描画します。Present は表示用のレイアウト遷移だけを記録します。

対象は単一グラフィックスキュー上のフレーム内画像です。各画像の書き込み元を 1 パスに限定し、最初の読み取り時に Vulkan のレイアウトを遷移させます。影が有効な 3D 描画では先頭に ShadowMap が加わります。MSAA 画像はアタッチメント専用です。リソースの確保、テクスチャ転送、キューへの送信は RenderContext が管理します。

## HDR とポストプロセス

シーンの照明結果とシーン内 2D は RGBA16F に描画します。ブレンドと線形フィルタリングが可能な RGBA16F が必要です。Deferred の G-Buffer は引き続き RGBA8 の 2 枚です。出力は SDR で、HDR10 のディスプレイ出力には対応していません。

**3** で立方体を表示し、**J** で平行光を 8 倍にするとハイライトを比較できます。**H** で Reinhard を選び、**B** で輪郭のにじみを確認できます。**Page Up / Page Down** は 0.5 EV 刻みです。F5 はグラフィック設定を初期化します。J で切り替えたデモ光源はそのままです。

| GraphicsSettings | 有効範囲 | 既定値 |
| --- | --- | --- |
| toneMapping | None / Reinhard / ACESFit（近似曲線） | None |
| exposureEV | −10 ～ +10、1 EV ごとに光量が 2 倍 | 0 |
| bloomStrength | 0 ～ 4、0 で無効 | 0 |
| bloomThreshold | 0 ～ 64、露出補正前の RGB 最大成分に適用 | 1 |

Bloom は半解像度で高輝度成分を抽出して横・縦にぼかし、シーンへ加算します。無効時は両パスを省き、中間画像を解放します。合成では手動露出、トーンマッピング、彩度、コントラスト、明るさの順に適用します。オーバーレイは合成後に描画します。

## パイプラインのウォームアップ

起動時に GPU が対応する MSAA 倍率ごとの描画パイプラインを生成し、出力形式が決まった時点で合成とオーバーレイも生成します。Vulkan のキャッシュを %LOCALAPPDATA%\FlintEngine に GPU、ドライバー、キャッシュ UUID 別に保存し、次回はヘッダーとチェックサムを検査して読み込みます。タイトルの PSOs は生成数、cache は起動時に読み込んだバイト数です。キャッシュのヒット数や短縮時間は計測していません。

## グラフィック設定

ウィンドウごとに RenderContext で設定します。タイトルバーに内部解像度、出力解像度、適用中の MSAA 倍率、フィルター、実際の表示モード、明るさを表示します。

| キー | デモでの操作 | 初期値 |
| --- | --- | --- |
| F1 | 内部解像度を 100% → 50% → 150% → 200% の順で変更 | 100% |
| F2 | Linear と Nearest を切り替え | Linear |
| F3 | FIFO → Mailbox → Immediate の順で変更 | FIFO |
| F4 | 明るさを 100% と 75% で切り替え | 100% |
| F5 | グラフィック設定をリセット | |
| F6 | シーンの MSAA を 1× → 2× → 4× → 8× の順で切り替え | 1×（無効） |
| F7 | 地形ストリーミングの予算を切り替え | 64 MiB |
| F8 | Forward と Deferred を切り替え | Forward |
| F9 | 影の解像度を無効 → 512 → 1024 → 2048 の順で切り替え | 無効 |
| H | トーンマッピングを None → Reinhard → ACESFit の順で切り替え | None |
| B | Bloom 強度を 0 と 0.6 で切り替え | 0 |
| Page Up / Page Down | 手動露出を調整 | 0 EV |
| C | インスタンスの GPU カリング | 有効 |
| P | GPU 時間計測 | 無効 |
| V | 3D デバッグ表示 | 通常表示 |
| N | Linear の異方性フィルタリング | 対応時に有効 |

```cpp
auto _settings = _context.GetSettings();
_settings.renderScale = 0.75f;
_settings.samples = 4;
_settings.filter = ScaleFilter::Linear;
_settings.presentMode = PresentMode::Mailbox;
_settings.brightness = 1.f;
_settings.contrast = 1.1f;
_settings.saturation = 0.9f;
const bool _accepted = _context.SetSettings(_settings);
```

- SetSettings は範囲外の値を拒否し、false を返して前の設定を維持します。変更は次の描画時に反映します。
- GetSettings は指定値、GetDisplayInfo は描画時の実際の表示モード、解像度、スワップチェーン画像数を返します。
- FIFO は垂直同期、Mailbox は最新のフレームを優先、Immediate はティアリングが起こり得ます。非対応のモードは FIFO に戻ります。
- 内部解像度の倍率は 0.5～2.0 です。幅と高さに適用し、デバイスの上限に合わせます。2 倍では画素数が約 4 倍になります。
- MSAA の指定値は 1、2、4、8 です。カラーと深度の両方で使える倍率から、指定値以下の最大値を選びます。実際の倍率は `GetDisplayInfo().samples`、対応倍率のビットマスクは `GetDisplayInfo().supportedSampleMask` で取得できます。
- Forward では不透明 3D とシーン内 2D を同じ描画先に描き、ポストプロセスの前に 1 回だけサンプルを平均します。オーバーレイには MSAA を適用しません。高い内部解像度と高倍率の MSAA を併用すると GPU メモリの使用量が増えます。
- 彩度、コントラスト、明るさは各 0～2、初期値は 1 です。合成時にこの順で適用し、Grayscale は彩度を一時的に 0 にします。
- オーバーレイは出力解像度で描画し、色調整の対象外です。グラフィック設定は実行中のみ保持します。

## GPU インスタンシング

**6** で 129 × 129 個の立方体を表示し、**C** で GPU カリングの有無を比較できます。**F9** で影を有効にすると、タイトルに本描画と影のインスタンス数が別々に表示されます。

~~~cpp
const Matrix4x4 _models[]{ Matrix4x4::Translation(-2, 0, 0), Matrix4x4::Translation(2, 0, 0) };
const auto _instances = _context.CreateInstances(_models);

_pipeline.SetOpaquePass([_mesh, _instances, &_camera](Renderer3D& draw)
{
    draw.Instances(_mesh, _instances, _camera.View());
});
~~~

各行列はメッシュ座標からバッチ内へのアフィン変換です。CreateInstances は入力をコピーし、初回使用時に GPU へ転送します。描画を停止したら作成元の RenderContext で DestroyInstances を呼びます。カメラの移動に伴う配置バッファの作り直しは不要です。

同じメッシュとマテリアルをまとめたバッチごとに Compute Shader を 1 回実行します。変換後の境界ボックスをカメラと平行光の範囲に対して別々に判定し、可視 ID と描画数を GPU 上で生成します。本描画と有効な影パスで、それぞれ 1 回の DrawIndexedIndirect を発行します。C で無効にした場合も可視 ID の生成は行います。地形ストリーミングの CPU 判定とは独立しています。

## GPU 計測とデバッグ表示

**P** でタイムスタンプ計測を切り替えます。GetDisplayInfo().timings は直前の完了フレームの計測結果です。valid が true の場合、転送、カリング、影、Scene または Geometry、Lighting、Bloom、合成の各区間がミリ秒単位で取得できます。表示待ちや CPU 時間を含むフレームレートとは別の指標です。GPU の処理は重なる場合があるため、各値はコマンド列の境界間の時間として比較してください。タイムスタンプ非対応時と無効時は valid が false です。

**V** で通常表示 → ベースカラー → カメラ空間法線 → 粗さ → 金属度 → 対数深度 → 平行光の可視率の順に切り替えます。可視率は白が照射、黒が遮蔽です。影が無効ならすべて白です。検査中は 3D シーンの Bloom、露出、トーンマッピング、色調整を一時的に無効化し、通常表示で復帰します。

## クラスタ単位のストリーミング

**5** で地形デモ、**Space 長押し** で自動移動停止、**F7** で予算を切り替えます。**F5** は全設定を初期化します。
地形は 32 × 32 区画で、各区画に 5 段階の形状（8～128 分割）と 5 段階のテクスチャ（32～512 ピクセル四方）を用意しています。
最高精度換算では 33,554,432 三角形です。デモでは要求された区画と精度のデータだけをワーカースレッドで生成します。

| F7 の順序 | 常駐データ上限 | 1 フレームの転送予約上限 | 同時ジョブ | 形状の許容誤差 | テクセル / ピクセル |
| --- | ---: | ---: | ---: | ---: | ---: |
| 初期値 | 64 MiB | 2 MiB | 6 | 2 px | 1 |
| 軽量 | 8 MiB | 512 KiB | 4 | 4 px | 0.5 |
| 標準 | 32 MiB | 1 MiB | 6 | 2 px | 0.75 |

```cpp
auto _settings = _context.GetSettings();
_settings.streaming.residentBytes = 32ull << 20;
_settings.streaming.uploadBytes = 1ull << 20;
_settings.streaming.errorPixels = 2.f;
_settings.streaming.texelsPerPixel = 0.75f;
_context.SetSettings(_settings);
```

### 処理の流れ

1. 構築時にクラスタの境界球から空間階層を作ります。毎フレーム CPU で視錐台外の枝を除外します。Debug では全件判定の可視数とも比較します。
2. 前回の描画解像度とカメラに基づき、投影誤差で形状 LOD、投影サイズでテクスチャの解像度を選びます。粗い段階を優先し、同一段階では画面上の大きい区画から配分します。
3. 必要なデータを非同期で読み込み、不要になった結果は破棄します。未到着時は常駐済みデータか簡易メッシュを使います。テクスチャがない区画は頂点カラーで描画します。
4. 予算が不足すると、目標の詳細度と一致しないページを最終使用の古い順に解放します。Vulkan リソースは GPU の完了を待ってから破棄します。

### 計測と制約

- タイトルの tested は個別判定した区画数、visible と culled は全区画に対する可視数と除外数です。tris は簡易メッシュを除く送信三角形数、tex と proxy はテクスチャ使用区画数と簡易メッシュ使用区画数です。
- MiB は常駐中の頂点・インデックス・ミップを含む RGBA8 の合計と予算、KiB は当該フレームで新規登録した転送データ量です。GPU が生成する下位ミップは転送量に含めません。総 VRAM 使用量ではありません。簡易メッシュ、転送用領域、解放待ちの資源、アライメント、その他の Vulkan 資源は別途必要です。
- pending は読み込み中と待機中の要求数です。evicted は予算による解放数、failed は読み込みエラー数で、ともに累積です。タイトルは約 300 ms ごとに更新します。
- StreamSource はクラスタごとに粗い順のメタデータを持ち、ロード関数にクラスタ ID と段階番号を渡します。コールバックは並行実行されるため、必要な入力を保持し Vulkan を操作しないでください。デモの入力は手続き生成です。ファイル形式やディスクキャッシュは未実装です。
- 各段階は一括で転送できるサイズに分割してください。転送予約上限を超える段階は選択されません。形状はクラスタ中心からの相対座標で、ビュー行列は回転・平行移動のみを想定しています。
- 予算は StreamingScene ごとに適用します。不透明パスでフレームごとに 1 回 Draw を呼び、RenderContext と簡易メッシュをシーンより長く保持してください。描画を中断した場合もキャッシュはシーンの破棄まで残ります。
- 現状はクラスタごとに独立したメッシュと画像を保持し、各可視区画に 1 回の描画命令を発行します。地形クラスタの GPU 駆動の可視判定、遮蔽判定、単一画像内の疎なページ割り当ては未実装です。

## 3D 描画

デモは **3** で回転する立方体、**2** で 2D、**4** で立方体と 2D 図形の重ね描きに切り替わります。3D で **Space** を押している間は正面に固定します。**G** の白黒合成は両方で使えます。

```cpp
RenderContext _context(hwnd);
const Vertex3D _vertices[] = {
    { { -1, -1, 3 }, { 1, 0, 0, 1 } },
    { {  1, -1, 3 }, { 0, 1, 0, 1 } },
    { {  0,  1, 3 }, { 0, 0, 1, 1 } }
};
constexpr ui4 _indices[] = { 0, 1, 2 };
const auto _mesh = _context.CreateMesh(_vertices, _indices);

RenderPipeline _pipeline({}, { DrawOverlay });
_pipeline.SetOpaquePass([_mesh](Renderer3D& draw)
{
    draw.Mesh(_mesh, Matrix4x4{});
});
```

静的メッシュは `CreateMesh` が入力をコピーし、初回描画時にデバイスローカルメモリへ転送します。
同じコンテキスト内でハンドルを使い回せます。不要になったら `_context.DestroyMesh(_mesh)` で登録を解除します。
ハンドルは即座に無効になり、GPU リソースはフレーム完了を確認した後かコンテキスト破棄時に解放されます。

動的な頂点には `draw.Mesh(_vertices, _indices, Matrix4x4{})` を使います。この場合は Render が戻るまで入力を保持してください。

描画順は不透明 3D → 半透明 3D → シーン内 2D → 合成 → オーバーレイです。3D は頂点カラーと深度テストを使用し、メッシュごとに本描画で 1 回、影が有効なら不透明メッシュを影パスでも 1 回描画します。
三角形ごとに範囲内のインデックスを 3 個指定します。

Matrix4x4 は列優先の 4×4 行列で、モデル座標をカメラ座標に変換します。+Y が上、+Z が前です。
draw.camera の垂直視野角はラジアンで、既定値は約 60 度、近面は 0.1、遠面は 1000 です。

## FTexture への変換

8 ビットの RGB・RGBA PNG を、画素値を保ったまま `.ftexture` に変換できます。リポジトリ直下で次のコマンドを実行すると、入力と同じ場所に `input.ftexture` を作成します。

```powershell
python -m pip install numpy imagecodecs
python tools/ftexture.py input.png
```

単色や繰り返し模様に向いています。写真などは非圧縮で格納され、元の PNG より大きくなる場合があります。現在は FlintCore での CPU 復号まで対応しています。[タイル分割・ミップ指定と C++ の読み込み手順](docs/FTexture.md)も参照してください。

## 3D マテリアルとテクスチャ

**M** で立方体の材質を Lit → Unlit → PBR の順に切り替えます。**F8** で同じ材質を Forward と Deferred で比較できます。

| ShadingModel | 計算 |
| --- | --- |
| Lit（既定） | 環境光と平行光・点光源の拡散反射 |
| Unlit | 照明を適用せずベースカラーを出力 |
| Toon | 段階的な陰影、ハイライト、リムライト |
| PBR | 平行光・点光源の GGX 鏡面反射と拡散反射、簡易環境光 |

metallic と roughness は 0～1 の値を指定します。PBR では数値の発散を防ぐため計算時の粗さの下限を 0.05 にしています。トーンマッピングが None のときは露出補正後に 1 を超えた成分が飽和します。

メッシュ用シェーダーは描画経路とテクスチャの有無で選択します。材質と数値は描画ごとのプッシュ定数で渡すため、切り替え時のパイプライン生成は不要です。Deferred は 2 枚目の RG に八面体符号化した法線、B に粗さ、A に材質と金属度を格納します。8 ビット量子化により Forward と画素値が異なる場合があります。

デモは **3** または **4** で立方体を表示し、**T** で頂点カラーのみ → 市松模様（Nearest）→ 市松模様（Linear）→ 頂点カラーの順に切り替えます。**Space** を押している間は正面から比較できます。F2 はシーン全体の拡大縮小用で、マテリアルのフィルターとは独立しています。

```cpp
constexpr Color32 _pixels[] = {
    { 255, 255, 255, 255 }, { 64, 64, 64, 255 },
    { 64, 64, 64, 255 }, { 255, 255, 255, 255 }
};
const auto _texture = _context.CreateTexture(2, 2, _pixels);
const Material _material{
    .texture = _texture,
    .filter = TextureFilter::Nearest,
    .tint = { 1.f, 0.8f, 0.6f, 1.f },
    .shading = ShadingModel::PBR,
    .metallic = 0.8f,
    .roughness = 0.35f
};

_pipeline.SetOpaquePass([_mesh, _material](Renderer3D& draw)
{
    draw.Mesh(_mesh, Matrix4x4{}, _material);
});
```

- 上の例では UV を設定済みのメッシュを使います。各頂点は `Vertex3D{ position, color, u, v }` で作成し、左上を (0, 0)、右下を (1, 1) とします。省略した UV は (0, 0) です。
- CreateTexture は上から行順に詰めた RGBA8 の画素をコピーし、初回使用時に GPU へ転送します。入力配列は登録後に解放できます。幅と高さは正の値で、画素数は幅 × 高さに一致させます。
- ベースカラーは頂点カラー × マテリアルの色 × テクスチャ色です。範囲外の UV は端の画素に固定します。画像形式は RGBA8 UNORM です。線形ブリット対応時は初回転送時に GPU で 1×1 までのミップマップを生成します。非対応時は先頭レベルのみを使います。Linear はミップ間も補間し、N で最大 8× の異方性フィルタリングを切り替えます。非対応時は通常の Linear に戻ります。Nearest は最も近いミップを選びます。
- TextureHandle は作成元の RenderContext で共有できます。利用する描画を停止してから `_context.DestroyTexture(_texture)` で登録を解除します。GPU リソースはフレーム完了後、またはコンテキスト破棄時に解放されます。

### 半透明描画

**3** または **4** で **K** を押すと、キューブの前後に半透明の板が現れます。

~~~cpp
Material _glass;
_glass.blend = BlendMode::Alpha;
_glass.tint = { 0.1f, 0.8f, 1.f, 0.45f };
draw.Mesh(_mesh, _modelView, _glass);
~~~

BlendMode::Opaque が既定です。Alpha はストレートアルファを使います。SetOpaquePass で登録した描画から半透明を分け、カメラ空間でのメッシュ原点の Z が大きい順に描画します。同じ Z では登録順を維持します。Deferred では照明後に Forward で合成します。不透明物の深度をテストし、深度とシャドウマップには書き込みません。交差する面やメッシュ内部の三角形の順序は解決しません。Instances は半透明に未対応です。

## 2D レンダリングパイプライン

デモでは **G キーを押している間**、シーンがグレースケールになります。キーを離すかフォーカスを外すとカラーに戻ります。
座標は左上原点、右が +X、下が +Y で単位はピクセルです。

```cpp
// Initialize once per window.
RenderContext _context(hwnd);
RenderPipeline _pipeline({ DrawScene }, { DrawOverlay });

// Render once per frame.
_pipeline.Render(_context, { 0.06f, 0.08f, 0.14f, 1 }, CompositeEffect::Grayscale);
```

DrawScene と DrawOverlay はいずれも `void(Renderer2D&)` の関数かラムダです。
コールバックが参照するデータは実行時に有効である必要があります。各リスト内では登録順に実行します。

1. 最初のリストを設定した内部解像度の RGBA16F テクスチャに描画します。
2. 全画面三角形でテクスチャを読み、スワップチェーンに描画します。色調整が初期値なら `CompositeEffect::Copy` は色を維持します。
3. 2 番目のリストを合成後に重ねます。Cursor.cpp ではカーソルと線がこの段階で描かれます。

空でない描画リストごとに drawIndexed を 1 回、合成に draw を 1 回、Bloom が有効なら追加で draw を 2 回発行し、最後に 1 回だけ表示します。
従来の単一リスト形式は全パスをシーンとして扱います。単一バッチ用の RenderContext::Render も使用できます。

## 色と座標

色型は `Domain/Color/Color.h` にあります。RGBA を直接構築するときと RGB から RGBA に変換するときは、アルファを指定します。RGBA 同士の変換では変換元のアルファを使います。

```cpp
constexpr Color24 rgb{ 32, 128, 255 };
constexpr Color32 rgba{ rgb, 255 };
constexpr Color01 translucent{ rgb, 0.5f };
constexpr ColorHDR emission{ 8.f, 4.f, 2.f, 1.f };
constexpr Color32 packed = emission.ToColor32();
```

- Color24 は RGB、Color32 は RGBA の各 8 ビットです。Color32 ではアルファも明示します。
- Color01 は RGBA 各 float を構築時に 0～1 に制限します。NaN は 0 になります。
  ToColor32() は最近接の整数に丸め、ToColor24() は RGB だけを変換します。
- ColorHDR は 1 を超える値や負の値を保持します。Saturated() で明示的に Color01 に変換できます。
  これらの変換はガンマ変換やトーンマッピングを行いません。現在の 2D 出力は SDR です。
- Point2D は独立した座標型です。変換が必要な箇所で Domain/Math/Point2DConversions.h を読み込み、
  XYCast<Point2D>(vector) または XYCast<Vector2>(point) を使います。
  FloatXY は XYTraits に登録された型のメンバー型、配置、サイズ、コピー特性を検査します。
  std::bit_cast は同じビット表現の値を返します。元のオブジェクトへの参照は共有しません。

tests/RenderingTypes.cpp の static_assert はプロジェクトのビルド時に実行されます。
