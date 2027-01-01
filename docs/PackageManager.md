# Flint Package Manager

Windows エディタの **Window → Package** から開きます。<br>
まず保存済みの 2D プロジェクトで Registry の Easing を選択し、Install を押してください。<br>
In Project の一覧に Easing が表示されます。

## 操作

- **Registry / In Project / Updates / Direct** で、利用可能な全パッケージ、導入済み、更新可能、<br>
  直接指定したものを切り替えます。左下の Sort で名前の昇順・降順・ID順を切り替えます。
- 検索欄では名前、ID、説明、作者、バージョンの一部を入力できます。Ctrl+V で貼り付け、<br>
  Clear で解除します。マウスホイールはカーソル位置に応じて一覧または詳細をスクロールします。
- **+ Add file** で package.json、単体の .fscript、.tgz、.tar.gz、.zip を登録します。<br>
  アーカイブの package.json は直下または1階層下に置きます。<br>
  展開対象は英数字などの簡単な名前を持つ対応ファイルで、合計16 MiBまでです。
- **+ Git URL** は検索欄に公開 HTTPS リポジトリの URL を貼り付けてから押します。<br>
  Git for Windows が必要です。既定ブランチの内容を一度取り込みます。<br>
  認証、タグやブランチ指定、リモートの自動更新には対応していません。
- **+ By name** は検索欄に登録済みの ID または com.flint.easing@1.0.0 のような指定を<br>
  入力してから押すと直接インストールします。
- **Versions** でバージョンを選び、Update または Switch version を押します。<br>
  Refresh はローカルの一覧を再読込します。新しい版は先に登録してください。
- **Dependencies** は対象バージョンの依存先と、この版を要求する登録済みパッケージを表示します。<br>
  依存先は事前に登録してください。<br>
  直接指定したパッケージを Remove すると不要になった間接依存も導入対象から外れます。<br>
  キャッシュは残ります。単体スクリプトの場合は確認後にプロジェクト側のコピーを削除します。
- **Docs / Changes** は README.md と CHANGELOG.md をテキストで表示します。<br>
  **Samples** の Import で Samples~ 直下の .fscript をプロジェクトの Samples にコピーします。<br>
  サンプルは自動実行されません。

## パッケージの作成

[同梱の Easing](../assets/packages/com.flint.easing@1.0.0/) を参考に、独立したフォルダ内に package.json と Runtime ディレクトリを作ります。

```json
{
    "name": "com.example.motion",
    "version": "1.0.0",
    "displayName": "Motion",
    "description": "Animation helpers",
    "author": "Example",
    "dependencies": { "com.flint.easing": "1.0.0" }
}
```

バージョンは数値3組の完全一致です。同じ ID とバージョンの内容は変更せず、新しい版として登録してください。<br>
循環、欠落、バージョンの競合はインストール前に検出します。

## 保存とビルド

ローカル登録先は editor.exe の隣の PackageRegistry です。<br>
プロジェクトの Packages/manifest.json に直接依存と解決済みバージョン、<br>
Packages/Cache に実体を保存します。別の PC にプロジェクトを渡すときは Packages ごと含めてください。<br>
古い形式の Packages/Registry も読み取ります。

Windows 2D のスクリプト有効ビルドでは Main.fscript、Packages 直下の .fscript、<br>
解決済みパッケージの Runtime 以下の .fscript を結合します。<br>
同じ名前の関数を複数定義しないでください。信頼できるコードのみを導入してください。<br>
Unity の C# パッケージ実行、Asset Store、オンライン UPM レジストリとの同期には対応していません。
