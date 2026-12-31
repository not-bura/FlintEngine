# モデルとテクスチャ

[← FlintEngine](../README.md)

## 3D 描画

デモは **3** で回転する立方体、**2** で 2D、**4** で立方体と 2D 図形の重ね描きに切り替わります。<br>
3D で **Space** を押している間は正面に固定します。**G** の白黒合成は両方で使えます。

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

静的メッシュは `CreateMesh` が入力をコピーし、初回描画時にデバイスローカルメモリへ転送します。<br>
同じコンテキスト内でハンドルを使い回せます。<br>
不要になったら `_context.DestroyMesh(_mesh)` で登録を解除します。<br>
ハンドルは即座に無効になり、GPU リソースはフレーム完了を確認した後かコンテキスト破棄時に解放されます。

動的な頂点には `draw.Mesh(_vertices, _indices, Matrix4x4{})` を使います。<br>
この場合は Render が戻るまで入力を保持してください。

描画順は不透明 3D → 半透明 3D → シーン内 2D →合成 → オーバーレイです。<br>
3D は頂点カラーと深度テストを使用し、メッシュごとに本描画で 1 回、<br>
影が有効なら不透明メッシュを影パスでも 1 回描画します。三角形ごとに範囲内のインデックスを 3 個指定します。

Matrix4x4 は列優先の 4×4 行列で、モデル座標をカメラ座標に変換します。+Y が上、+Z が前です。<br>
draw.camera の垂直視野角はラジアンで、既定値は約 60 度、近面は 0.1、遠面は 1000 です。

## FTexture への変換

8 ビットの RGB・RGBA PNG を、画素値を保ったまま `.ftexture` に変換できます。<br>
リポジトリ直下で次のコマンドを実行すると、入力と同じ場所に `input.ftexture` を作成します。

```powershell
python -m pip install numpy imagecodecs
python tools/ftexture.py input.png
```

単色や繰り返し模様に向いています。写真などは非圧縮で格納され、元の PNG より大きくなる場合があります。<br>
現在は FlintCore での CPU 復号まで対応しています。<br>
[タイル分割・ミップ指定と C++ の読み込み手順](FTexture.md)も参照してください。

## 3D マテリアルとテクスチャ

**M** で立方体の材質を Lit → Unlit → PBR の順に切り替えます。<br>
**F8** で同じ材質を Forward と Deferred で比較できます。

| ShadingModel | 計算 |
| --- | --- |
| Lit（既定） | 環境光と平行光・点光源の拡散反射 |
| Unlit | 照明を適用せずベースカラーを出力 |
| Toon | 段階的な陰影、ハイライト、リムライト |
| PBR | 平行光・点光源の GGX 鏡面反射と拡散反射、簡易環境光 |

metallic と roughness は 0～1 の値を指定します。<br>
PBR では数値の発散を防ぐため計算時の粗さの下限を 0.05 にしています。<br>
トーンマッピングが None のときは露出補正後に 1 を超えた成分が飽和します。

メッシュ用シェーダーは描画経路とテクスチャの有無で選択します。<br>
材質と数値は描画ごとのプッシュ定数で渡すため、切り替え時のパイプライン生成は不要です。<br>
Deferred は 2 枚目の RG に八面体符号化した法線、B に粗さ、A に材質と金属度を格納します。<br>
8 ビット量子化により Forward と画素値が異なる場合があります。

デモは **3** または **4** で立方体を表示し、<br>
**T** で頂点カラーのみ → 市松模様（Nearest）→市松模様（Linear）→ 頂点カラーの順に切り替えます。<br>
**Space** を押している間は正面から比較できます。<br>
F2 はシーン全体の拡大縮小用で、マテリアルのフィルターとは独立しています。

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

- 上の例では UV を設定済みのメッシュを使います。各頂点は `Vertex3D{ position, color, u, v }` で作成し、<br>
  左上を (0, 0)、右下を (1, 1) とします。省略した UV は (0, 0) です。
- CreateTexture は上から行順に詰めた RGBA8 の画素をコピーし、初回使用時に GPU へ転送します。<br>
  入力配列は登録後に解放できます。幅と高さは正の値で、画素数は幅 × 高さに一致させます。
- ベースカラーは頂点カラー × マテリアルの色 ×テクスチャ色です。<br>
  範囲外の UV は端の画素に固定します。画像形式は RGBA8 UNORM です。<br>
  線形ブリット対応時は初回転送時に GPU で 1×1 までのミップマップを生成します。<br>
  非対応時は先頭レベルのみを使います。<br>
  Linear はミップ間も補間し、N で最大 8× の異方性フィルタリングを切り替えます。<br>
  非対応時は通常の Linear に戻ります。Nearest は最も近いミップを選びます。
- TextureHandle は作成元の RenderContext で共有できます。<br>
  利用する描画を停止してから `_context.DestroyTexture(_texture)` で登録を解除します。<br>
  GPU リソースはフレーム完了後、またはコンテキスト破棄時に解放されます。

### 半透明描画

**3** または **4** で **K** を押すと、キューブの前後に半透明の板が現れます。

~~~cpp
Material _glass;
_glass.blend = BlendMode::Alpha;
_glass.tint = { 0.1f, 0.8f, 1.f, 0.45f };
draw.Mesh(_mesh, _modelView, _glass);
~~~

BlendMode::Opaque が既定です。Alpha はストレートアルファを使います。<br>
SetOpaquePass で登録した描画から半透明を分け、カメラ空間でのメッシュ原点の Z が大きい順に描画します。<br>
同じ Z では登録順を維持します。Deferred では照明後に Forward で合成します。<br>
不透明物の深度をテストし、深度とシャドウマップには書き込みません。<br>
交差する面やメッシュ内部の三角形の順序は解決しません。Instances は半透明に未対応です。

## 色と座標

色型は `Domain/Color/Color.h` にあります。RGBA を直接構築するときと RGB から RGBA に変換するときは、<br>
アルファを指定します。RGBA 同士の変換では変換元のアルファを使います。

```cpp
constexpr Color24 rgb{ 32, 128, 255 };
constexpr Color32 rgba{ rgb, 255 };
constexpr Color01 translucent{ rgb, 0.5f };
constexpr ColorHDR emission{ 8.f, 4.f, 2.f, 1.f };
constexpr Color32 packed = emission.ToColor32();
```

- Color24 は RGB、Color32 は RGBA の各 8 ビットです。Color32 ではアルファも明示します。
- Color01 は RGBA 各 float を構築時に 0～1 に制限します。NaN は 0 になります。<br>
  ToColor32() は最近接の整数に丸め、ToColor24() は RGB だけを変換します。
- ColorHDR は 1 を超える値や負の値を保持します。Saturated() で明示的に Color01 に変換できます。<br>
  これらの変換はガンマ変換やトーンマッピングを行いません。現在の 2D 出力は SDR です。
- Point2D は独立した座標型です。変換が必要な箇所で Domain/Math/Point2DConversions.h を読み込み、<br>
  XYCast<Point2D>(vector) または XYCast<Vector2>(point) を使います。<br>
  FloatXY は XYTraits に登録された型のメンバー型、配置、サイズ、コピー特性を検査します。<br>
  std::bit_cast は同じビット表現の値を返します。元のオブジェクトへの参照は共有しません。

tests/RenderingTypes.cpp の static_assert はプロジェクトのビルド時に実行されます。
