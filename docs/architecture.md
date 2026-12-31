# FlintEngine のツール構成

## ソースの配置

- Domain はシーンの規則、FlintScript の命令と評価、グラフ変換を扱います。
- Application は編集、シミュレーション、シーンとスクリプトの連携を担当します。<br>
  FlintScriptCompiler は引数解析を含まず、文字列からコンパイルできます。
- Infrastructure はファイル入出力、描画バックエンド、<br>
  アセンブリの読み込み、JIT とネイティブコード生成を実装します。
- Presentation は Editor、CLI、MCP、Player、Samples、fscript の入口とシーン表示を担当します。<br>
  MCP のプロトコル処理は Presentation/MCP 内で独立してビルドします。

## 実装済みの境界

依存する側から利用先に向けて矢印を記載しています。

```text
flint-mcp.exe → MCPProtocol + FlintToolCore
cli.exe     → FlintToolCore → FlintApplication → FlintSceneIO → FlintDomain
editor.exe  → FlintEditorWindow → FlintWorkspace → FlintToolCore
            → FlintViewport → FlintScene2D → FlintRendering
player.exe  → FlintScene2D + FlintRendering2D             (2D)
            → FlintViewport → FlintScene2D           (Scene)
```

- シーンの編集は Application/Editor/Actions.cpp から SceneSession に渡します。<br>
  データの変更、履歴、選択は SceneSession が所有します。
- [MCP](MCP.md) と CLI は Presentation/Shared で照会、編集、レポート生成を共有します。<br>
  MCPProtocol はエンジンに依存しません。
- バッチ処理は Editor と CLIから同じ RunBatch を呼び出します。<br>
  FlintToolCore は UI の構文解析とツリー、ドック、メニュー構築までを共有します。<br>
  CLI の検証ではターミナル、各種パネル、描画デバイス、プロジェクト復旧処理を起動しません。
- ウィンドウや入力状態に依存する操作は現在の画面に対して実行します。<br>
  起動中の Editor へのリモート接続は未実装です。
- STATIC ターゲットはコンパイルと依存関係の単位です。<br>
  複数の実行ファイルにリンクされる共通コードは配布時に重複する場合があります。

## 機能を追加するとき

1. 新しい操作は Application/Editor/Actions.h の Action と Actions に登録します。<br>
   既存処理への別名なら assets/command の追加だけで済みます。<br>
   コマンド定義から任意のシェルを実行する経路はありません。
2. 編集は ApplyEdit に集約し、GUI とバッチで同じ結果になることを<br>
   tests/CommandParity.cmake で確認します。状態を持つ UI の処理は FlintWorkspace に置きます。
3. 外部ファイルは用途別に配置します。<br>
   assets/command は操作の割り当て、assets/editor は画面定義、assets/icon は Editor 配布用の画像です。<br>
   実行ファイルの隣の各ディレクトリを優先し、存在しない場合は開発ツリーへフォールバックします。<br>
   配布先では各ディレクトリをまとめて更新してください。
4. CLI または MCP 単体の構成では FLINT_BUILD_EDITOR、<br>
   FLINT_BUILD_SAMPLES、BUILD_TESTING を OFF にしてビルドします。<br>
   FlintWorkspace や Vulkan を必要とする依存を追加しないでください。

## 配布と検証

```powershell
cmake --install out/build/windows-x64/obj --config Release --component MCP --prefix out/dist/mcp
cmake --install out/build/windows-x64/obj --config Release --component CLI --prefix out/dist/cli
cmake --install out/build/windows-x64/obj --config Release --component Editor --prefix out/dist/editor
```

複数のツールを同じ場所に置く場合は --component を省略するとコマンドと UI ファイルを共有できます。<br>
配布物は新しいフォルダで計測します。<br>
実行ファイル、共通アセット、Editor 専用アセットの容量を分けて記録します。<br>
圧縮や外部化による exe の変化だけでは、総容量や起動時間への影響を判断できません。

## 描画と実行時データ

- Domain/Scene の SceneData はシーンの状態と名前の検証、WorldTransforms は階層の座標変換を<br>
  担当します。Application/Scene に SceneSerializer と WorldDocument の宣言を置き、<br>
  Infrastructure/IO の FlintSceneIO が読み書きを実装します。SceneSession は履歴、選択、<br>
  未知のフィールドを含む元のワールドを保持します。Player は SceneData だけを受け取ります。
- Editor の表示先は Presentation/Scene/Viewport.h の契約を使います。<br>
  現在は Editor ターゲットで FlintViewport をリンクして実装を供給します。<br>
  表示先が参照するオブジェクト配列と ViewportState は呼び出し側が所有します。
- FlintScene2D は元の配列インデックス、形状、モデル行列を描画順のまま連続配列にまとめます。<br>
  クリック判定は同じ行列を逆変換し、手前の図形から順に調べます。<br>
  インデックスはシーンの更新まで有効です。<br>
  サンプルのビューポートは初回描画時に生成し、シーン更新で破棄します。<br>
  カメラと画面サイズを反映した変換は描画時に適用します。WorldTransforms は親が先に並ぶシーン配列を<br>
  走査し、ローカル変換や親のインデックスが変わった要素とその子孫の行列を再計算します。
- EntityId は保存した文字列 ID を保持します。<br>
  配列位置とは独立し、削除済み ID の再読み込み後の再利用は防ぎません。<br>
  SceneObject は必須の Transform と従来の主コンポーネントを持ち、追加の名前と独自のプロパティ値は<br>
  ComponentData にまとめて読み取り専用で共有します。任意の型のデータを格納する汎用 ECS は未実装です。
- Application/Editor/ComponentSchema.h は Transform の各項目のキー、表示名、メンバー参照、<br>
  操作刻みを定義します。Inspector と履歴、scene inspect と set-property が参照します。<br>
  Player はこの編集用定義を必要としません。Domain/Scene/Shape2D.h がコンポーネント名を図形に変換し、<br>
  Scene2D は解決済みの図形を描画とクリック判定に使います。
- ComponentCatalog は .component 定義を初回に読み込み、プロセス内で共有します。<br>
  MCP、CLI と Inspector の編集入力は ApplyEdit に集約します。<br>
  形式 0.1.0 は追加コンポーネント一覧の後に項目数と「所有コンポーネント名、キー、<br>
  数値」の組を保存します。SceneSerializer は編集用定義を読み込まず、シーン内の値を保持します。<br>
  定義変更時に既存の数値を自動変換しません。
- SceneObjects は編集と再生で配列を共有し、共有中に Write すると配列全体をコピーします。<br>
  履歴と選択はセッションごとに管理します。<br>
  配列への参照は編集をまたいで保持せず、SceneView から取り直します。
- コマンド一覧はウィンドウを分離・複製しても同じ読み取り専用データを共有します。<br>
  UI 再読み込み時に新しい一覧に切り替えます。アイコンは配布のみ対応しています。
- Player のプロファイルを CMake で選択します。2D 版はサンプル実装をリンクしません。<br>
  2D 版では FlintRendering2D を選び、平面描画、合成、ブルーム用の 5 本のシェーダーだけを生成します。<br>
  Editor と Samples は FlintRendering を使用します。<br>
  ビルドとインストールは README の Player 節を参照してください。

## 描画モジュールの検証

FlintScene2D はシーンの変換と選択判定を Scene2D.cpp に、描画コマンドの生成を<br>
DrawScene2D.cpp に分けています。Scene2DPicking は Vulkan の初期化なしで実行できます。<br>
静的な 2D Player では画面サイズが変わったときだけ CPU 上の頂点とインデックスを再作成します。<br>
動的な編集を扱う Editor ではこの固定シーン向けのキャッシュを使用しません。

FlintRendering2D と FlintRendering は同じ RenderContext の異なるビルドです。<br>
一つの実行ファイルにつき一方を選択します。2D 版はメッシュ、レイトレーシング、マスク、<br>
追加ポスト処理の入力を拒否します。シェーダーの依存関係は cmake/Vulkan.cmake で管理します。<br>
両方を使ったビルド先には過去の生成物が残り得るため、シェーダー本数は新しいビルド先で確認します。

```powershell
cmake --preset windows-x64 -B out/build/flat-check -DFLINT_BUILD_EDITOR=OFF `
    -DFLINT_BUILD_PLAYER=ON -DFLINT_PLAYER_PROFILE=2D
cmake --build out/build/flat-check --config Release --target Player Scene2DPicking
ctest --test-dir out/build/flat-check -C Release -R "Player|Scene2DPicking" --output-on-failure
```
