# FlintEngine

FlintEngine は、映画・アニメ制作、レンダリング、ツール開発、ゲーム開発に使える C++ 製の汎用エンジンです。<br>
Editor で 2D・3D シーンを編集し、CLI や MCP からシーンの検証や編集を自動化できます。

## Windows で始める

- **開発環境**　Visual Studio 2026（C++ によるデスクトップ開発、CMake ツール）、Vulkan SDK
- **実行環境**　Vulkan 1.3 と Dynamic Rendering に対応した GPU とドライバー

リポジトリ直下の PowerShell でビルドし、Editor を起動します。

```powershell
./Setup.ps1 -Build
./out/build/windows-x64/bin/Debug/editor.exe
```

[ビルド設定とトラブル対処](docs/Build.md)

## サンプルを試す

**Ctrl+O** でプロジェクトを開き、**Hierarchy** でオブジェクトを選びます。<br>
**Inspector** で位置や大きさを調整し、**Play** で再生します。

- [Shapes2D](projects/Shapes2D/Shapes2D.flint) で図形を配置する
- [Cube](projects/Cube/Cube.flint) で立方体の回転を確認する
- [StudioPBR](projects/StudioPBR/StudioPBR.flint) と [StudioToon](projects/StudioToon/StudioToon.flint) で質感を比べる
- [Cornell](projects/Cornell/Cornell.flint) でパストレーシングを試す

> **Stop** で再生中の変更は破棄されます。変更を残すには、停止後に編集して **Ctrl+S** で保存します。

## ドキュメント

| 分野 | ガイド |
| --- | --- |
| シーン制作 | [Editor の操作](docs/Editor.md) · [プロジェクトと World](docs/Worlds.md) · [パッケージ管理](docs/PackageManager.md) |
| 実行と配布 | [サンプルの実行](docs/Samples.md) · [Player のビルドと配布](docs/Player.md) |
| スクリプト | [FlintScript](docs/FlintScript.md) · [標準ライブラリ](docs/Std.md) · [シーンの一括ビルド](docs/ScenePrograms.md) |
| 自動化 | [CLI](docs/CLI.md) · [Codex との連携](docs/Codex.md) · [MCP の仕様](docs/MCP.md) |
| レンダリング | [描画の基礎](docs/Rendering.md) · [レンダリングパイプライン](docs/RenderPipeline.md) · [描画設定と最適化](docs/Graphics.md) |
| アセット | [モデルとマテリアル](docs/Materials.md) · [シェーダー](docs/FShader.md) · [テクスチャ](docs/FTexture.md) |
| エンジン開発 | [開発環境とビルド](docs/Build.md) · [アーキテクチャ](docs/architecture.md) · [Editor の内部構造](docs/EditorInternals.md) |
| リリース | [バージョンと互換性](docs/Version.md) · [ブランチ運用とリリース](docs/Branching.md) |

[MIT License](LICENSE)
