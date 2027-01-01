# FShader

FShader は頂点とフラグメントの入出力をまとめて宣言する中間形式です。<br>
Windows の Vulkan・Direct3D 11・OpenGL 4.5、Android の OpenGL ES 3.0、macOS の Metal が [flat.fshader](../shader/flat.fshader) と<br>
[mesh.fshader](../shader/mesh.fshader) を共有します。頂点やマテリアルのデータを渡す処理は各描画バックエンドが担当します。<br>
ポストエフェクトとコンピュートは従来の GLSL を使います。

## Player ビルドで使う

Editor の File → Build... で Platform と Graphics API を選択し、Build を押します。<br>
変換コマンドの手動実行は不要です。Windows は既定で Vulkan、Android は OpenGL ES 3.0 固定です。<br>
Editor 自体の描画は Vulkan のままです。

プロジェクト専用のシェーダーを使う場合は、開いている .flint の隣に `Shaders` ディレクトリを作り、<br>
変更したいファイルだけをエンジンの `shader` からコピーします。

```text
MyProject/
    MyProject.flint
    Main.fscript
    Shaders/
        flat.fshader
        mesh.fshader
```

例えば、コピーした `flat.fshader` の `@fragment` で `pixel = tint;` を `pixel = vec4(tint.bgr, tint.a);` に<br>
変更してビルドすると、2D 図形の赤と青が入れ替わります。ファイルを外すと次回のビルドで標準定義に戻ります。<br>
属性の位置、型、パラメーター名は各描画処理の契約に合わせてください。<br>
任意のファイル名をマテリアルに割り当てる機能はありません。

| Player | ビルド時 | 起動時 |
| --- | --- | --- |
| Windows / Vulkan | SPIR-V を実行ファイルに組み込み | Vulkan パイプラインを作成 |
| Windows / DirectX | HLSL を Shader Model 5.0 の DXBC にコンパイルして組み込み | Direct3D 11 のシェーダーを作成 |
| Windows / OpenGL | GLSL 4.50 を検査して組み込み | OpenGL ドライバーでコンパイルとリンク |
| Android | GLSL ES を APK のネイティブライブラリに組み込み | OpenGL ES でコンパイルとリンク |
| macOS | MSL を Xcode の metal と metallib でコンパイル | アプリ内の Flint.metallib をロード |

Windows でのコマンド例です。

```powershell
./Setup.ps1 -Build -App Player -PlayerProfile Scene -GraphicsAPI DirectX -Configuration Release
./Setup.ps1 -Build -App Player -PlayerProfile Scene -GraphicsAPI OpenGL -Configuration Release
```

macOS は Mac 上で CMake、Xcode の Metal ツール、glslc と spirv-cross を用意します。<br>
後者の 2 つは PATH または VULKAN_SDK/bin から検索します。macOS では Player がビルド対象です。

```sh
cmake -S . -B out/build/macos -DCMAKE_BUILD_TYPE=Release -DFLINT_PLAYER_SCENE="$PWD/projects/Mixed/Mixed.flint"
cmake --build out/build/macos --target Player
open out/build/macos/Player.app
```

Direct3D、OpenGL、Metal の Player では `FLINT_PLAYER` を定義します。<br>
2D はスクリーン座標、3D はカメラ座標で頂点と色を渡します。メッシュには簡易の方向光を使います。<br>
Vulkan の PBR、トゥーン、ポストエフェクト、パストレーシングや<br>
デスクトップ操作系の全機能は提供していません。Android は `GL_ES` を使った別の入力形式です。

## 最小例

```glsl
fshader 1
input 0 vec2 position
input 1 vec4 color
varying 0 vec4 tint
output 0 vec4 pixel

@vertex
void main()
{
    gl_Position = vec4(position, 0.0, 1.0);
    tint = color;
}

@fragment
void main()
{
    pixel = tint;
}
```

先頭にバージョンを置き、1 行ごとに宣言します。宣言にはセミコロンを付けません。<br>
ステージ内は GLSL で記述します。バージョンと精度指定はコンパイラが生成します。

| 宣言 | 用途 |
| --- | --- |
| `input 0 vec3 position` | 頂点属性。番号はバッファの属性位置に合わせます。行列は列数分の位置を使います。 |
| `varying 0 vec4 tint` | 頂点出力とフラグメント入力の両方を生成します。末尾に `flat` を付けると補間を無効にします。 |
| `output 0 vec4 pixel` | フラグメントの色出力です。 |
| `param vec2 scale` | Vulkan のプッシュ定数または ES の uniform です。CPU 側のレイアウトや設定処理も合わせて変更してください。 |

型は float、vec2〜vec4、mat2〜mat4 を扱います。param には int と bool も指定できます。<br>
利用できる位置や型の組み合わせは出力先の GLSL と GPU の制約に従います。<br>
プラットフォーム固有のコードには `#ifdef GL_ES` を使います。<br>
Vulkan では varying の位置を明示し、ES では名前で接続します。

## DirectX・OpenGL・Metal への出力

Windows で `./Setup.ps1 -Target Windows` を実行すると、固定バージョンの Vulkan SDK から<br>
glslc と SPIRV-Cross が展開されます。導入済みの旧構成にも SPIRV-Cross が追加されます。

```powershell
cmake --build out/build/windows-x64/obj --config Debug --target FlintShaderExport
```

上記のターゲットは flat と mesh を `out/build/windows-x64/shaders/Debug/<対象>/` に一括出力します。<br>
任意のファイルを変換する場合は次のように指定します。

```powershell
$tool = './out/build/windows-x64/obj/Debug/fshader.exe'
& $tool directx shader/mesh.fshader out/build/inspect/directx
& $tool opengl  shader/mesh.fshader out/build/inspect/opengl
& $tool metal   shader/mesh.fshader out/build/inspect/metal
```

| 対象と別名 | 出力 | エントリーポイント |
| --- | --- | --- |
| directx / hlsl | Shader Model 5.1 向け .vert.hlsl と .frag.hlsl | main |
| opengl / glsl | GLSL 4.50 Core の .vert.glsl と .frag.glsl | main |
| metal / msl | Metal Shading Language 2.1 の .vert.metal と .frag.metal | flint_mesh_vert と flint_mesh_frag など |

変換には Vulkan 向けのステージを使い、glslc で SPIR-V を生成してから SPIRV-Cross に渡します。<br>
中間ファイルは出力先の `.fshader/` に残ります。対象別の処理が必要な場合は `FLINT_DIRECTX`、<br>
`FLINT_OPENGL`、`FLINT_METAL` を使って分岐できます。デスクトップ OpenGL では `GL_ES` は定義されません。

- 頂点のクリップ座標は Vulkan の正のビューポート高さを前提に Y を反転し、<br>
  OpenGL では深度を −W〜W に変換します。呼び出し側で同じ補正を重ねないでください。
- OpenGL ではプッシュ定数を std140 の uniform ブロックとして出力します。<br>
  ブロック名とバインディングを描画側で対応付けてください。<br>
  Vulkan の descriptor set は OpenGL にはないため、リソース番号が重なる場合は再割り当てが必要です。
- Metal の関数名にはファイル名の拡張子を除いた部分を使い、英数字以外をアンダースコアに置換します。<br>
  複数のシェーダーをまとめる場合は変換後の名前が重複しないようにしてください。
- 一括出力は単体のシェーダーソースです。<br>
  Player の頂点形式で出力するには単体コマンドの末尾に `--player` を追加します。

## ビルド

通常は Editor または Player のビルド時に自動変換されます。<br>
Android の初回ビルドでは Setup.ps1 が Windows 用の fshader.exe もビルドします。<br>
出力だけを確認する場合はリポジトリ直下で次のコマンドを実行できます。

```powershell
cmake --build out/build/windows-x64/obj --config Debug --target fshader
$tool = './out/build/windows-x64/obj/Debug/fshader.exe'
& $tool vulkan shader/mesh.fshader out/build/inspect/vulkan
& $tool gles shader/mesh.fshader out/build/inspect/gles
```

vulkan と gles の変換結果は .vert と .frag です。ES では C++ 埋め込み用の .inc も出力します。<br>
宣言やステージ構成の誤りは fshader が報告します。<br>
ステージ内の GLSL は Windows では glslc が、Android では起動時に GLES ドライバーが検査します。<br>
新規ファイルを描画に使う場合は、各 CMake の入力一覧と描画側のプログラム登録が必要です。
