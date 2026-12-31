# サンプルの実行

[← FlintEngine](../README.md)

## Vulkan サンプル（任意）

```powershell
./Setup.ps1 -Build -Samples
./out/build/windows-x64/obj/samples/Debug/Samples.exe
```

Windows x64、Visual Studio (v145)、Vulkan SDK、<br>
Dynamic Rendering 対応の Vulkan 1.3 GPU と描画・Compute・表示を兼ねるキュー を使用します。<br>
Visual Studio からも `External/Vulkan/1.4.370.0` を参照します。<br>
2D と 3D メッシュの描画では [FShader](FShader.md) を使います。`shader/flat.fshader` と `shader/mesh.fshader` を編集すると、<br>
次のビルドで対象プラットフォームのシェーダーが再生成されます。<br>
Windows は glslc で SPIR-V に変換し、Android は GLSL ES を埋め込みます。`FlintShaderExport` ターゲットで<br>
DirectX 向け HLSL、デスクトップ OpenGL 向け GLSL、Metal 向け MSL も生成できます。

## サンプルと起動処理

Windows と Android のサンプルは `src/Presentation/Application.h` の `RunApplication(Window&)` を実装します。<br>
共通のフレームループは `return window.Run([&]() { /* 描画 */ });` です。

Windows では `src/Presentation/Entry.cpp` の wWinMain がウィンドウを作成します。<br>
`Window::TryCreate` はタイトルの UTF8String を呼び出し中に UTF-16 に変換し、<br>
幅と高さをクライアント領域のピクセル数として扱います。<br>
Windows 専用の `Run(onMessage, onFrame)` では MSG を処理できます。最小化中は描画を休止します。

### Android

Android SDK 35、NDK 27.0.12077973、CMake 3.22.1 を使います。<br>
APK は `android/build/outputs/apk/debug/` に生成されます。

~~~powershell
./Setup.ps1 -Target Android -Build
~~~

Android 8.0 以降が対象です。`AndroidEntry.cpp` の android_main からアプリを呼び出します。<br>
起動直後には描画面がない場合があります。<br>
`Window::Run` は Activity が再開済みで描画面がある間だけフレームを実行します。<br>
`NativeHandle()` の ANativeWindow* は OS から借りたもので、フレームごとに取得してください。

Setup.ps1 からの Android ビルドは既定で `projects/Android/Android.flint` と同じフォルダの `Game.fscript` を<br>
使用します。Windows ホストで fscript をビルドして C++ を生成し、 NDK でコンパイルします。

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

独自のアプリをリンクする際は、<br>
サンプル側のソースをビルド対象から外して `src/Presentation/Application.h` の RunApplication を実装します。
