# FlintScript でシーンを追加する

Windows x64 で Visual Studio と Vulkan SDK を使います。初回はリポジトリ直下で次を実行します。

```powershell
cmake -S . -B out/build/scene -A x64 -DFLINT_BUILD_EDITOR=ON -DFLINT_BUILD_PLAYER=ON `
    -DFLINT_PLAYER_PROFILE=Scene -DFLINT_BUILD_SAMPLES=ON -DFLINT_SCRIPT_JIT=ON
cmake --build out/build/scene --config Release --target ScenePackages Editor Samples
```

配布単位は `out/build/scene/packages/Release/<名前>/` です。<br>
全プロジェクトで同じ player.exe を使い、main.flint と Scenes 以下のモジュールを個別に揃えます。<br>
変更後の一括出力には ScenePackages だけを再ビルドします。<br>
削除した依存ファイルが旧出力に残る場合があるため、リリース時は新しいビルドディレクトリを使います。

## Cube を元に別のシーンを作る

1. `projects/Cube` を `projects/Spinner` にコピーして Cube.flint を Spinner.flint に変更します。
2. ファイル内の script 行を次の行に置き換えます。オブジェクト数は変えません。

   ```text script "Spinner" "Script Spinner" 0 0 0 0 0 0 0 1 1 1 ```

3. Main.fscript の Shortcut を削除し、UpdateEntity を次のように変更します。

   ```text export fn UpdateEntity(seconds: float) -> float {
       if (cube.present) { entity.transform.rotation.y = entity.base.rotation.y + seconds * 115; }
       return 0;
   } ```

4. ScenePackages をビルドし、`out/build/scene/packages/Release/Spinner/player.exe` を起動します。<br>
   Editor で開く場合は Editor も再ビルドしてから Spinner.flint を選びます。

## 実行の境界

SceneProgram は Script コンポーネントの名前から実行ファイル横の Scenes/<名前>.fassembly を読み込みます。<br>
ビューポート作成時に設定値を評価し、時間や距離で変化する関数をバインドします。<br>
Scene 構成での変更反映には再ビルドとシーンの再読み込みが必要です。

| 有効化する export | 主なフック | 参照先 |
| --- | --- | --- |
| DrawShapes | ColorRed、ColorGreen、ColorBlue、ColorAlpha | Shapes2D |
| DrawMeshes | UpdateEntity、FaceColor、OnKey | Cube、Mixed |
| DrawInstances | GridRadius、InstanceHeight | City |
| StreamTerrain | Height、Shade、TerrainTint、CameraX など | Terrain |
| DrawSurfaces | 材質と描画設定 | StudioPBR、StudioToon |
| Trace | TraceInit、TraceParameters、OnKey | Cornell |

各関数は数値を一つ受け取り一つ返します。<br>
有効化には bool の true を返します。Trace は通常の 3D 描画と排他です。<br>
同じフォルダの Trace.comp をビルドすると Scenes/<名前>.spv が生成されます。<br>
新しいシェーダーでは TraceSettings が渡す定数とリソースの配置を合わせます。

ScenePackages は `fscript pack` でビルド済みの import 先も検証してコピーします。<br>
単体の Player ターゲットでは FLINT_PLAYER_SCENE の隣の Main.fscript と任意の Trace.comp が対象です。<br>
追加の import 先は別途用意してください。

既存の描画機能を組み合わせる範囲なら C++ の登録作業は不要です。<br>
新しい描画方式やデバイス入力を追加する場合は src/Presentation/Scene 側に処理とフックを実装します。<br>
Android 版は選択した .flint の 2D・3D シーンを OpenGL ES 3.0 で描画します。<br>
Editor の Android 設定では Interpreter が既定です。プロジェクトと同じフォルダにある Main.fscript を<br>
単一の Main.fassembly として APK に格納し、SceneView で UpdateEntity を実行します。FaceColor、<br>
InstanceHeight、Height による色や形状の指定にも対応します。外部モジュールの import は使えません。<br>
AOT では Main.fscript を C++ に変換して APK のネイティブライブラリに組み込みます。

## シーンの AOT ビルド

Editor の File → Build から Windows の Scene または Android を選び、モードを AOT にして Build を実行します。<br>
信頼できる Main.fscript を使用してください。Windows の Vulkan、DirectX、<br>
OpenGL はいずれも同じスクリプトを player.exe に組み込みます。スクリプトを変更したら再ビルドしてください。

CMake から Scene をビルドする場合は `-DFLINT_SCRIPT_AOT=ON -DFLINT_SCRIPT_JIT=OFF` を指定します。<br>
macOS の Metal 版では `-DFLINT_SCRIPT_AOT=ON` を指定します。<br>
中間ファイルの .fassembly はビルド時にだけ使用します。

## 型付き API

```text
component Motion motion { speed: float; }

export fn UpdateEntity(seconds: float) -> float {
    if (motion.present) {
        entity.transform.position.x += input.axis("Horizontal") * motion.speed * deltaTime;
        if (input.held(Key.Shift)) { motion.speed += deltaTime; }
    }
    return 0;
}

export fn OnKey(key: Key) -> float {
    if (key == Key.L) { lighting.points = lighting.points == false; return 1; }
    return 0;
}
```

この例では Motion に数値プロパティ speed を用意します。大文字と小文字は区別します。<br>
A と D で X 軸に移動し、Shift を押すと加速します。`input.axis("Vertical")` は W と S、<br>
`input.axis(Key.Right, Key.Left)` は右と左の差を返します。キーと軸の名前はコンパイル時に確定します。

`component 型名 別名 { ... }` は import の後に置きます。<br>
タグだけなら `component Cube cube {}` と書けます。別名.present は読み取り専用の bool です。<br>
宣言した float のプロパティが実体にない場合、読み出しは 0、書き込みは破棄されます。<br>
コンパイラが固定位置を割り当て、SceneView がシーン同期時に各 Entity の保存済みプロパティと照合します。

`UpdateEntity` は描画前に各 Entity で実行されます。<br>
entity.base は同期時のローカル Transform、entity.transform は実行時のローカル Transform です。<br>
どちらも position、rotation（度）、scale の x、y、z を参照できます。<br>
entity.index は 0 始まりで、entity.count は総数、deltaTime はフレーム秒数です。<br>
読み取りはコールバック開始時の値を返し、書き込みは終了時に実行用コピーへ反映します。<br>
再同期すると元データからコピーを作り直します。

| コールバック | 利用できるフィールド |
| --- | --- |
| OnKey | lighting.sun、lighting.points、mesh.glass、mesh.shading、mesh.texture、surface.*、trace.* |
| PointLight | light.position、light.radius、light.color、light.intensity |
| FaceColor、TerrainTint | color.r、color.g、color.b |
| InstanceHeight、Height、Shade | sample.z、Shade では sample.level も利用可能 |
| TerrainTint | sample.dx、sample.dz |
| TraceInit | trace.* への書き込み |
| TraceParameters | trace.*、target.position、target.scale の参照と payload.* への書き込み |

`OnKey` はリピートを除くキー押下時に呼ばれ、共通の画質操作が優先されます。<br>
利用できる型やフィールドの一覧は [SceneAPI.h](../src/Domain/Script/SceneAPI.h) にあります。<br>
異なる列挙型の代入、未定義名、読み取り専用フィールドへの書き込みはコンパイルエラーです。

[Cornell](../projects/Cornell/Main.fscript) は独自の enum と構造体を使います。TraceState は最大 7 フィールド、<br>
TracePayload は最大 14 フィールドを宣言順に配置します。TraceParameters の戻り値は蓄積回数の上限です。<br>
出力はシェーダーの 28 ワード中 7、11、15、16..23、25..27 に格納され、24 はサンプル番号です。

シーンのコンテキストは VM、シーン AOT（`fscript scene-native`）、Windows x64 自作 JIT で使えます。<br>
単体の native 変換はコンテキストを要求する関数に対応していません。
