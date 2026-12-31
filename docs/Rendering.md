# 描画の基礎

[← FlintEngine](../README.md)

## 変換行列

`src/Domain/Math` の Matrix4x4 と Matrix3x3 は既定で単位行列です。<br>
列優先で列ベクトルに掛けるので、積 A × B では B から適用します。回転角はラジアンです。<br>
TransformPoint はアフィン変換の位置、 TransformDirection は平行移動を含まない方向を扱います。<br>
透視除算は行いません。

~~~cpp
const auto _view = camera.View();
const auto _model = Matrix4x4::Translation(0, 0, 5) * Matrix4x4::RotationY(angle);
draw.Mesh(mesh, _view.MultiplyAffine(_model), material);
~~~

Matrix4x4 は GLSL の mat4 と同じ 64 バイトで、GPU 転送時の並べ替えは不要です。<br>
一般の積には `operator*`、両方の最終行が (0, 0, 0, 1) の場合は `MultiplyAffine` が使えます。<br>
x64 の実行時は SSE2、非対応環境ではスカラーで計算します。一般の積は定数評価にも対応します。

~~~cpp
draw2D.SetTransform(Matrix3x3::Translation(320, 180) * Matrix3x3::Rotation(angle));
draw2D.Rect({ -40, -20 }, 80, 40, color);
draw2D.ResetTransform();
~~~

SetTransform は以降に追加する図形の頂点に適用され、線幅や円の輪郭も一緒に変換されます。<br>
ResetTransform または Clear で解除されます。

x64 Native Tools Command Prompt で行列積の比較を実行できます。1,024 組を 2,000 回処理し、<br>
計測順を変えながら 9 回の中央値を表示します。アプリのフレーム時間とは別の CPU 単体テストです。

~~~bat
cl /std:c++20 /O2 /GL /DNDEBUG /EHsc /Isrc /Fox64\ /Fex64\MatrixBench.exe ^
    tests\MatrixBenchmark.cpp src\Domain\Math\Matrix4x4.cpp ^
    /link /LTCG && x64\MatrixBench.exe
~~~

## プリミティブとマテリアル比較

`8` で PBR、`9` で Toon を表示します。`0` で全体 → ドーナツ → 三角錐 → 円柱の順に切り替えます。<br>
初回に生成したメッシュを GPU に保持します。

| Forward PBR | Deferred Toon ＋ SSAO・輪郭線・周辺減光 |
| --- | --- |
| ![PBR](shapes-pbr.png) | ![Toon](shapes-toon.png) |

- `X` で輪郭線、`Z` で周辺減光、`F` で SSAO を切り替えます。初期状態はすべてオフです。<br>
  輪郭線は Deferred で深度差と法線の角度、Forward で色差を使います。
- SSAO は Deferred 専用です。`F8` で経路を変更しても有効設定を保持します。<br>
  `P` の Post 欄は追加パス全体の GPU 時間です。
- `M` で PBR と Toon を切り替え、`O` でモデルを 22.5°回転します。<br>
  カメラは WASD、QE、右ドラッグ、ホイールで操作し、`R` で戻します。
- PBR では `U` で金属度を 0 / 1、`I` で粗さを 0.35 / 0.75 / 0.15 に変更します。<br>
  `Y` でカメラ基準の簡易環境光とソフトボックス反射を切り替えます。<br>
  強度は `Renderer3D::studioIntensity` で指定します。既定値は 0 です。
- `F8` は Forward / Deferred、`L` は点光源、`V` はデバッグ表示です。

~~~cpp
#include "Infrastructure/GL/Primitives.h"

const auto _data = MakeTorus(96, 40);
const auto _mesh = context.CreateMesh(_data.vertices, _data.indices);

// NOTE: Reuse the handle across frames.
draw.Mesh(_mesh, camera.Apply(model), Material{ .shading = ShadingModel::Toon });
~~~

`LoadObj` は座標とスケールを保持します。三角形と凸多角形、負のインデックス、UV、<br>
頂点法線に対応し、V 座標を反転します。法線がない頂点は位置インデックスごとに面積加重で補います。<br>
凹多角形は事前に三角形化してください。MTL とスムージンググループは読み込みません。<br>
手続き生成では `Vertex3D::normal` を省略すると従来どおり面法線を使います。
