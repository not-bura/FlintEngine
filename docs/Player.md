# Player の配布

[← FlintEngine](../README.md)

## Editor からビルドする

File → Build... でドッキング可能な Build パネルを開きます。各設定をクリックして切り替え、<br>
Build で保存済みのプロジェクトをビルドします。出力先は `out/dist/<プロジェクト名>/<Player>/<モード>/` です。<br>
同名のプロジェクトは出力先を共有します。ソースツリーと各プラットフォームのビルド環境が必要です。

## プラットフォーム別の設定

### Windows x64

Release 版を生成します。Graphics API は Vulkan が既定です。<br>
クリックすると DirectX 11 と OpenGL 4.5 に切り替わり、出力先の末尾に `DirectX` または `OpenGL` が付きます。<br>
プロジェクトの `Shaders/flat.fshader` と `Shaders/mesh.fshader` を自動変換します。<br>
[環境別のビルド手順と対応範囲](FShader.md) を参照してください。

Scene は Interpreter、JIT、AOT、2D はさらに Off を選べます。<br>
Scene の AOT はプロジェクトと同じフォルダの Main.fscript を player.exe に組み込みます。<br>
2D のスクリプトには同じフォルダの Main.fscript と BackgroundBlue が必要です。

> [!WARNING]
> AOT は信頼できるコードにのみ使用してください。

### Android

現在のプロジェクトを assets/main.flint として Debug APK に含め、OpenGL ES 3.0 で 2D と 3D を描画します。<br>
シーンの更新には Interpreter または AOT、スクリプトなしなら Off を選べます。<br>
初回の SDK セットアップは事前に済ませてください。

### macOS

Mac 上の CMake ビルドで Metal 用シェーダーと Player.app を生成します。

## 2D と Scene の違い

既定の `2D` は Rectangle、Triangle、Circle と Camera を描画します。<br>
それ以外の要素は読み飛ばし、描画できる図形がない場合はエラーになります。<br>
Vulkan の 2D 専用描画モジュールは 3D 用シェーダーを含みません。<br>
`Scene` は [FlintScript によるシーンの一括ビルド](ScenePrograms.md) に対応します。<br>
Windows 版で Vulkan を選択した場合は Vulkan 1.3 が必要です。

## PowerShell で Windows 版をビルドする

```powershell
./Setup.ps1 -Build -App Player -Configuration Release
./out/build/windows-x64/obj/player/Release/player.exe
cmake --install out/build/windows-x64/obj --config Release --component Player --prefix out/dist/player
```

配布時は `player.exe` と `main.flint` に加え、Scene 構成では `Scenes` フォルダも含めます。<br>
初期シーンは Shapes2D です。<br>
別のシーンは `player.exe path/to/project.flint` で指定するか、CMake の `FLINT_PLAYER_SCENE` に設定します。<br>
ビルド先の main.flint は Player のビルド時に更新されるため、編集には元のファイルを使います。<br>
`--smoke` を先頭に指定すると非表示でフレームを描画し、成功時に終了値 0 を返します。
