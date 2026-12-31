# レンダリングパイプライン

[← FlintEngine](../README.md)

## 動的 RenderGraph と RenderTarget

`8` または `9` の図形デモで `1` を押すと周辺ぼかしを切り替えます。中央を鮮明に保つ画面座標ベースの効果です。<br>
`.` キーで最終合成を Fragment / Compute に切り替えます。横・縦ぼかしはどちらも Compute です。

![動的グラフでマスクと半解像度ぼかしを合成](dynamic-focus.png)

`RenderPipeline::Graph()` はパイプラインごとに保持する動的グラフです。シーン内 2D の描画後、<br>
既存の AddPostPass チェーンに入る前に実行します。グラフと通常の追加パスは GPU 計測の Post に含めます。

### パスとリソースの宣言

`Record` で処理をまとめて登録します。セットアップ用のラムダは登録時に実行され、<br>
毎フレームの実行にはコンパイル済みの計画を使います。以下はデモのぼかしを 2 段に簡略化した例です。

~~~cpp
using RenderGraph::Target;
const auto _blur = context.CreatePostShader(blurCode, TargetFormat::RGBA16Float, PostStage::Compute);
const auto _maskShader = context.CreatePostShader(maskCode, TargetFormat::R8Unorm);
const auto _focus = context.CreatePostShader(focusCode);

pipeline.Graph().Record([&](RenderGraph::DynamicGraph& graph)
{
    const auto _x = graph.CreateTexture({ { .divisor = 2 } });
    const auto _y = graph.CreateTexture({ { .divisor = 2 } });
    const auto _mask = graph.CreateTexture({ { 256, 256 }, TargetFormat::R8Unorm });

    graph.AddRasterPass("Focus composite", _focus, [&](auto& pass)
    {
        pass.UseTexture(Target::Scene);
        pass.UseTexture(_y, 1);
        pass.UseTexture(_mask, 2);
        pass.SetRenderAttachment(Target::Result);
        pass.SetParameters(1.f);
    });
    graph.AddComputePass("Blur X", _blur, [&](auto& pass)
    {
        pass.UseTexture(Target::Scene);
        pass.WriteTexture(_x);
        pass.SetParameters(4.f, 0.f);
    });
    graph.AddComputePass("Blur Y", _blur, [&](auto& pass)
    {
        pass.UseTexture(_x);
        pass.WriteTexture(_y);
        pass.SetParameters(0.f, 2.f);
    });
    graph.AddRasterPass("Focus mask", _maskShader, [&](auto& pass)
    {
        pass.SetRenderAttachment(_mask);
        pass.SetParameters(0.2f, 0.43f);
    });
});
~~~

- `UseTexture` は入力とバインディング番号、 `SetRenderAttachment` と `WriteTexture` は出力を指定します。<br>
  Raster の `UseGBuffer()` は Deferred 入力を要求します。
- `Record` の構造検証に失敗すると変更前のグラフを維持します。<br>
  成功後は以前の一時テクスチャハンドルを再利用しないでください。<br>
  シェーダーと出力形式の互換性は描画時に検証します。
- 最終出力から依存関係をたどり、各一時画像を最後に読むパスを計算します。<br>
  最後の読み取りが終了し、サイズ指定・フォーマット・パス種別が一致する画像を再利用します。<br>
  従来の `AddPass` も利用できますが、グラフ内の画像共有は明示的な Raster / Compute 宣言が対象です。
- デモの 4 段のぼかしは半解像度 HDR 画像 2 枚を交互に使用します。<br>
  マスクを含めると中間テクスチャ 5 個に対して Vulkan 画像は 3 枚です。シーンと最終出力は別です。
- Debug で `8` → `1` → `F11` を押すと、<br>
  動的グラフのパス名・実行順・解像度・入力元・共有画像・最終読み取り位置を表示します。<br>
  ダイアログを閉じると描画が再開します。
- シェーダー例は `shader/soften.comp`、 `shader/mask.frag`、`shader/focus.frag` です。<br>
  入力配列の順に set 0 binding 0〜2 を使います。省略した入力は元の HDR シーンを参照します。<br>
  Fragment の set 1 は通常の追加パスと同じ G-Buffer です。
- 各パスは全画面フラグメント描画または Compute で 1 枚のカラー画像を出力します。<br>
  最終出力の Target::Result はシーンと同じ解像度の RGBA16Float です。<br>
  途中の画像は RGBA16Float、RGBA8Unorm、R8Unorm、 R16Float、RG16Float を指定できます。<br>
  出力先とシェーダー作成時に同じ形式を指定してください。非対応形式は作成時に拒否します。
- CreateTarget() はシーン等倍、幅・高さの指定は固定、 divisor は幅と高さを個別に切り上げ除算します。<br>
  GPU 画像は有効なフレームで確保し、サイズと形式が一致するスロットを再利用します。<br>
  画像内容はフレームをまたいで保持しません。
- Result から到達するパスだけを依存順に並べ、共通の入力を生成するパスは 1 回だけ実行します。<br>
  多重書き込み、自己参照、循環、必要な入力の書き手不足は例外になります。<br>
  構造に変更がなければ実行順を再利用します。
- フレーム間に SetEnabled(false) でグラフ全体を停止、<br>
  RemovePass(出力先) で書き手を解除、Clear() で全ターゲットと登録を破棄できます。<br>
  Result の登録がない場合、デバッグ表示中、または必要な G-Buffer がない場合はグラフをスキップします。

### Compute パス

`PostStage::Compute` は動的グラフの中間ターゲットと Result に使用できます。<br>
通常の AddPostPass は Fragment 専用です。<br>
Compute は同一キューで実行し、画像の読み書きに応じたバリアとレイアウト遷移をバックエンドが記録します。

- set 0 binding 0〜2 は sampler2D、binding 3 は rgba16f の writeonly image2D です。<br>
  GPU に RGBA16Float ストレージ画像のサポートが必要です。G-Buffer の直接参照には未対応です。
- プッシュ定数は vec4 ひとつです。ローカルサイズを 8×8×1 にし、<br>
  出力範囲外のスレッドは imageSize で判定して終了してください。出力先は毎回全画素を書き込みます。
- 実装例は `shader/soften.comp` と `shader/focus.comp` です。<br>
  後者は同じグラフの `shader/focus.frag` と切り替えできます。

## パイプラインの追加パス

`BeforeScene` → `SetOpaquePass` のコールバック → `AfterScene` で同一の Renderer3D に描画を登録します。<br>
これは CPU 上の登録順で、GPU 上の不透明・透明描画の分類とソートは従来どおりです。<br>
カメラと照明はフレーム開始時に初期化され、全メッシュで共有されます。

`AddPostPass` は透明描画とシーン内 2D を含む HDR カラーに対し、Bloom と合成の前に全画面描画を実行します。<br>
オーバーレイは合成後に重ねます。Bloom 無効時も実行し、デバッグ表示ではスキップします。<br>
通常の AddPostPass チェーンではシーン画像と追加画像 1 枚を交互に使います。

~~~cpp
RenderPipeline _pipeline({});
const auto _light = _pipeline.AddPass(RenderPipeline::Event::BeforeScene, [](Renderer3D& draw)
{
    draw.studioIntensity = 0.85f;
}, 10);

const auto _shader = context.CreatePostShader(spirv);
const auto _pass = _pipeline.AddPostPass({ _shader, { 0.8f } }, 20);
_pipeline.SetPostParameters(_pass, 0.65f);
_pipeline.SetEnabled(_pass, true);
~~~

同じ挿入位置では優先度の数値が小さい順、同値なら登録順です。<br>
追加と `RemovePass(id)` はフレームの間に行います。<br>
ID は登録先パイプライン内で使用します。シェーダーはコンテキスト所有で、<br>
共有先すべての登録を解除した後に `context.DestroyPostShader(shader)` で早期解放できます。

`spirv` は信頼できるフラグメントシェーダーの SPIR-V（ui4 配列）です。<br>
`shader/post.glsl` に共通の入力と復元関数があります。<br>
location 0 に vec2 UV を受け取り、 location 0 に vec4 を出力します。

| set | binding | sampler2D |
| --- | --- | --- |
| 0 | 0 | 直前の HDR カラー |
| 1 | 0 | 不透明面のアルベド |
| 1 | 1 | RG に八面体符号化したカメラ空間法線、B に粗さ、A に材質コード |
| 1 | 2 | 非線形深度。背景は 1 |

プッシュ定数は offset 0 にユーザー指定の vec4、16 に投影係数 vec4、32 に G-Buffer の有無を表す uint です。<br>
set 1 は `settings.deferred != 0u` の場合のみ参照できます。<br>
既存のカラー専用シェーダーは先頭の vec4 だけで動作します。

~~~cpp
const auto _ao = _pipeline.AddPostPass({ _shader, { 1.2f, 4.f }, PostInput::RequireGBuffer }, 0);
~~~

`RequireGBuffer` は G-Buffer のないフレームでパスを省略します。<br>
`shader/ssao.frag` は半径と強度を受け取り、各画素の周囲を 48 点サンプリングして遮蔽を推定します。<br>
合成済みの色に掛けるため、透明物やシーン内 2D も背後の形状の影響を受けます。オーバーレイは対象外です。

CPU テストは x64 Native Tools Command Prompt で次のように実行できます。

~~~bat
cl /EHsc /std:c++20 /Isrc /Fox64\ /Fex64\PipelineChecks.exe tests\PipelineChecks.cpp ^
    src\Infrastructure\GL\Primitives.cpp src\Infrastructure\GL\Renderer2D.cpp ^
    src\Domain\Math\Vector3.cpp src\Domain\Math\Matrix4x4.cpp && x64\PipelineChecks.exe
~~~

## コーネルボックスのパストレーシング

起動後に **7** で切り替えます。視点を止めると 1 フレームごとに 1 画素あたり 1 サンプルを追加します。<br>
タイトルの spp で蓄積の進み具合を確認できます。**R** で初期視点、**2** で通常の 2D 描画に戻ります。

![コーネルボックスの実機描画、600×600、2048 spp](cornell.png)

| 操作 | デモでの効果 |
| --- | --- |
| WASD / Q / E、右ドラッグ、ホイール | 平行移動、視点回転、画角変更 |
| M | ガラス → 鏡面 → 拡散反射 |
| U | 球の屈折率を 1.5 → 1.33 → 2.4 に変更 |
| O | 被写界深度の切り替え。焦点距離はカメラ前方 3.53 単位 |
| I | 拡散反射の上限を 8 → 1 → 4 に変更 |
| J / L | 天井の発光強度 / 面光源の大きさを切り替え |
| Y | 蓄積上限を 2048 → 1 → 64 spp に変更 |
| Page Up / Down、H、B | 露出、トーンマッピング、Bloom |
| P | 追跡と HDR 画像への出力を合わせた GPU 時間 |

Vulkan の Compute Shader で壁、回転した箱、球と光線の交差を計算します。<br>
面光源の直接サンプリング、拡散反射による色移り、ガラスのフレネル反射、屈折、全反射、内部吸収を扱います。<br>
鏡面と透過を含む経路は拡散反射上限に加えて最大 6 ステップ追跡します。<br>
画素ごとの平均を RGBA32F に保持し、上限到達後は追跡を止めて蓄積結果を再利用します。

カメラ、内部解像度、光源、材質の変更で蓄積を初期化します。露出など合成時の設定変更は蓄積を維持します。<br>
上限を蓄積数より低く設定すると再計算します。部屋を離れると履歴画像を解放します。

[Cornell の Game.fscript](../projects/Cornell/Game.fscript) の TraceInit と TraceParameters が描画パラメーターを決めます。<br>
定数配置は [シーン実行 API](ScenePrograms.md) を参照してください。

この経路は専用のレイトレーシング拡張を必要としません。部屋と箱は projects/Cornell/Trace.comp で定義し、<br>
カメラと対象物の配置は .flint、光源や材質は Game.fscript で調整できます。<br>
任意の三角形メッシュや BVH は対象外です。通常の 3D メッシュとは同一フレームで混在できません。<br>
2D とオーバーレイ、 HDR 合成は既存の経路を共有します。<br>
MSAA は 1× 固定で、画素内のサンプル位置を変えてアンチエイリアシングします。

## RendererList と Forward 専用の深度プリパス

`Renderer3D::Mesh` と `Instances` の最後の引数でレイヤーのビットマスクと影の投影可否を指定します。<br>
既定はビット 0、投影ありです。描画側のフィルターは各フレームの BeforeScene で指定できます。

~~~cpp
pipeline.AddPass(RenderPipeline::Event::BeforeScene, [](Renderer3D& draw)
{
    draw.filter.opaque = 0b001;
    draw.filter.transparent = 0b010;
    draw.filter.shadow = 0b101;
});

pipeline.SetOpaquePass([&](Renderer3D& draw)
{
    draw.Mesh(mesh, view, material, { 0b001, false });
    draw.Mesh(caster, casterView, material, { 0b100 });
});
~~~

- 不透明・透明・影の各リストはビットが 1 つでも重なる描画を選択します。<br>
  上の例では不透明マテリアルを想定し、mesh は本描画のみ、caster は影のみです。<br>
  影を無効化した場合、影専用の描画は送信しません。
- カメラと影で頂点データやインスタンスバッチを共有します。透明描画はカメラ空間の奥から手前に並べ、<br>
  同じ深度では登録順を保ちます。透明物は影と深度プリパスから除外します。
- 図形デモの `0` はレイヤーで表示対象と影の対象を一緒に切り替えます。
- `,` キーで `GraphicsSettings::forward.depthPrepass` を切り替えます。既定はオフです。<br>
  Forward の Scene 内で不透明リストの深度だけを先に描き、同じ深度のサンプルだけに色を付けます。<br>
  Deferred では Geometry が深度を出力するため、この設定を使用しません。
- 同一深度の不透明面は後から描いたものが優先されます。プリパスは頂点処理と描画回数を増やすため、<br>
  手前の物体に隠れる画素が多いシーンで Debug の `P` を使い、 Scene 時間を比較してください。

## 3D カメラと描画経路

**3** でキューブ、**4** で 2D との混合、**5** で地形、**6** でインスタンシングデモを表示します。<br>
キューブと地形は別々の Camera3D を保持します。<br>
地形では移動または視点回転で自動移動を止め、同じビュー行列で可視判定と描画を行います。

| 操作 | 動作 |
| --- | --- |
| W / S、A / D、Q / E | 前後、左右、下降・上昇 |
| Shift | 移動速度を 4 倍にする |
| 右ドラッグ、矢印キー | 視点を回転 |
| ホイール | 垂直画角を変更 |
| R | カメラを初期化し、地形では自動移動に復帰 |

GraphicsSettings::path で RenderingPath::Forward または Deferred を選びます。<br>
どちらもカメラ空間の頂点法線または面法線を使い、環境光、平行光 1 灯、点光源最大 8 灯を計算します。<br>
Forward はメッシュ描画時に照明を計算します。<br>
Deferred は色と法線を RGBA8 の 2 枚に保存し、全画面パスで照明を計算してから 2D を重ねます。<br>
Deferred の 3D 描画は 1× 固定です。Forward に戻すと MSAA の指定が復帰します。

## 光源とシャドウマップ

**3** で立方体と床を表示し、**Space** を押したまま **L** で赤と青の点光源を切り替えます。<br>
**F9** で平行光の影、**F8** で描画経路を比較できます。点光源は地形デモでも切り替えられます。

Renderer3D::lighting は描画パスごとに保持されます。位置と方向はカメラ空間です。<br>
ワールドに固定する場合はビュー行列で位置と方向を変換してから渡してください。<br>
方向は面から光源へ向かうベクトルです。

~~~cpp
auto& _lights = draw.lighting;
_lights.sunDirection = { -0.4f, 0.7f, -0.6f };
_lights.sunColor = { 1.f, 0.95f, 0.9f };
_lights.sunIntensity = 1.f;
_lights.shadowExtent = 16.f;
_lights.points[0] = { { 2, 0, 3 }, 5.f, { 0.1f, 0.4f, 1.f }, 2.f };
_lights.count = 1;
~~~

点光源は位置、半径、RGB、強度の順に指定します。<br>
先頭から count 個を計算し、半径の外では寄与がゼロになります。<br>
上限は 8 灯です。Deferred は深度と投影係数からカメラ空間の位置を復元します。

GraphicsSettings::shadowResolution が 0 なら影パスを省きます。<br>
有効時はカメラを中心とする正射影で平行光の深度を記録し、3×3 PCF で影を判定します。<br>
shadowExtent は投影範囲の半幅です。影の対象は本描画に提出されたメッシュに限られます。<br>
地形の視錐台カリングで除外された区画は影を落としません。点光源の影とカスケードには未対応です。

## Render Graph

RenderGraph.h で各パスの入力画像と出力画像を宣言し、 C++20 の定数評価で依存順に並べます。<br>
フレームごとに 3D 描画の有無、描画経路、MSAA の有無から実行計画を選びます。

- 2D / Forward は Scene → Composite → Present の順です。
- Deferred は Geometry → Lighting → Composite → Present の順です。
- 実行可能な追加パスがあれば、最初のシーンカラー読み取りの直前に PostProcess が入ります。<br>
  Bloom が有効ならその前です。
- 7 のデモは PathTrace → Composite → Present の順です。<br>
  Bloom が有効な場合、Composite の前に 2 パスを追加します。
- シーン内 2D は Scene または Lighting の末尾、オーバーレイは Composite の末尾に描画します。<br>
  Present は表示用のレイアウト遷移だけを記録します。

対象は単一グラフィックスキュー上のフレーム内画像です。<br>
各画像の書き込み元を 1 パスに限定し、最初の読み取り時に Vulkan のレイアウトを遷移させます。<br>
影が有効な 3D 描画では先頭に ShadowMap が加わります。MSAA 画像はアタッチメント専用です。<br>
リソースの確保、テクスチャ転送、キューへの送信は RenderContext が管理します。

## HDR とポストプロセス

シーンの照明結果とシーン内 2D は RGBA16F に描画します。<br>
ブレンドと線形フィルタリングが可能な RGBA16F が必要です。<br>
Deferred の G-Buffer は引き続き RGBA8 の 2 枚です。<br>
出力は SDR で、HDR10 のディスプレイ出力には対応していません。

**3** で立方体を表示し、**J** で平行光を 8 倍にするとハイライトを比較できます。<br>
**H** で Reinhard を選び、**B** で輪郭のにじみを確認できます。**Page Up / Page Down** は 0.5 EV 刻みです。<br>
F5 はグラフィック設定を初期化します。J で切り替えたデモ光源はそのままです。

| GraphicsSettings | 有効範囲 | 既定値 |
| --- | --- | --- |
| toneMapping | None / Reinhard / ACESFit（近似曲線） | None |
| exposureEV | −10 ～ +10、1 EV ごとに光量が 2 倍 | 0 |
| bloomStrength | 0 ～ 4、0 で無効 | 0 |
| bloomThreshold | 0 ～ 64、露出補正前の RGB 最大成分に適用 | 1 |

Bloom は半解像度で高輝度成分を抽出して横・縦にぼかし、シーンへ加算します。<br>
無効時は両パスを省き、中間画像を解放します。合成では手動露出、トーンマッピング、<br>
彩度、コントラスト、明るさの順に適用します。オーバーレイは合成後に描画します。

## 2D レンダリングパイプライン

デモでは **G キーを押している間**、シーンがグレースケールになります。<br>
キーを離すかフォーカスを外すとカラーに戻ります。座標は左上原点、右が +X、下が +Y で単位はピクセルです。

```cpp
// Initialize once per window.
RenderContext _context(hwnd);
RenderPipeline _pipeline({ DrawScene }, { DrawOverlay });

// Render once per frame.
_pipeline.Render(_context, { 0.06f, 0.08f, 0.14f, 1 }, CompositeEffect::Grayscale);
```

DrawScene と DrawOverlay はいずれも `void(Renderer2D&)` の関数かラムダです。<br>
コールバックが参照するデータは実行時に有効である必要があります。各リスト内では登録順に実行します。

1. 最初のリストを設定した内部解像度の RGBA16F テクスチャに描画します。
2. 全画面三角形でテクスチャを読み、スワップチェーンに描画します。<br>
   色調整が初期値なら `CompositeEffect::Copy` は色を維持します。
3. 2 番目のリストを合成後に重ねます。Cursor.cpp ではカーソルと線がこの段階で描かれます。

空でない描画リストごとに drawIndexed を 1 回、合成に draw を 1 回、Bloom が有効なら追加で draw を<br>
2 回発行し、最後に 1 回だけ表示します。従来の単一リスト形式は全パスをシーンとして扱います。<br>
単一バッチ用の RenderContext::Render も使用できます。
