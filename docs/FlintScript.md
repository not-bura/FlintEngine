# FlintScript 0.1.0

[Scene の型付き API](ScenePrograms.md) は Editor と Scene Player で使用する。以下は Windows x64 の 2D Player の手順。<br>
Visual Studio の Developer PowerShell でリポジトリ直下から実行する。

```powershell
cmake -S . -B out/build/script -A x64 -DFLINT_BUILD_EDITOR=OFF -DFLINT_BUILD_PLAYER=ON -DFLINT_SCRIPT=ON
cmake --build out/build/script --config Release --target Player
cmake --install out/build/script --config Release --component Player --prefix out/build/script/package
ctest --test-dir out/build/script -C Release -R FlintScript --output-on-failure
```

配布には package 内の player.exe、main.flint、Main.fassembly を使う。<br>
別のソースを指定する場合は構成時に FLINT_SCRIPT_SOURCE を設定する。<br>
通常の Player は FLINT_SCRIPT が既定で OFF のためアセンブリを要求しない。

## 反復開発

```powershell
$tool = "out/build/script/Release/fscript.exe"
& $tool build projects/Shapes2D/Main.fscript out/build/script/package/Main.fassembly
& $tool run out/build/script/package/Main.fassembly Damage 7
```

Damage は 15 を返す。Player 起動中に build したら、Player にフォーカスして F5 を押す。<br>
読み込みや関数の検索に失敗すると前の関数を維持し、デバッガにエラーを出す。<br>
経過秒数はリセットされない。起動時には有効な BackgroundBlue が必須。

## 言語とモジュール

```text
// Ops.fscript
export fn Twice(x: float) -> float { return x * 2; }
```

```text
// Logic.fscript
import Ops.Twice;
struct State { value: float; enabled: bool; }

export fn Tick(n: float) -> float {
    let state: State = State(1, true);
    while (n > 0) {
        if (state.enabled) { state.value = Twice(state.value); }
        else { state.value = state.value + 1; }
        state.enabled = state.enabled == false;
        n = n - 1;
    }
    return state.value;
}
```

```powershell
& $tool build Ops.fscript Ops.fassembly
& $tool build Logic.fscript Logic.fassembly
& $tool run Logic.fassembly Tick 3
```

結果は 6。配布時は両方の .fassembly を同じディレクトリに置く。Player への同梱は<br>
CMake の FLINT_SCRIPT_DEPENDENCIES にビルド済み依存ファイルの絶対パスをセミコロン区切りで渡す。<br>
間接依存も含める。ロード時に名前を解決し、欠落、循環、未公開の関数、非対応 ABI を拒否する。<br>
F5 で依存を含めて読み直す。同一ファイル内では定義済みの関数を呼べる。

変数とフィールドは float、bool、列挙型。enum の値は宣言順に 0 から割り当てる。<br>
構造体はローカルで宣言順に初期化し、個々のフィールドを更新する。数値は単精度。演算子は + - * / < > ==、<br>
数値の組み込み関数は sin、cos、mod。読み書き可能な float のシーンフィールドには += と -= も使える。<br>
各関数は末尾に return が必要。再帰、構造体の一括代入、ネストした構造体は未対応。

## .fassembly 形式 0.1.0

開発中は現行形式のみを読み込む。<br>
旧版の .fassembly とネイティブライブラリは依存先も含めてソースから再ビルドする。<br>
公開関数の ABI は float 1引数、float 戻り値に固定し、ソースで宣言した bool と列挙型は数値として渡す。<br>
型注釈を省略すると float になる。依存モジュールの個別バージョンは管理しない。<br>
Windows x64、リトルエンディアン。バージョンは上位から Major 16 ビット、Minor 16 ビット、Patch 32 ビット。<br>
0.1.0 の先頭 8 バイトは `00 00 00 00 01 00 00 00`。<br>
ローダーは全 64 ビットの一致を確認してから import を解決する。<br>
言語、アセンブリ、ネイティブ ABI は独立して更新する。

名前は1バイトの長さと ASCII 識別子。以下の順で格納する。

1. 先頭 8 バイトに ASSEMBLY_VERSION をリトルエンディアンで格納し、<br>
   続く 1 バイトに import 数を格納する。識別文字列は付けない。
2. import ごとにモジュール名、公開関数名。<br>
   続いてコンポーネントのバインド数 1 バイトと、各バインドの型名とプロパティ名（present は有無の判定）。
3. export ごとに関数名、2バイトの命令数、命令列、名前付き命令の文字列。最後に名前長 0。
4. `Assembly.h` の `Instruction` は、命令の種類を示す `code`（`Operator` 型）、出力、入力 A、入力 B が各1バイト、追加データが4バイトです。<br>
   追加データは単精度定数、関数内の絶対ジャンプ先、または import と先行 export を並べた関数インデックス。

LoadInput、StoreOutput、LoadKey は追加データに固定位置を格納する。<br>
Loader は呼び出し先を含めた必要領域を計算し、VM と JIT が実行開始時に検証する。<br>
型はソース内で検査し、モジュール間の import は従来の float ABI を使う。

has、entity、property、setProperty の文字列を命令順に格納する。<br>
各文字列は長さ 1 バイトと UTF-8 本体（1〜128 バイト）。read、store、<br>
held は呼び出し時のコンテキストを参照し、mod は浮動小数点の剰余を返す。詳細は [シーン実行 API](ScenePrograms.md) を参照。

1ファイル 1 MiB、依存全体 8 MiB、関数ごとに一時値を含む256レジスタ。<br>
1回の実行で呼び出し先を含めて1000万命令、最大64階層。署名や配布元の認証は行わない。

## ノードグラフの試作

[Pulse.fgraph](../projects/Shapes2D/Pulse.fgraph) は時間から背景の青成分を選ぶデータフローグラフ。ノードを接続する GUI は未実装。<br>
既存のコンパイラが型を検査し、VM・JIT・AOT 共通のアセンブリを生成する。

```mermaid
flowchart LR
    time[経過秒] --> wave[sin]
    wave --> test{"波形 < 0"}
    zero[0] --> test
    test --> select[select]
    dark[0.12] -->|true| select
    light[0.78] -->|false| select
    select --> blue[BackgroundBlue]
```

```powershell
$tool = "out/build/script-jit/Release/fscript.exe"
$graph = "projects/Shapes2D/Pulse.fgraph"
$demo = "out/build/script-jit/graph-demo"
cmake --install out/build/script-jit --config Release --component Player --prefix $demo
& $tool build $graph out/build/script-jit/Pulse.fscript
& $tool build $graph "$demo/Main.fassembly"
& $tool jit "$demo/Main.fassembly" BackgroundBlue -1
& "$demo/player.exe"
```

起動後は別の端末でグラフの定数を編集し、Main.fassembly を生成する行だけ再実行する。<br>
Player に戻り F5 で読み直す。生成した .fscript は確認用。<br>
CMake の FLINT_SCRIPT_SOURCE に .fgraph のパスを直接指定することもできる。

1行が1ノードで、ID、演算名、入力元 ID を空白で区切る。export 行は関数名と出力元 ID を指定する。<br>
input は引数、constant は数値、sin / cos は単項、add / sub / mul / div / less は二項。select は条件、<br>
真の値、偽の値の順。両方の値を先に評価する。1ファイル1関数で、共有ノードは一度だけ評価する。<br>
循環、未接続の入力、未使用ノードはエラー。128ノード以内かつコンパイラのレジスタ上限に収まる必要がある。

## 自作 JIT（Windows x64）

開発用 Player では FLINT_SCRIPT_JIT を有効にする。AOT は OFF にする。<br>
JIT は Windows API と C++ 標準ライブラリを使用し、実行時に外部コンパイラや DLL 生成を必要としない。

```powershell
cmake -S . -B out/build/script-jit -A x64 -DFLINT_BUILD_EDITOR=OFF `
    -DFLINT_BUILD_PLAYER=ON -DFLINT_SCRIPT=ON -DFLINT_SCRIPT_JIT=ON
cmake --build out/build/script-jit --config Release --target Player ScriptJITTests
cmake --install out/build/script-jit --config Release --component Player --prefix out/build/script-jit/package
ctest --test-dir out/build/script-jit -C Release -R FlintScript --output-on-failure
out/build/script-jit/Release/fscript.exe jit out/build/script-jit/package/Main.fassembly Damage 7
```

CLI の jit は指定した公開関数を変換して一度実行する。run は VM を使う。<br>
2D Player は起動時と F5 で BackgroundBlue を変換し、フレーム間で使い回す。<br>
ロードに失敗すると旧関数を維持する。JIT のサイズ制限やメモリ確保の失敗時は VM を使う。<br>
Editor 本体への組み込み、関数の永続キャッシュ、ARM64 は未実装。

JIT.cpp が x64 の命令生成、分岐先の解決、XMM レジスタ割り当てを行う。<br>
関数呼び出しは展開し、短い定数演算列を専用に処理する。sin と cos は標準関数を呼んで生成コードに戻る。<br>
実行用ページは書き込み完了後に読み取り・実行専用に変更し、最後の所有者が破棄された時に解放する。<br>
VM と共通の1000万命令制限を分岐の合流点で集計し、後方ジャンプ、呼び出し、復帰前に検査する。<br>
JIT のフレームは2048スロット。巨大な展開は制限される。信頼できるモジュールを使用する。

### JIT の測定

```powershell
cmake --build out/build/script-jit --config Release --target ScriptBench
./tools/ScriptBench/Compare.ps1 -Build out/build/script-jit
```

比較用の ScriptBench のみ AVX2 対応 CPU と .NET 11 SDK が必要。下記の CoreCLR 比較と同じ手順で再測定。<br>
変換時間はロード済み関数から実行可能になるまでの3回の中央値。JIT の一括 SIMD は未実装。

| ケース | JIT 変換 | VM ns/反復 | JIT ns/反復 | CoreCLR ns/反復 |
|---|---:|---:|---:|---:|
| 逐次積和 | 17.8 µs | 3.9972 | 1.1792 | 1.1792 |
| 関数経由 | 39.0 µs | 11.9708 | 1.2248 | 1.1792 |
| 規則的な分岐 | 35.1 µs | 5.5824 | 0.4156 | 0.4156 |
| 不規則な分岐 | 32.3 µs | 11.7480 | 3.7600 | 3.8152 |

不規則な分岐では17から開始し、値を倍にして1000003を超えたら引き戻す。<br>
各反復で分岐に応じてスコアを加減算する。規則的な分岐の旧 JIT は 0.9076 ns/反復。<br>
ループ末尾での条件判定と命令数集計の統合後に再測定した。

## AOT と DLL

信頼できるコードの配布用に、VM と別のビルドディレクトリを使用する。

```powershell
cmake -S . -B out/build/script-aot -A x64 -DFLINT_BUILD_EDITOR=OFF `
    -DFLINT_BUILD_PLAYER=ON -DFLINT_SCRIPT=ON -DFLINT_SCRIPT_AOT=ON
cmake --build out/build/script-aot --config Release --target Player
cmake --install out/build/script-aot --config Release --component Player --prefix out/build/script-aot/package
```

fscript native Main.fassembly Main.cpp で解決済みの依存関係を含む C++ を生成する。<br>
CMake はこれを MSVC で MainNative.dll に変換する。Player は起動時に DLL をリンクする。<br>
配布は player.exe、main.flint、MainNative.dll の3点。依存アセンブリを変更したら DLL も再ビルドする。<br>
実行中の F5 更新と命令数の監視は VM 専用。AOT で無限ループは停止しない。

ネイティブ ABI 0.1.0 では関数名に `vMajor_Minor_Patch` を含める。<br>
DLL の C ABI には各関数名に対して次の2種類のエクスポートがある。

- float Flint_v0_1_0_Name(float x)
- void FlintBatch_v0_1_0_Name(float* data, unsigned count)

後者は配列の各要素を独立に変換し、同じ配列に書き戻す。/arch:AVX2 を指定してコンパイルした場合、<br>
四則演算と対応する関数呼び出しで構成された処理は 8要素ずつ並列化する。<br>
余りは単一要素ずつ処理する。分岐やループ付きの関数は通常の反復を使用する。<br>
ベンチマーク DLL は AVX2 必須。Player は既定の命令セットを維持する。

## CoreCLR 比較

```powershell
cmake --build out/build/script --config Release --target ScriptBench
./tools/ScriptBench/Compare.ps1
```

Intel Core Ultra 7 265、Windows x64、MSVC Release /fp:precise、.NET 11.0.1 Release。<br>
CoreCLR は階層型コンパイルを無効化し、関数のインライン化を許可。各ケース25万反復または25万要素。<br>
3回ウォームアップ後に11回測った中央値を3プロセスで取得し、その中央値を示す。<br>
ロード、コンパイル、配列初期化、結果照合の時間は含めない。逐次処理は最終値のビット列、<br>
一括処理は全要素のビット列から計算したハッシュを照合する。VM と DLL では配列の値も直接比較する。

| 1反復または1要素あたり | VM | DLL | CoreCLR |
|---|---:|---:|---:|
| 逐次積和 | 4.0208 ns | 1.1792 ns | 1.1916 ns |
| 関数経由の逐次積和 | 12.0856 ns | 1.1812 ns | 1.1800 ns |
| 規則的な分岐 | 5.9132 ns | 0.4156 ns | 0.4152 ns |
| 配列の積和、C# 通常ループ | 12.9892 ns | 0.0444 ns | 0.2036 ns |
| 同じ配列、C# Vector&lt;float&gt; | 12.9892 ns | 0.0444 ns | 0.0568 ns |

配列は事前に初期化した約1 MB のデータ。VM は各要素ごとに Execute で呼び出す。<br>
DLL は一括呼び出し。最後の2行は同一の DLL 計測値に対して C# の実装を変えている。<br>
関数経由のケースは FlintScript 側では別モジュール、C# 側では同一アセンブリ内の関数。<br>
この結果はキャッシュ、CPU、処理内容に依存し、ゲーム全体の性能差を表さない。

別測定で Bench.fassembly から C++ を生成する CLI が約24 ms、<br>
生成済み C++ から CMake 経由で DLL を再ビルドするのに約997 ms。各1回の壁時計時間。<br>
ベンチマークの LoadLibraryExW は DLL 再生成直後で約11.2 ms、後続2回は約0.27 ms。
