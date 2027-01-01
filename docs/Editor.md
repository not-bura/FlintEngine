# Editor

[← FlintEngine](../README.md)

Win32 でウィンドウを管理し、 Vulkan で UI を描画します。文字の整形とマスク生成には<br>
Windows 標準の DirectWrite を使い、マスクを Vulkan テクスチャにキャッシュします。<br>
Scene と Preview はそれぞれドッキング領域内に Vulkan の描画面を持ちます。

## サンプルプロジェクト

通常の Editor ビルドで全サンプルを実行できます。Ctrl+O で下表のファイルを開き、<br>
Scene または Hierarchy でオブジェクトを選び、 Inspector で編集します。Ctrl+S で保存できます。

| キー | プロジェクト | 内容と編集対象 |
|---|---|---|
| 2 | [Shapes2D](../projects/Shapes2D/Shapes2D.flint) | 四角・三角・円。位置 XY、回転 Z、スケール XY |
| 3 | [Cube](../projects/Cube/Cube.flint) | 回転する立方体と床の Transform |
| 4 | [Mixed](../projects/Mixed/Mixed.flint) | 2D 図形と立方体と床の合成 |
| 5 | [Terrain](../projects/Terrain/Terrain.flint) | ストリーミング地形全体の Transform。初期カメラでは自動移動 |
| 6 | [City](../projects/City/City.flint) | 129 × 129 個のインスタンス群全体の Transform |
| 7 | [Cornell](../projects/Cornell/Cornell.flint) | パストレーシング。球の位置 XZ と直径（スケール X）。球は箱の内側に配置 |
| 8 | [StudioPBR](../projects/StudioPBR/StudioPBR.flint) | トーラス、四面体、円柱の Transform と PBR 表示 |
| 9 | [StudioToon](../projects/StudioToon/StudioToon.flint) | 同じ3モデルをトゥーン表示 |
| — | [Android](../projects/Android/Android.flint) | Android の上下2色の画面を Windows の矩形で再現 |

## シーンの操作と再生

**Scene** と **Preview** は同じ Vulkan レンダリングパイプラインを使います。<br>
3D の Scene では右ドラッグで視線を変え、右ボタンを押しながら WASD と QE で移動し、<br>
ホイールで画角を調節します。Scene での視点移動はプロジェクトの Camera を変更しません。<br>
クリック選択は 2D 図形の形状と 3D モデルの投影範囲を使います。<br>
個々の三角形やインスタンスは判定しないため、重なったモデルは Hierarchy から選択できます。

**Play** で未保存の編集を含むシーンを1つ複製し、 Preview タブに切り替えます。<br>
再生中は Scene と Preview が同じオブジェクトと時間を共有します。<br>
カメラは独立しており、Scene だけを表示しても再生は続きます。Preview をクリックすると入力が再生中のシーンに移り、<br>
Esc で Editor に戻ります。Pause と 1/60 秒ずつのコマ送りは両方のビューに反映されます。

再生中の Hierarchy と Inspector は再生用のシーンを編集します。<br>
**Stop で再生中の変更を破棄し、再生前の編集状態と Undo 履歴に戻ります。** 保存と<br>
下書きの対象は再生前の編集データです。Android の実機版は従来の Gradle ビルドを使います。

単体実行も必要なら `./Setup.ps1 -Build -Samples` で `Samples.exe` を追加します。例として<br>
`./out/build/windows-x64/obj/samples/Release/Samples.exe ./projects/StudioPBR/StudioPBR.flint` を実行します。

```powershell
cmake --preset windows-x64
cmake --build --preset windows-debug --target Editor
./out/build/windows-x64/bin/Debug/editor.exe
```

## プロジェクトと下書き

初回は Empty で起動します。Hierarchy の「+ Create Scene」でカメラ、ライト、<br>
キューブを含むシーンを作成し、保存先を決めずに編集できます。タイトルの `*` は未保存の変更を示します。

| File メニュー | 操作 |
| --- | --- |
| New Project（Ctrl+N） | 新しい `.flint` ファイルに初期シーンを作成。既存ファイルへの上書きは拒否 |
| Open Project（Ctrl+O） | 同じ Editor 内でプロジェクトを開き、対応する下書きがあれば復元 |
| Save Project（Ctrl+S） | 編集内容を保存。未指定なら保存先を選択 |
| Save As（Ctrl+Shift+S） | 名前を付けて保存して切り替え |
| Close Project | プロジェクトを閉じ、プロジェクト未指定の下書きに戻る |

編集後約600ms、切り替え時、終了時に `editor.exe` と同じ階層の `Recovery/` に下書きを退避します。<br>
書き込み可能な場所に ZIP を展開してください。起動時は `Empty.draft` を復元します。<br>
Editor 配下のプロジェクトは相対パスで識別するため、<br>
`Recovery/` と一緒にフォルダごと移動しても復元できます。外部のプロジェクトは絶対パスで識別します。<br>
保存後に外部で内容が変わった場合や下書きの破損時は、該当する下書きを `.bak` として残します。

他の人に配布する ZIP には個人の下書きが入らないよう、`Recovery/` を含めないでください。<br>
`cmake --install` は下書きをコピーしません。

プロジェクトにはシーンの有無、各オブジェクトの ID・名前・親子関係・コンポーネント名・Transform と<br>
選択位置を保存します。すべて形式 0.1.0 で保存し、追加コンポーネントと数値プロパティも保持します。<br>
Undo 履歴とドッキング配置は保存対象外です。

開発時は [assets/editor/Workspace.fview](../assets/editor/Workspace.fview) を直接読みます。<br>
実行ファイルの隣に `assets/editor/Workspace.fview` があれば、そちらが優先されます。<br>
UTF-8 で保存し、F5 で再読み込みします。<br>
選択・編集値・履歴は維持され、構文エラーの場合は行番号を表示して元の配置を維持します。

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

- ルートは1つ、インデントは4スペースです。`row` は横、それ以外は縦に配置します。<br>
  要素名の後に任意の一意なID、クラス、引用符付き文字列を書けます。
- ルートの前に `style "Workspace.fstyle"` と書くと、同じディレクトリのスタイルを各パネルにも適用します。<br>
  複数ファイルを順に指定でき、F5 で再読み込みできます。
- 例として `button#save.primary` には `button { height: 24px; }`、<br>
  `.primary { color: #ffffff; }`、 `#save { background: #245080; }` が適用されます。<br>
  対応するプロパティは `width`、`height`（px または %）、`background`、`color`（#RRGGBB）、<br>
  `border-radius`（0 以上の整数 px）です。角丸は `.fview` の `@ border-radius 6px` または<br>
  `.fstyle` の `.primary { border-radius: 6px; }` で指定します。半径の上限は短辺の半分です。<br>
  優先順位はプロパティごとに `@`、ID、クラス、要素名の順で、同順位なら後の指定が優先されます。
- `@ 名前 値` は子要素より前に1行ずつ書きます。幅と高さには非負の整数pxか0〜100%を指定できます。<br>
  並び方向のサイズを省略した子は残りを均等に分けます。<br>
  色は `color` と `background` に #RRGGBB で指定します。
- File → Reload UI または F5 で再読み込みできます。`@ enabled false` でボタンを無効化できます。
- 各ドックの内部は [Panels](../assets/editor/Panels) 内の同名のファイルに定義します。<br>
  Workspace.fview の各 panel の子に `include "Panels/Hierarchy.fview"` のように書きます。<br>
  パスは Workspace.fview 基準で、展開後の ID は全パネルで一意にします。配布時は Panels も同梱します。

## パネルの操作

| パネル | 操作 |
| --- | --- |
| Hierarchy | + New でルート、+ Child で選択中の子を作成。名前の左の三角で折りたたみ・展開できます。Copy と Delete は子孫もまとめて複製・削除します。 |
| Inspector | 名前のクリックで改名、軸の Shift+クリックで数値入力。最初の入力で全体を置換し、Enter または同じウィンドウの別の場所をクリックして確定、Esc でキャンセルします。 |
| Project | 開いた .flint のあるフォルダーを起点に、フォルダーのクリックで移動、Up で上へ移動、Refresh で再取得。ファイルを選ぶと名前とバイト数を表示します。 |
| Console | 編集や保存、入力エラーなどを新しい順に最大 512 件表示。All / Errors で絞り込み、Clear で消去します。 |

現在の上限はシーンあたり 4,096 オブジェクト、ルートからの深さ 64、<br>
オブジェクト名は UTF-8 で 128 バイトです。親子関係はツリーの構造と編集単位に使います。
- Raw文字列、プロパティブロック、言語命令、コメントは未対応です。

## ショートカット

Edit → Shortcuts... で開きます。初回は分離ウィンドウに表示され、他のタブと同様にドラッグでドッキング、<br>
ダブルクリックで分離できます。ドッキング後にもう一度メニューから開くと該当タブを選択します。

Personal、Project、Editor、Default の順で最初の有効な層を採用し、<br>
その層に登録された複数のキーを使えます。青緑は有効なキー、赤は上位の別コマンドと競合したキーです。<br>
同じ層の重複は登録時に拒否します。メニューには最初の有効なキーと残りの件数を表示します。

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

変更は即時保存されます。Default は読み取り専用です。キーボードの Ctrl+Z / Ctrl+Y に加えて、<br>
マウスの戻る（MouseBack）で Undo、進む（MouseForward）で Redo できます。

| 保存対象 | 保存場所 |
| --- | --- |
| Editor の割り当て | editor.exe 横の `Settings/Shortcuts.cfg` |
| Personal の割り当て | `Settings/Users/<Windows SID>/Shortcuts.cfg` |
| Project の割り当て | 例として `Demo.flint` の隣の `Demo.flint.shortcuts` |
| プロジェクト別の有効・無効 | `Demo.flint.user/<Windows SID>/Shortcuts.cfg` |
| プロジェクト未指定時の有効・無効 | `Settings/Users/<Windows SID>/Shortcuts.cfg.state` |

各層の割り当てには変更したコマンドだけを記録し、既定のキーを保つ場合は追加・削除の差分を保存します。<br>
層の設定、コマンドごとの例外、キーの無効化は User 設定に分けて記録します。<br>
従来の個人設定に含まれていたオン・オフはプロジェクト未指定時の設定として読み込みます。<br>
共有する ZIP からは `Settings/Users/` と `*.flint.user/` を除外してください。

## ドッキングとメニュー

下段の History タブまたは Window → History で作成・複製・削除・改名・Transform の編集履歴を開けます。<br>
現在位置は青緑色、Redo できる操作は薄い文字で表示します。<br>
任意の行をクリックするとその操作直後の状態に移動し、 Initial State で最初の編集前に戻ります。<br>
マウスホイールで履歴をスクロールできます。途中の状態から編集すると、その先の Redo 履歴は破棄されます。

File、Edit、Window のドロップダウンは専用の Win32 ポップアップに Vulkan で描画します。<br>
親ウィンドウの外にも展開でき、メニュー見出しのあるモニターの作業領域に配置します。<br>
F10 と矢印キーで移動し、Enter で選択、Esc で閉じます。

タブをドラッグすると水色の枠で移動先を確認できます。<br>
中央に落とすとタブに加わり、四辺では領域を分割します。最後のタブを移すと空の領域は自動で閉じます。<br>
境界をドラッグすると比率が変わります。Esc でドラッグを取り消せます。

Window → List は分離中のタブを含めて表示し、選択したタブを前面に出します。<br>
Add でパネルを追加し、Delete で指定したタブだけを閉じます。同じ種類のパネルを複数開くこともできます。

Window → Layout と Package は管理画面のプレビューです。<br>
レイアウトの保存やパッケージのインストールは未実装です。<br>
Window → Reset Layout で読み込み時の配置に戻ります。<br>
配置変更はメモリ内のみで、F5 と再起動時には [Workspace.fview](../assets/editor/Workspace.fview) の配置になります。

### ウィンドウ分離

- メインのタブをダブルクリックするか、ウィンドウ外の空き領域にドラッグすると分離できます。<br>
  選択・Transform・Undo履歴は全ウィンドウで共有します。
- メインと分離先のどちらもドロップ先にできます。<br>
  パネル中央またはタブ列へのドロップでタブを追加し、四辺へのドロップで分割します。<br>
  分離先同士でも移動でき、最後のパネルを移すと空のウィンドウは閉じます。
- メインではメニュー、分離先ではタブがウィンドウ操作ボタンと同じ段に並びます。<br>
  余白をドラッグするとウィンドウが移動し、余白のダブルクリックで最大化・復元できます。<br>
  角の丸みはWindowsの標準設定に従います。
- 分離先のタブをダブルクリックするとそのパネルだけがメインに戻ります。<br>
  分離ウィンドウ右上の「×」はそのウィンドウ内のタブをすべて閉じます。
- タブの右クリックメニューから Close を選ぶと、そのタブを閉じます。<br>
  分離ウィンドウの最後のタブを閉じると、そのウィンドウも閉じます。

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
                panel#preview "Preview"
                    viewport#previewView
            tabs
                panel#inspector "Inspector"
                    label#selection
```

- `dock` の直下には1要素を置きます。`horizontal` は左右、`vertical` は上下に2要素を分けます。<br>
  `ratio` は最初の領域の割合で、既定値は 0.5です。<br>
  `tabs` にはIDとタイトルを持つ `panel` を 1つ以上並べます。
- `menu` の下に `menuitem` を置きます。`@ command` は `reload`、`exit`、`undo`、`redo`、<br>
  `reset`（Transform）、`layout`（配置）、 `show-パネルID` に対応します。処理は [Menu.cpp](../src/Presentation/Editor/Menu.cpp) で解決します。
- F10 でメニューを開き、左右でメニュー、上下で項目を選択します。<br>
  Enter で実行、Esc で閉じます。履歴のない Undo / Redo は選択できません。

Scene / Preview と Project / Console は独立して切り替えられます。<br>
Inspectorの各軸は左クリックで増加、右クリックで減少します。移動は0.5単位、回転は5度、拡縮は 0.1単位です。<br>
Resetで初期姿勢に戻し、Ctrl+ZとCtrl+Yで編集を取り消し・再実行できます。

シーンの型は `src/Domain/Scene`、サンプルシーンと編集履歴は `src/Application/Editor`、<br>
画面と入力は `src/Presentation/Editor` にあります。<br>
Editor と単体版は `FlintViewport` を共有し、Editor 内の再生は同じプロセスで行います。

## 独自コンポーネント

`assets/component/Health.component` のように UTF-8 のファイルを置きます。<br>
拡張子を除いたファイル名がコンポーネント名になります。<br>
実行ファイル隣の assets/component を優先し、変更は次回起動時に反映します。

```text
# key type default min max label
points int 100 0 1000 "Hit points"
regen float 0 0 100 "Regen per second"
invincible bool 0 0 1 "Invincible"
```

キー、型、初期値、最小値、最大値、表示名の順です。<br>
int は整数、float は単精度、bool は 0 または 1 を入力します。<br>
範囲は両端を含み、±10000000 以内です。1 エンティティにつき合計 256 項目まで保存できます。

```powershell
cli.exe scene edit projects/Cube/Cube.flint hero.flint select cube `
    add-component Health set-property Health points 75
cli.exe scene inspect hero.flint
```

JSON の `properties.Health` に定義、 `entities[].values` にコンポーネント名・キー・数値を返します。<br>
Editor のコンソールでは `select cube`、 `add-component Health`、 `set-property Health points 75` を<br>
1行ずつ実行できます。Inspector は Next で項目を切り替え、値をクリックして入力し Enter で確定します。

追加時に初期値を保存します。未保存の項目には定義の初期値を表示し、<br>
既存値は定義を変更・削除しても保持します。コンポーネントを削除すると対応する値も削除されます。<br>
定義は編集用で、回復などのゲーム処理は別途実装が必要です。
