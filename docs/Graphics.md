# 描画設定と最適化

[← FlintEngine](../README.md)

## パイプラインのウォームアップ

起動時に GPU が対応する MSAA 倍率ごとの描画パイプラインを生成し、出力形式が決まった時点で<br>
合成とオーバーレイも生成します。Vulkan のキャッシュを %LOCALAPPDATA%\FlintEngine に GPU、<br>
ドライバー、キャッシュ UUID 別に保存し、次回はヘッダーとチェックサムを検査して読み込みます。<br>
タイトルの PSOs は生成数、cache は起動時に読み込んだバイト数です。<br>
キャッシュのヒット数や短縮時間は計測していません。

## グラフィック設定

ウィンドウごとに RenderContext で設定します。タイトルバーに内部解像度、<br>
出力解像度、適用中の MSAA 倍率、フィルター、実際の表示モード、明るさを表示します。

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
| C | インスタンスの GPU カリング | 有効 |
| P | GPU 時間計測 | 無効 |
| V | 3D デバッグ表示 | 通常表示 |
| N | Linear の異方性フィルタリング | 対応時に有効 |

```cpp
auto _settings = _context.GetSettings();
_settings.renderScale = 0.75f;
_settings.samples = 4;
_settings.filter = ScaleFilter::Linear;
_settings.presentMode = PresentMode::Mailbox;
_settings.brightness = 1.f;
_settings.contrast = 1.1f;
_settings.saturation = 0.9f;
const bool _accepted = _context.SetSettings(_settings);
```

- SetSettings は範囲外の値を拒否し、false を返して前の設定を維持します。変更は次の描画時に反映します。
- GetSettings は指定値、GetDisplayInfo は描画時の実際の表示モード、<br>
  解像度、スワップチェーン画像数を返します。
- FIFO は垂直同期、Mailbox は最新のフレームを優先、 Immediate はティアリングが起こり得ます。<br>
  非対応のモードは FIFO に戻ります。
- 内部解像度の倍率は 0.5～2.0 です。幅と高さに適用し、デバイスの上限に合わせます。<br>
  2 倍では画素数が約 4 倍になります。
- MSAA の指定値は 1、2、4、8 です。カラーと深度の両方で使える倍率から、指定値以下の最大値を選びます。<br>
  実際の倍率は `GetDisplayInfo().samples`、<br>
  対応倍率のビットマスクは `GetDisplayInfo().supportedSampleMask` で取得できます。
- Forward では不透明 3D とシーン内 2D を同じ描画先に描き、<br>
  ポストプロセスの前に 1 回だけサンプルを平均します。オーバーレイには MSAA を適用しません。<br>
  高い内部解像度と高倍率の MSAA を併用すると GPU メモリの使用量が増えます。
- 彩度、コントラスト、明るさは各 0～2、初期値は 1 です。<br>
  合成時にこの順で適用し、Grayscale は彩度を一時的に 0 にします。
- オーバーレイは出力解像度で描画し、色調整の対象外です。グラフィック設定は実行中のみ保持します。

## GPU インスタンシング

**6** で 129 × 129 個の立方体を表示し、**C** で GPU カリングの有無を比較できます。<br>
**F9** で影を有効にすると、タイトルに本描画と影のインスタンス数が別々に表示されます。

~~~cpp
const Matrix4x4 _models[]{ Matrix4x4::Translation(-2, 0, 0), Matrix4x4::Translation(2, 0, 0) };
const auto _instances = _context.CreateInstances(_models);

_pipeline.SetOpaquePass([_mesh, _instances, &_camera](Renderer3D& draw)
{
    draw.Instances(_mesh, _instances, _camera.View());
});
~~~

各行列はメッシュ座標からバッチ内へのアフィン変換です。CreateInstances は入力をコピーし、<br>
初回使用時に GPU へ転送します。描画を停止したら作成元の RenderContext で DestroyInstances を呼びます。<br>
カメラの移動に伴う配置バッファの作り直しは不要です。

同じメッシュとマテリアルをまとめたバッチごとに Compute Shader を 1 回実行します。<br>
変換後の境界ボックスをカメラと平行光の範囲に対して別々に判定し、可視 ID と描画数を GPU 上で生成します。<br>
本描画と有効な影パスで、それぞれ 1 回の DrawIndexedIndirect を発行します。<br>
C で無効にした場合も可視 ID の生成は行います。地形ストリーミングの CPU 判定とは独立しています。

## GPU 計測とデバッグ表示

**P** でタイムスタンプ計測を切り替えます。GetDisplayInfo().timings は直前の完了フレームの計測結果です。<br>
valid が true の場合、転送、カリング、影、Scene または Geometry、Lighting、Bloom、<br>
合成の各区間がミリ秒単位で取得できます。表示待ちや CPU 時間を含むフレームレートとは別の指標です。<br>
GPU の処理は重なる場合があるため、各値はコマンド列の境界間の時間として比較してください。<br>
タイムスタンプ非対応時と無効時は valid が false です。

**V** で通常表示 → ベースカラー → カメラ空間法線→ 粗さ → 金属度 → 対数深度 → 平行光の<br>
可視率の順に切り替えます。可視率は白が照射、黒が遮蔽です。影が無効ならすべて白です。<br>
検査中は 3D シーンの Bloom、露出、トーンマッピング、色調整を一時的に無効化し、通常表示で復帰します。

## クラスタ単位のストリーミング

**5** で地形デモ、**Space 長押し** で自動移動停止、 **F7** で予算を切り替えます。<br>
**F5** は全設定を初期化します。地形は 32 × 32 区画で、各区画に 5 段階の形状（8～128 分割）と<br>
5 段階のテクスチャ（32～512 ピクセル四方）を用意しています。最高精度換算では 33,554,432 三角形です。<br>
デモでは要求された区画と精度のデータだけをワーカースレッドで生成します。

| F7 の順序 | 常駐データ上限 | 1 フレームの転送予約上限 | 同時ジョブ | 形状の許容誤差 | テクセル / ピクセル |
| --- | ---: | ---: | ---: | ---: | ---: |
| 初期値 | 64 MiB | 2 MiB | 6 | 2 px | 1 |
| 軽量 | 8 MiB | 512 KiB | 4 | 4 px | 0.5 |
| 標準 | 32 MiB | 1 MiB | 6 | 2 px | 0.75 |

```cpp
auto _settings = _context.GetSettings();
_settings.streaming.residentBytes = 32ull << 20;
_settings.streaming.uploadBytes = 1ull << 20;
_settings.streaming.errorPixels = 2.f;
_settings.streaming.texelsPerPixel = 0.75f;
_context.SetSettings(_settings);
```

### 処理の流れ

1. 構築時にクラスタの境界球から空間階層を作ります。<br>
   毎フレーム CPU で視錐台外の枝を除外します。Debug では全件判定の可視数とも比較します。
2. 前回の描画解像度とカメラに基づき、投影誤差で形状 LOD、投影サイズでテクスチャの解像度を選びます。<br>
   粗い段階を優先し、同一段階では画面上の大きい区画から配分します。
3. 必要なデータを非同期で読み込み、不要になった結果は破棄します。<br>
   未到着時は常駐済みデータか簡易メッシュを使います。テクスチャがない区画は頂点カラーで描画します。
4. 予算が不足すると、目標の詳細度と一致しないページを最終使用の古い順に解放します。<br>
   Vulkan リソースは GPU の完了を待ってから破棄します。

### 計測と制約

- タイトルの tested は個別判定した区画数、visible と culled は全区画に対する可視数と除外数です。tris は<br>
  簡易メッシュを除く送信三角形数、tex と proxy はテクスチャ使用区画数と簡易メッシュ使用区画数です。
- MiB は常駐中の頂点・インデックス・ミップを含む RGBA8 の合計と予算、<br>
  KiB は当該フレームで新規登録した転送データ量です。<br>
  GPU が生成する下位ミップは転送量に含めません。総 VRAM 使用量ではありません。<br>
  簡易メッシュ、転送用領域、解放待ちの資源、アライメント、その他の Vulkan 資源は別途必要です。
- pending は読み込み中と待機中の要求数です。evicted は予算による解放数、<br>
  failed は読み込みエラー数で、ともに累積です。タイトルは約 300 ms ごとに更新します。
- StreamSource はクラスタごとに粗い順のメタデータを持ち、ロード関数にクラスタ ID と段階番号を<br>
  渡します。コールバックは並行実行されるため、必要な入力を保持し Vulkan を操作しないでください。<br>
  デモの入力は手続き生成です。ファイル形式やディスクキャッシュは未実装です。
- 各段階は一括で転送できるサイズに分割してください。転送予約上限を超える段階は選択されません。<br>
  形状はクラスタ中心からの相対座標で、ビュー行列は回転・平行移動のみを想定しています。
- 予算は StreamingScene ごとに適用します。不透明パスでフレームごとに 1 回 Draw を呼び、<br>
  RenderContext と簡易メッシュをシーンより長く保持してください。<br>
  描画を中断した場合もキャッシュはシーンの破棄まで残ります。
- 現状はクラスタごとに独立したメッシュと画像を保持し、各可視区画に 1 回の描画命令を発行します。<br>
  地形クラスタの GPU 駆動の可視判定、遮蔽判定、単一画像内の疎なページ割り当ては未実装です。
