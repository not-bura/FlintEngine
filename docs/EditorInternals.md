# Editor の内部構造

[← FlintEngine](../README.md)

## Editor の状態と文字列

[EditorHost](../src/Presentation/Editor/EditorHost.h) がシーン、プロジェクト、ワークスペース、分離ウィンドウとドラッグ状態を所有します。<br>
Win32 のコールバックは各ウィンドウから所有元を取得します。メッセージループの終了は起動側が決めます。

- [UTF8Text](../src/Domain/UTF8/UTF8Text.h) は検証済み UTF-8 を所有します。`View()` で取得した参照は所有元の寿命内で使用します。<br>
  従来の `UTF8String` は元のバッファを参照します。
- [Path](../src/Domain/IO/Path.h) は `FromUTF8()` または `FromNative()` で作成します。<br>
  UI 表示には `ToUTF8()`、OS やファイル API には `Native()` を使います。
- 文字列から Win32 の UTF-16 への変換は [Win32Text.h](../src/Presentation/Editor/Win32Text.h) にまとめています。

## Editor の描画構成

メイン、分離ウィンドウ、ドラッグプレビューはそれぞれ同じ描画経路を使います。

1. `Workspace` やウィンドウが矩形と文字を `UI::DrawCommandBuffer` に記録します。
2. [EditorRenderer](../src/Presentation/Editor/EditorRenderer.cpp) は `TextRasterizer` から取得した文字マスクをアトラスにまとめ、<br>
   頂点とインデックスを生成します。
3. [Surface](../src/Presentation/Editor/EditorRenderer.h) はアトラス変更時に `UpdateAtlas` を受け取り、毎フレーム `Present` で描画します。<br>
   座標は左上原点のピクセル、UV は左上原点の正規化座標です。入力の span は呼び出し中だけ有効です。
4. [VulkanSurface](../src/Presentation/Editor/VulkanRenderer.cpp) が GPU リソースと描画先を管理します。現時点で実装済みの描画 API は Vulkan のみです。

DirectX や OpenGL を追加する場合は `Surface` を実装し、[Windows の生成処理](../src/Presentation/Editor/Win32Renderer.h) とビルド対象に接続します。<br>
Metal で macOS に対応する場合はウィンドウ管理と `TextRasterizer` の実装も必要です。Scene と<br>
Preview は [VulkanViewport](../src/Presentation/Editor/VulkanViewport.cpp) から [SceneViewport](../src/Presentation/Scene/SceneViewport.cpp) を呼び、各パネルの Vulkan スワップチェーンに描画します。

## UI の所有関係と描画

[Workspace.fview](../assets/editor/Workspace.fview) の `row#menubar` の背景色は File、 Edit、Window と分離ウィンドウのヘッダーで共有します。<br>
Shortcuts のヘッダー、一覧、フッターは通常の要素です。配置後の矩形は `Tree::BoundsOf` で参照できます。

履歴やキー割り当てのように件数が変わる部分は `template#ID` に行の寸法や色を指定します。<br>
テンプレート自体は配置、描画、クリック判定の対象外です。<br>
各パネルは `Tree::StyleOf` からスタイルを取得し、表示範囲の行を `DrawCommandBuffer::Add` で描画します。<br>
例えば `historyRow` の高さを変えると、履歴の表示件数とクリック判定も変わります。<br>
変更は F5 で再読み込みできます。

```text
list#historyList
    template#historyRow
        @ height 24px
        @ background #1f232b
        @ color #e2eaf1
```

[FlintUI](../src/Presentation/UI/UI.h) はOSや描画APIに依存しません。[読み込み側](../src/Presentation/Editor/Layout.cpp) が生成した定義を複数のツリーで共有できます。<br>
定義は親が先に現れる順の要素配列と、クラス・プロパティの配列、文字列表を所有します。<br>
各ツリーは子と兄弟のインデックス、状態、計算済み矩形を持ちます。ハンドルは生成元のツリーでのみ有効です。

```cpp
using namespace FlintEngine::UI;
Tree _tree(FlintEngine::Editor::Parse("div\n    @ background #204060"));
DrawCommandBuffer _buffer;
_tree.Arrange({ 0, 0, 320, 200 });
_tree.Emit(_buffer);
```

[UI Showcase](../projects/UIShowcase/README.md) は File → Open Project... から `projects/UIShowcase/UIShowcase.flint` を開くか、<br>
`./projects/UIShowcase/Preview.ps1` で起動します。プロジェクト直下に `Main.fview` がある場合、<br>
Editor の Preview タブにはその UI がシーンの代わりに表示されます。F5 で再読み込みできます。<br>
単独のビューは `editor.exe ui preview projects/UIShowcase/Main.fview` で表示できます。<br>
`box-shadow: 0px 4px 8px #14274740;` の順は横移動、縦移動、ぼかし幅、色です。<br>
`none` で影を解除できます。余白や文字の背景には `background: transparent;` を使えます。

`Emit` はバッファを毎回クリアし、確保済みの容量を再利用します。<br>
`rectangles` には矩形の位置・寸法・色だけを格納します。`shadows` は影のある矩形の番号と影の設定、<br>
`corners` は角丸のある矩形の番号と半径、`labels` は文字とその直前までの矩形数、<br>
`labelOptions` はクリップや回転が必要な文字の設定を保持します。`Append` は各番号を補正して描画順を保ちます。<br>
角丸も影もないフレームでは四角形のインデックスを再利用します。<br>
バッファが定義を共有するためツリー破棄後も文字列を参照できます。<br>
命令への参照はバッファの更新・破棄まで有効です。[テスト](../tests/EditorLayout.cpp) に最小構成の動作例があります。
