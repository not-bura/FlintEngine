# FlintEngine
my universal engine

## Vulkan

Windows x64、Visual Studio (v145)、Vulkan SDK、Vulkan 1.3 の Dynamic Rendering 対応 GPU を使用します。
SDK は環境変数 `VULKAN_SDK`、未設定時は `..\vulkan-sdk` を参照します。
`FlintEngine.slnx` を x64 でビルドすると、glslc が shader/ の GLSL をコンパイルして実行ファイルに埋め込みます。

## 3D カメラと描画経路

**3** でキューブ、**4** で 2D との混合、**5** で地形を表示します。キューブと地形は別々の Camera3D を保持します。地形では移動または視点回転で自動移動を止め、同じビュー行列で可視判定と描画を行います。

| 操作 | 動作 |
| --- | --- |
| W / S、A / D、Q / E | 前後、左右、下降・上昇 |
| Shift | 移動速度を 4 倍にする |
| 右ドラッグ、矢印キー | 視点を回転 |
| ホイール | 垂直画角を変更 |
| R | カメラを初期化し、地形では自動移動に復帰 |

GraphicsSettings::m_path で RenderingPath::Forward または Deferred を選びます。どちらもカメラ空間の面法線を使い、環境光、平行光 1 灯、点光源最大 8 灯を計算します。Forward はメッシュ描画時に照明を計算します。Deferred は色と法線を RGBA8 の 2 枚に保存し、全画面パスで照明を計算してから 2D を重ねます。Deferred の 3D 描画は 1× 固定です。Forward に戻すと MSAA の指定が復帰します。

## 光源とシャドウマップ

**3** で立方体と床を表示し、**Space** を押したまま **L** で赤と青の点光源を切り替えます。**F9** で平行光の影、**F8** で描画経路を比較できます。点光源は地形デモでも切り替えられます。

Renderer3D::m_lighting は描画パスごとに保持されます。位置と方向はカメラ空間です。ワールドに固定する場合はビュー行列で位置と方向を変換してから渡してください。方向は面から光源へ向かうベクトルです。

~~~cpp
auto& _lights = draw.m_lighting;
_lights.m_sunDirection = { -0.4f, 0.7f, -0.6f };
_lights.m_sunColor = { 1.f, 0.95f, 0.9f };
_lights.m_sunIntensity = 1.f;
_lights.m_shadowExtent = 16.f;
_lights.m_points[0] = { { 2, 0, 3 }, 5.f, { 0.1f, 0.4f, 1.f }, 2.f };
_lights.m_count = 1;
~~~

点光源は位置、半径、RGB、強度の順に指定します。先頭から m_count 個を計算し、半径の外では寄与がゼロになります。上限は 8 灯です。Deferred は深度と投影係数からカメラ空間の位置を復元します。

GraphicsSettings::m_shadowResolution が 0 なら影パスを省きます。有効時はカメラを中心とする正射影で平行光の深度を記録し、3×3 PCF で影を判定します。m_shadowExtent は投影範囲の半幅です。影の対象は本描画に提出されたメッシュに限られます。地形の視錐台カリングで除外された区画は影を落としません。点光源の影とカスケードには未対応です。

## Render Graph

RenderGraph.h で各パスの入力画像と出力画像を宣言し、C++20 の定数評価で依存順に並べます。フレームごとに 3D 描画の有無、描画経路、MSAA の有無から実行計画を選びます。

- 2D / Forward は Scene → Composite → Present の順です。
- Deferred は Geometry → Lighting → Composite → Present の順です。
- シーン内 2D は Scene または Lighting の末尾、オーバーレイは Composite の末尾に描画します。Present は表示用のレイアウト遷移だけを記録します。

対象は単一グラフィックスキュー上のフレーム内画像です。各画像の書き込み元を 1 パスに限定し、最初の読み取り時に Vulkan のレイアウトを遷移させます。影が有効な 3D 描画では先頭に ShadowMap が加わります。MSAA 画像はアタッチメント専用です。リソースの確保、テクスチャ転送、キューへの送信は RenderContext が管理します。

## HDR とポストプロセス

シーンの照明結果とシーン内 2D は RGBA16F に描画します。ブレンドと線形フィルタリングが可能な RGBA16F が必要です。Deferred の G-Buffer は引き続き RGBA8 の 2 枚です。出力は SDR で、HDR10 のディスプレイ出力には対応していません。

**3** で立方体を表示し、**J** で平行光を 8 倍にするとハイライトを比較できます。**H** で Reinhard を選び、**B** で輪郭のにじみを確認できます。**Page Up / Page Down** は 0.5 EV 刻みです。F5 はグラフィック設定を初期化します。J で切り替えたデモ光源はそのままです。

| GraphicsSettings | 有効範囲 | 既定値 |
| --- | --- | --- |
| m_toneMapping | None / Reinhard / ACESFit（近似曲線） | None |
| m_exposureEV | −10 ～ +10、1 EV ごとに光量が 2 倍 | 0 |
| m_bloomStrength | 0 ～ 4、0 で無効 | 0 |
| m_bloomThreshold | 0 ～ 64、露出補正前の RGB 最大成分に適用 | 1 |

Bloom は半解像度で高輝度成分を抽出して横・縦にぼかし、シーンへ加算します。無効時は両パスを省き、中間画像を解放します。合成では手動露出、トーンマッピング、彩度、コントラスト、明るさの順に適用します。オーバーレイは合成後に描画します。

## パイプラインのウォームアップ

起動時に GPU が対応する MSAA 倍率ごとの描画パイプラインを生成し、出力形式が決まった時点で合成とオーバーレイも生成します。Vulkan のキャッシュを %LOCALAPPDATA%\FlintEngine に GPU、ドライバー、キャッシュ UUID 別に保存し、次回はヘッダーとチェックサムを検査して読み込みます。タイトルの PSOs は生成数、cache は起動時に読み込んだバイト数です。キャッシュのヒット数や短縮時間は計測していません。

## グラフィック設定

ウィンドウごとに RenderContext で設定します。タイトルバーに内部解像度、出力解像度、適用中の MSAA 倍率、フィルター、実際の表示モード、明るさを表示します。

| キー | デモでの操作 | 初期値 |
| --- | --- | --- |
| F1 | 内部解像度を 100% → 50% → 150% → 200% の順で変更 | 100% |
| F2 | Linear と Nearest を切り替え | Linear |
| F3 | FIFO → Mailbox → Immediate の順で変更 | FIFO |
| F4 | 明るさを 100% と 75% で切り替え | 100% |
| F5 | グラフィック設定をリセット | |
| F6 | シーンの MSAA を 1× → 2× → 4× → 8× の順で切り替え | 1×（無効） |
| F7 | 地形ストリーミングの予算を切り替え | 64 MiB |
| F8 | Forward と Deferred を切り替え | Forward |
| F9 | 影の解像度を無効 → 512 → 1024 → 2048 の順で切り替え | 無効 |
| H | トーンマッピングを None → Reinhard → ACESFit の順で切り替え | None |
| B | Bloom 強度を 0 と 0.6 で切り替え | 0 |
| Page Up / Page Down | 手動露出を調整 | 0 EV |

```cpp
auto _settings = _context.GetSettings();
_settings.m_renderScale = 0.75f;
_settings.m_samples = 4;
_settings.m_filter = ScaleFilter::Linear;
_settings.m_presentMode = PresentMode::Mailbox;
_settings.m_brightness = 1.f;
_settings.m_contrast = 1.1f;
_settings.m_saturation = 0.9f;
const bool _accepted = _context.SetSettings(_settings);
```

- SetSettings は範囲外の値を拒否し、false を返して前の設定を維持します。変更は次の描画時に反映します。
- GetSettings は指定値、GetDisplayInfo は描画時の実際の表示モード、解像度、スワップチェーン画像数を返します。
- FIFO は垂直同期、Mailbox は最新のフレームを優先、Immediate はティアリングが起こり得ます。非対応のモードは FIFO に戻ります。
- 内部解像度の倍率は 0.5～2.0 です。幅と高さに適用し、デバイスの上限に合わせます。2 倍では画素数が約 4 倍になります。
- MSAA の指定値は 1、2、4、8 です。カラーと深度の両方で使える倍率から、指定値以下の最大値を選びます。実際の倍率は `GetDisplayInfo().m_samples`、対応倍率のビットマスクは `GetDisplayInfo().m_supportedSampleMask` で取得できます。
- Forward では不透明 3D とシーン内 2D を同じ描画先に描き、ポストプロセスの前に 1 回だけサンプルを平均します。オーバーレイには MSAA を適用しません。高い内部解像度と高倍率の MSAA を併用すると GPU メモリの使用量が増えます。
- 彩度、コントラスト、明るさは各 0～2、初期値は 1 です。合成時にこの順で適用し、Grayscale は彩度を一時的に 0 にします。
- オーバーレイは出力解像度で描画し、色調整の対象外です。グラフィック設定は実行中のみ保持します。

## クラスタ単位のストリーミング

**5** で地形デモ、**Space 長押し** で自動移動停止、**F7** で予算を切り替えます。**F5** は全設定を初期化します。
地形は 32 × 32 区画で、各区画に 5 段階の形状（8～128 分割）と 5 段階のテクスチャ（32～512 ピクセル四方）を用意しています。
最高精度換算では 33,554,432 三角形です。デモでは要求された区画と精度のデータだけをワーカースレッドで生成します。

| F7 の順序 | 常駐データ上限 | 1 フレームの転送予約上限 | 同時ジョブ | 形状の許容誤差 | テクセル / ピクセル |
| --- | ---: | ---: | ---: | ---: | ---: |
| 初期値 | 64 MiB | 2 MiB | 6 | 2 px | 1 |
| 軽量 | 8 MiB | 512 KiB | 4 | 4 px | 0.5 |
| 標準 | 32 MiB | 1 MiB | 6 | 2 px | 0.75 |

```cpp
auto _settings = _context.GetSettings();
_settings.m_streaming.m_residentBytes = 32ull << 20;
_settings.m_streaming.m_uploadBytes = 1ull << 20;
_settings.m_streaming.m_errorPixels = 2.f;
_settings.m_streaming.m_texelsPerPixel = 0.75f;
_context.SetSettings(_settings);
```

### 処理の流れ

1. 構築時にクラスタの境界球から空間階層を作ります。毎フレーム CPU で視錐台外の枝を除外します。Debug では全件判定の可視数とも比較します。
2. 前回の描画解像度とカメラに基づき、投影誤差で形状 LOD、投影サイズでテクスチャの解像度を選びます。粗い段階を優先し、同一段階では画面上の大きい区画から配分します。
3. 必要なデータを非同期で読み込み、不要になった結果は破棄します。未到着時は常駐済みデータか簡易メッシュを使います。テクスチャがない区画は頂点カラーで描画します。
4. 予算が不足すると、目標の詳細度と一致しないページを最終使用の古い順に解放します。Vulkan リソースは GPU の完了を待ってから破棄します。

### 計測と制約

- タイトルの tested は個別判定した区画数、visible と culled は全区画に対する可視数と除外数です。tris は簡易メッシュを除く送信三角形数、tex と proxy はテクスチャ使用区画数と簡易メッシュ使用区画数です。
- MiB は常駐中の頂点・インデックス・RGBA8 の合計と予算、KiB は当該フレームで新規登録したデータ量です。総 VRAM 使用量ではありません。簡易メッシュ、転送用領域、解放待ちの資源、アライメント、その他の Vulkan 資源は別途必要です。
- pending は読み込み中と待機中の要求数です。evicted は予算による解放数、failed は読み込みエラー数で、ともに累積です。タイトルは約 300 ms ごとに更新します。
- StreamSource はクラスタごとに粗い順のメタデータを持ち、ロード関数にクラスタ ID と段階番号を渡します。コールバックは並行実行されるため、必要な入力を保持し Vulkan を操作しないでください。デモの入力は手続き生成です。ファイル形式やディスクキャッシュは未実装です。
- 各段階は一括で転送できるサイズに分割してください。転送予約上限を超える段階は選択されません。形状はクラスタ中心からの相対座標で、ビュー行列は回転・平行移動のみを想定しています。
- 予算は StreamingScene ごとに適用します。不透明パスでフレームごとに 1 回 Draw を呼び、RenderContext と簡易メッシュをシーンより長く保持してください。描画を中断した場合もキャッシュはシーンの破棄まで残ります。
- 現状はクラスタごとに独立したメッシュと画像を保持し、各可視区画に 1 回の描画命令を発行します。GPU 駆動の可視判定、遮蔽判定、単一画像内の疎なページ割り当ては未実装です。

## 3D 描画

デモは **3** で回転する立方体、**2** で 2D、**4** で立方体と 2D 図形の重ね描きに切り替わります。3D で **Space** を押している間は正面に固定します。**G** の白黒合成は両方で使えます。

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
    draw.Mesh(_mesh, ModelView{});
});
```

静的メッシュは `CreateMesh` が入力をコピーし、初回描画時にデバイスローカルメモリへ転送します。
同じコンテキスト内でハンドルを使い回せます。不要になったら `_context.DestroyMesh(_mesh)` で登録を解除します。
ハンドルは即座に無効になり、GPU リソースはフレーム完了を確認した後かコンテキスト破棄時に解放されます。

動的な頂点には `draw.Mesh(_vertices, _indices, ModelView{})` を使います。この場合は Render が戻るまで入力を保持してください。

描画順は不透明 3D → シーン内 2D → 合成 → オーバーレイです。3D は頂点カラーと深度テストを使用し、メッシュごとに本描画で 1 回、影が有効なら影パスでも 1 回描画します。
三角形ごとに範囲内のインデックスを 3 個指定します。

ModelView は列優先の 4×4 行列で、モデル座標をカメラ座標に変換します。+Y が上、+Z が前です。
draw.m_camera の垂直視野角はラジアンで、既定値は約 60 度、近面は 0.1、遠面は 1000 です。

## 3D マテリアルとテクスチャ

**M** で立方体の材質を Lit → Unlit → PBR の順に切り替えます。**F8** で同じ材質を Forward と Deferred で比較できます。

| ShadingModel | 計算 |
| --- | --- |
| Lit（既定） | 環境光と平行光・点光源の拡散反射 |
| Unlit | 照明を適用せずベースカラーを出力 |
| PBR | 平行光・点光源の GGX 鏡面反射と拡散反射、簡易環境光 |

m_metallic と m_roughness は 0～1 の値を指定します。PBR では数値の発散を防ぐため計算時の粗さの下限を 0.05 にしています。トーンマッピングが None のときは露出補正後に 1 を超えた成分が飽和します。

メッシュ用シェーダーは描画経路とテクスチャの有無で選択します。材質と数値は描画ごとのプッシュ定数で渡すため、切り替え時のパイプライン生成は不要です。Deferred は 2 枚目の RG に八面体符号化した法線、B に粗さ、A に材質と金属度を格納します。8 ビット量子化により Forward と画素値が異なる場合があります。

デモは **3** または **4** で立方体を表示し、**T** で頂点カラーのみ → 市松模様（Nearest）→ 市松模様（Linear）→ 頂点カラーの順に切り替えます。**Space** を押している間は正面から比較できます。F2 はシーン全体の拡大縮小用で、マテリアルのフィルターとは独立しています。

```cpp
constexpr Color32 _pixels[] = {
    { 255, 255, 255, 255 }, { 64, 64, 64, 255 },
    { 64, 64, 64, 255 }, { 255, 255, 255, 255 }
};
const auto _texture = _context.CreateTexture(2, 2, _pixels);
const Material _material{
    .m_texture = _texture,
    .m_filter = TextureFilter::Nearest,
    .m_tint = { 1.f, 0.8f, 0.6f, 1.f },
    .m_shading = ShadingModel::PBR,
    .m_metallic = 0.8f,
    .m_roughness = 0.35f
};

_pipeline.SetOpaquePass([_mesh, _material](Renderer3D& draw)
{
    draw.Mesh(_mesh, ModelView{}, _material);
});
```

- 上の例では UV を設定済みのメッシュを使います。各頂点は `Vertex3D{ position, color, u, v }` で作成し、左上を (0, 0)、右下を (1, 1) とします。省略した UV は (0, 0) です。
- CreateTexture は上から行順に詰めた RGBA8 の画素をコピーし、初回使用時に GPU へ転送します。入力配列は登録後に解放できます。幅と高さは正の値で、画素数は幅 × 高さに一致させます。
- ベースカラーは頂点カラー × マテリアルの色 × テクスチャ色です。範囲外の UV は端の画素に固定します。現在は UNORM、ミップマップなし、不透明描画のみです。
- TextureHandle は作成元の RenderContext で共有できます。利用する描画を停止してから `_context.DestroyTexture(_texture)` で登録を解除します。GPU リソースはフレーム完了後、またはコンテキスト破棄時に解放されます。

## 2D レンダリングパイプライン

デモでは **G キーを押している間**、シーンがグレースケールになります。キーを離すかフォーカスを外すとカラーに戻ります。
座標は左上原点、右が +X、下が +Y で単位はピクセルです。

```cpp
// Initialize once per window.
RenderContext _context(hwnd);
RenderPipeline _pipeline({ DrawScene }, { DrawOverlay });

// Render once per frame.
_pipeline.Render(_context, { 0.06f, 0.08f, 0.14f, 1 }, CompositeEffect::Grayscale);
```

DrawScene と DrawOverlay はいずれも `void(Renderer2D&)` の関数かラムダです。
コールバックが参照するデータは実行時に有効である必要があります。各リスト内では登録順に実行します。

1. 最初のリストを設定した内部解像度の RGBA16F テクスチャに描画します。
2. 全画面三角形でテクスチャを読み、スワップチェーンに描画します。色調整が初期値なら `CompositeEffect::Copy` は色を維持します。
3. 2 番目のリストを合成後に重ねます。Window.cpp ではカーソルと線がこの段階で描かれます。

空でない描画リストごとに drawIndexed を 1 回、合成に draw を 1 回、Bloom が有効なら追加で draw を 2 回発行し、最後に 1 回だけ表示します。
従来の単一リスト形式は全パスをシーンとして扱います。単一バッチ用の RenderContext::Render も使用できます。

## 色と座標

色型は `Domain/Color/Color.h` にあります。RGBA を直接構築するときと RGB から RGBA に変換するときは、アルファを指定します。RGBA 同士の変換では変換元のアルファを使います。

```cpp
constexpr Color24 rgb{ 32, 128, 255 };
constexpr Color32 rgba{ rgb, 255 };
constexpr Color01 translucent{ rgb, 0.5f };
constexpr ColorHDR emission{ 8.f, 4.f, 2.f, 1.f };
constexpr Color32 packed = emission.ToColor32();
```

- Color24 は RGB、Color32 は RGBA の各 8 ビットです。Color32 ではアルファも明示します。
- Color01 は RGBA 各 float を構築時に 0～1 に制限します。NaN は 0 になります。
  ToColor32() は最近接の整数に丸め、ToColor24() は RGB だけを変換します。
- ColorHDR は 1 を超える値や負の値を保持します。Saturated() で明示的に Color01 に変換できます。
  これらの変換はガンマ変換やトーンマッピングを行いません。現在の 2D 出力は SDR です。
- Point2D は独立した座標型です。変換が必要な箇所で Domain/Math/Point2DConversions.h を読み込み、
  XYCast<Point2D>(vector) または XYCast<Vector2>(point) を使います。
  FloatXY は XYTraits に登録された型のメンバー型、配置、サイズ、コピー特性を検査します。
  std::bit_cast は同じビット表現の値を返します。元のオブジェクトへの参照は共有しません。

tests/RenderingTypes.cpp の static_assert はプロジェクトのビルド時に実行されます。
