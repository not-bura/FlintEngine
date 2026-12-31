# 開発環境とビルド

[← FlintEngine](../README.md)

## 必要な環境

| 対象 | 必要なもの |
| --- | --- |
| Windows x64 共通 | Visual Studio 2026 の「C++ によるデスクトップ開発」と CMake ツール |
| Editor のビルド | Vulkan SDK |
| Editor の実行 | Vulkan 1.3 と Dynamic Rendering に対応した GPU とドライバー |

CLI または MCP だけをビルドする場合、Vulkan SDK は不要です。

## ビルドと起動

リポジトリ直下の PowerShell で次のコマンドを実行します。<br>
既定では Editor、CLI、MCP をビルドし、続くコマンドで UI を検証して Editor を開きます。

```powershell
./Setup.ps1 -Build
$bin = "./out/build/windows-x64/bin/Debug"
& "$bin/cli.exe" ui check
& "$bin/editor.exe"
```

## ビルド対象の選択

| 操作 | コマンド |
| --- | --- |
| Editor だけ | `./Setup.ps1 -Build -App Editor` |
| 2D Player | `./Setup.ps1 -Build -App Player -Configuration Release` |
| サンプル対応 Player | `./Setup.ps1 -Build -App Player -PlayerProfile Scene -Configuration Release` |
| CLI だけ | `./Setup.ps1 -Build -App CLI` |
| MCP だけ | `./Setup.ps1 -Build -App MCP` |
| 通常構成の Release | `./Setup.ps1 -Build -Configuration Release` |
| テストのビルドと実行 | `./Setup.ps1 -Test` |
| Vulkan サンプルもビルド | `./Setup.ps1 -Build -Samples` |

`-Test` は Editor、CLI、MCP、Player とテストをビルドして CTest を実行します。<br>
`-App` は通常の Windows ビルド対象を絞るオプションです。`-Samples` を省いて再構成するとサンプルが外れます。

## エンジン開発環境のセットアップ

Windows x64 の PowerShell でリポジトリ直下から実行します。引数なしでは Windows を選択します。

> [!NOTE]
> スクリプトの実行が無効というエラーが出た場合は、<br>
> [PowerShell の実行ポリシーで停止した場合](#powershell-policy)を参照してください。

~~~powershell
./Setup.ps1 -Target Windows
./Setup.ps1 -Target Android
./Setup.ps1 -Target All
~~~

必要な行を一つ選びます。`-Build` を付けると準備後に Debug ビルドまで実行します。

- Windows では Visual Studio 2026 または Build Tools の「C++ によるデスクトップ開発」(v145、<br>
  Windows SDK) と CMake を使用します。Vulkan SDK を初回取得する場合は 7z 対応の tar.exe も必要です。<br>
  配布ファイルを SHA-256 で検証して必要なファイルを展開します。
- Android SDK と NDK は `External/Android` に取得します。<br>
  `android/local.properties` に SDK、NDK、CMake のパスを指定している場合は解除してください。<br>
  各 SDK の規約を確認し、同意する場合のみ進めてください。
- JDK 17 は JAVA_HOME または PATH から探します。<br>
  不足時の Temurin JDK 17 とプロジェクト用 Gradle 8.9 は `External/` に取得します。<br>
  Setup.ps1 は Gradle のキャッシュ、Android の設定とデバッグ署名鍵、<br>
  一時ファイルの保存先を `External/` 内に設定し、終了時に環境変数を戻します。<br>
  直接 Gradle や Android Studio を使う場合は各ツールの保存先設定が適用されます。

<a id="powershell-policy"></a>

### PowerShell の実行ポリシーで停止した場合

次のエラーは、PowerShell が `Setup.ps1` の読み込みを拒否したときに表示されます。<br>
セットアップ処理はまだ始まっていません。

> このシステムではスクリプトの実行が無効になっているため、<br>
> ファイル …\Setup.ps1 を読み込むことができません。

リポジトリの入手元と `Setup.ps1` の内容を確認し、<br>
信頼できる場合はリポジトリ直下で次のコマンドを実行してください。

~~~powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Setup.ps1 -Target All
~~~

この指定は起動した PowerShell プロセスの終了時に失効します。管理者権限や PC 全体の設定変更は不要です。<br>
PowerShell 7 を使う場合は `powershell.exe` を `pwsh` に置き換えてください。<br>
`-Target Windows`、`-Target Android`、`-Build` も同様に使えます。

- ZIP から展開したファイルなどで「デジタル署名されていません」と表示される場合は、信頼できることを<br>
  確認したうえで `Unblock-File -LiteralPath .\Setup.ps1` を実行し、上のコマンドを再試行してください。<br>
  ブロック解除はこのファイルに残ります。
- 引き続き実行できない場合は `Get-ExecutionPolicy -List` で設定を確認してください。<br>
  `MachinePolicy` または `UserPolicy` が `Undefined` 以外の場合は組織のポリシーが優先されます。<br>
  実行が制限されている場合は管理者に相談してください。

詳細は Microsoft の [PowerShell の実行ポリシーについて](https://learn.microsoft.com/ja-jp/powershell/module/microsoft.powershell.core/about/about_execution_policies)を参照してください。

## Windows の CMake ビルド

Windows 版のビルド定義はリポジトリ直下の `CMakeLists.txt` で管理します。<br>
Visual Studio 2026 の「Windows 用 C++ CMake ツール」を導入し、次を実行してください。

~~~powershell
./Setup.ps1 -Target Windows -Build
~~~

Visual Studio では生成された `out/build/windows-x64/FlintEngine.slnx` を開きます。<br>
テストやベンチマークを含む全ターゲットを見る場合は `obj/FlintEngine.slnx` を使います。<br>
`.vcxproj` は CMake が生成するため、ターゲットやソースの変更は CMakeLists.txt または<br>
cmake/ 配下で行います。`-Build` を省くとソリューションの生成まで行います。<br>
リポジトリを「フォルダーを開く」で開き、 CMake プリセットを選択して開発することもできます。

- 共通ライブラリと両アプリは [CMakeLists.txt](../CMakeLists.txt)、描画とシェーダー生成は [cmake/Vulkan.cmake](../cmake/Vulkan.cmake)、<br>
  テストは [tests/CMakeLists.txt](../tests/CMakeLists.txt) に定義します。
- Editor と CLI は `FlintWorkspace` を共有します。<br>
  Win32 のウィンドウ管理は `FlintEditorWindow`、UI の描画データ生成は `FlintEditorRenderer` が担当します。<br>
  CLI 単独では `-DFLINT_BUILD_EDITOR=OFF -DFLINT_BUILD_SAMPLES=OFF -DBUILD_TESTING=OFF` を指定します。<br>
  Visual Studio の起動プロジェクトは Editor です。
- 生成済みの .vcxproj や .slnx は再生成されるため、ファイル追加や設定変更は CMakeLists.txt に記述します。

Visual Studio 2026 付属の CMake を優先し、見つからなければ PATH 上の CMake を使います。<br>
プリセットは Visual Studio 18 2026 ジェネレーターと x64 を使用します。<br>
CMake が PATH にある開発者用 PowerShell では、セットアップ後に次のコマンドを直接実行できます。

~~~powershell
cmake --preset windows-x64
cmake --build --preset windows-debug
ctest --preset windows-debug
cmake --build --preset windows-release
ctest --preset windows-release
cmake --install out/build/windows-x64/obj --config Release --prefix out/build/package
~~~

`out/build/windows-x64/` 配下で、Editor と CLI は `bin/<構成>/` に出力します。<br>
Visual Studio のプロジェクトファイル、CMake の生成物、ライブラリ、テスト、Player、サンプルは<br>
`obj/` にまとめます。`cmake --install` はEditor、CLI、MCP と共通アセットだけを指定先にまとめます。<br>
CTest は `-DBUILD_TESTING=OFF` で除外できます。<br>
Android の APK は Gradle から `android/CMakeLists.txt` を使います。

Ninja を使う場合は、セットアップ後に x64 の開発者用 PowerShell で次を実行します。<br>
日本語版 MSVC のヘッダー依存情報を正しく認識できるよう、構成とビルドは UTF-8 のシェルで行います。<br>
すでに別のコードページで構成した場合は、<br>
初回のみ `cmake --fresh --preset windows-ninja` で再構成してください。

~~~powershell
chcp 65001
cmake --preset windows-ninja
cmake --build --preset windows-ninja-debug
ctest --preset windows-ninja-debug
~~~

## Debug と Release

| 項目 | Debug | Release |
| --- | --- | --- |
| GPU タイムスタンプ、P、V、タイトルの統計、カリング結果の CPU 読み戻し | 有効化可能 | ビルドから除外 |
| GLSL | FLINT_DEBUG を定義 | 診断用の分岐を除外し -O で最適化 |
| ゲーム側の画質設定、デモ、RenderGraph、入力検証 | 有効 | 有効 |

以下の GPU 時間・デバッグ表示・タイトルの説明は Debug 用です。<br>
GraphicsSettings と DisplayInfo の診断用メンバーは _DEBUG のときだけ定義されるので、<br>
利用側も構成をそろえてください。Vulkan Validation は外部から有効化できます。

MSVC の Release は編集系ターゲットでサイズ最適化を有効にします。<br>
速度優先の比較には CMake で `-DFLINT_COMPACT_TOOLS=OFF` を指定します。

## 編集処理の計測

`cmake --build out/build/windows-x64/obj --config Release --target EditorBenchmark` で計測用ターゲットを<br>
ビルドし、 `./out/build/windows-x64/obj/tests/Release/EditorBenchmark.exe` を実行します。<br>
各列は 1 回あたりの平均時間（µs）です。

1. ウィンドウ幅を変えたワークスペースの再配置
2. 128 オブジェクトのシーンをメモリ上のテキストから検証・復元
3. 変更のないシーンの Snapshot 取得と内容比較
4. 選択を交互に変更した後のシーンの文字列化
5. 再生セッションの作成（履歴なし、データ共有）
6. 再生セッションの作成と初回の位置変更（配列のコピーを含む）

同じマシンで他のビルドが終了してから各構成を交互に実行し、複数回の中央値を比較します。<br>
ディスク読み込み、GPU 描画、アプリの起動時間は含みません。`FLINT_COMPACT_TOOLS=ON` のときに<br>
`FLINT_FAST_EDITING=ON` を併用すると、UI とレイアウト、シーン処理に速度優先の設定を適用できます。
