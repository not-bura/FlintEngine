# Flint Package Manager

Windows エディタの **Window → Package** から開きます。<br>
まず保存済みの 2D プロジェクトで Registry の Easing を選択し、Install を押してください。<br>
In Project の一覧に Easing が表示されます。

## 操作

- **Registry / In Project / Updates / Direct** で、利用可能な全パッケージ、導入済み、更新可能、<br>
  直接指定したものを切り替えます。左下の Sort で名前の昇順・降順・ID順を切り替えます。
- 検索欄では名前、ID、説明、作者、バージョンの一部を入力できます。Ctrl+V で貼り付け、<br>
  Clear で解除します。マウスホイールはカーソル位置に応じて一覧または詳細をスクロールします。
- **+ Add file** でパッケージのルートにある .fpackage を選び、フォルダごと登録します。
- **+ By name** は検索欄に登録済みの ID または com.flint.easing@1.0.0 のような指定を<br>
  入力してから押すと直接インストールします。
- **Versions** でバージョンを選び、Update または Switch version を押します。<br>
  Refresh はローカルの一覧を再読込します。新しい版は先に登録してください。
- **Dependencies** は対象バージョンの依存先と、この版を要求する登録済みパッケージを表示します。<br>
  依存先は事前に登録してください。<br>
  直接指定したパッケージを Remove すると不要になった間接依存も導入対象から外れます。<br>
  キャッシュは残ります。
- **Docs / Changes** は README.md と CHANGELOG.md を表示します。<br>
  **Samples** の Import で選択したサンプルをプロジェクトの Samples に保存します。<br>
  サンプルは自動実行されません。

## パッケージの作成

[同梱の Easing](../assets/packages/com.flint.easing@1.0.0/Easing.fpackage) のように、パッケージ専用のフォルダ直下に定義ファイルを1つ置きます。
ファイル名は任意で、拡張子は .fpackage です。UTF-8 JSON（最大 1 MiB）で name と version を必ず指定します。

```text
Motion/
    Motion.fpackage
    Runtime/
        Motion.fscript
    Samples~/
        Example.fscript
    README.md
    CHANGELOG.md
```

実装や素材は通常のプロジェクトと同じファイルで管理します。登録時に .git を除くフォルダ内のファイルを相対パスごとコピーするため、配布するものだけを置いてください。リンクは使用できません。
Runtime は任意のフォルダ名です。サンプルは Samples~ 直下に置きます。

Motion.fpackage の例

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

Windows 2D のスクリプト有効ビルドでは Main.fscript に、解決済みパッケージ内の .fscript を再帰的に結合します。ルートの Samples~ 以下は除外します。<br>
同じ名前の関数を複数定義しないでください。信頼できるコードのみを導入してください。<br>
Unity の C# パッケージ実行、Asset Store、オンライン UPM レジストリとの同期には対応していません。
