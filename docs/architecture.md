# FlintEngine のツール構成

## 実装済みの境界

依存する側から利用先に向けて矢印を記載しています。

```text
cli.exe    ────────────────────────────────────────────┐
editor.exe → FlintEditorWindow → FlintWorkspace ───────┤
                  │                                    ↓
                  ├→ FlintEditorRenderer          FlintToolCore
                  └→ FlintSampleRuntime                ├→ FlintApplication → FlintDomain
                       └→ FlintRendering               ├→ FlintUI → FlintDomain
                                                       └→ FlintInfrastructure → FlintDomain
```

- シーンの編集は Application/Editor/Actions.cpp から SceneSession に渡します。データの変更、履歴、選択は SceneSession が所有します。
- バッチ処理は両実行ファイルから同じ RunBatch を呼び出します。FlintToolCore は UI の構文解析とツリー、ドック、メニュー構築までを共有します。CLI の検証ではターミナル、各種パネル、描画デバイス、プロジェクト復旧処理を起動しません。
- ウィンドウや入力状態に依存する操作は現在の画面に対して実行します。起動中の Editor へのリモート接続は未実装です。
- STATIC ターゲットはコンパイルと依存関係の単位です。両実行ファイルにリンクされる共通コードは配布時に重複する場合があります。

## 機能を追加するとき

1. 新しい操作は Application/Editor/Actions.h の Action と Actions に登録します。既存処理への別名なら assets/command の追加だけで済みます。コマンド定義から任意のシェルを実行する経路はありません。
2. 編集は ApplyEdit に集約し、GUI とバッチで同じ結果になることを tests/CommandParity.cmake で確認します。状態を持つ UI の処理は FlintWorkspace に置きます。
3. 外部ファイルは用途別に配置します。assets/command は操作の割り当て、assets/editor は画面定義、assets/icon は Editor 配布用の画像です。実行ファイルの隣の各ディレクトリを優先し、存在しない場合は開発ツリーへフォールバックします。配布先では各ディレクトリをまとめて更新してください。
4. CLI 単体の構成では FLINT_BUILD_EDITOR、FLINT_BUILD_SAMPLES、BUILD_TESTING を OFF にしてビルドします。FlintWorkspace や Vulkan を必要とする依存を追加しないでください。

## 配布と検証

```powershell
cmake --install out/build/windows-x64 --config Release --component CLI --prefix out/dist/cli
cmake --install out/build/windows-x64 --config Release --component Editor --prefix out/dist/editor
```

両方を同じ場所に置く場合は --component を省略するとコマンドと UI ファイルを共有できます。配布物は新しいフォルダで計測します。実行ファイル、共通アセット、Editor 専用アセットの容量を分けて記録します。圧縮や外部化による exe の変化だけでは、総容量や起動時間への影響を判断できません。

## 次の分離候補

- Editor のビューポートは現在 FlintSampleRuntime を直接参照します。描画対象に必要なデータ、更新、描画の契約を定め、サンプル実装を交換可能にするのが次の候補です。サンプル全件の再生、停止、リサイズ、再生中の編集分離を確認します。
- アイコン描画では、UI 定義から論理名で参照し、表示対象の画像だけを読み込みます。複数ウィンドウ間で CPU 側のデータを共有し、GPU リソースの寿命は描画デバイスの所有者に合わせます。現在は配布とディレクトリ解決までの対応です。
- 編集データは階層・履歴を維持します。実行時は再生用コピーから始め、同種コンポーネントの一括更新に時間がかかる場合に限定して連続配列化を検討します。
