# プロジェクトと World の保存形式 v1

[Worlds サンプル](../projects/Worlds/Worlds.flint) は Earth と Moon を別のファイルに保存する。<br>
Windows 版の Editor、CLI、Player にはプロジェクトまたは個別の World を渡せる。<br>
Editor でプロジェクトを開くと起動 World が編集対象になる。もう一方の World は「開く」で別タブに追加できる。

```powershell
$bin = "out/build/windows-x64/bin/Debug"
& "$bin/cli.exe" scene inspect projects/Worlds/Worlds.flint
& "$bin/cli.exe" scene check projects/Worlds/Assets/Worlds/Moon.fworld
& "$bin/cli.exe" scene edit projects/Worlds/Worlds.flint out/build/edited.fworld select cube position 1 2 3
& "$bin/editor.exe" projects/Worlds/Worlds.flint
```

`scene edit` の出力先には未作成のファイル名を指定する。<br>
コピーには元の World ID が残る。独立したアセットとして使うときは新しい ID を付ける。

## プロジェクトの境界

```text
Worlds/
├── Worlds.flint
├── Config/
│   └── Application.fconfig
└── Assets/
    └── Worlds/
        ├── Earth.fworld
        └── Moon.fworld
```

Editor の新規作成では、保存先のフォルダにプロジェクト定義と空の `Assets/Worlds/Main.fworld` を作る。<br>
既存の起動設定や Main がある場合は別のフォルダを選ぶ。

```text
format = 1

Project:
    name = "Worlds"
```

プロジェクト ID は持たない。<br>
起動先を変更するときだけ `Config/Application.fconfig` にプロジェクトルートからの相対パスを書く。

```text
format = 1

Startup:
    world = "Assets/Worlds/Earth.fworld"
```

新形式では選択位置やエディタカメラを制作データに書かない。復旧ファイルは既存の Editor の仕組みを使う。<br>
旧 `FlintProject 0.1.0` は従来の形式で開き、保存する。自動変換は行わない。

## World と Entity

```text
format = 1
id = "4650db24-07a1-46fd-afc2-d41a5b30db4d"
name = "Earth"

Physics3D:
    gravity = [0, -9.81, 0]

Environment:
    source = asset("sky")
    Fog:
        density = 0.008

Entity "Player":
    id = "player"
    Transform:
        position = [0, 1, 0]
    Health:
        points = 100

Entity "Camera":
    id = "camera"
    parent = "player"
    Camera:
```

- World の必須項目は `format`、`id`、`name`。<br>
  Entity も WorldComponent も 0 件でよい。新規 World の ID は UUID。
- ルート直下の `Entity` 以外のブロックが WorldComponent。<br>
  Entity 直下は EntityComponent。未知の型、ネスト、同型の繰り返しを保存できる。
- Entity ID は World 内で一意。親が後に現れてもよい。兄弟は記述順。<br>
  読み込み時に親優先の順に並べ、循環、親の欠落、ID 重複を拒否する。
- Transform は親基準。position、rotation、scale はそれぞれ 3 要素。<br>
  現行エンジンに合わせて回転は度数のオイラー角。既定値は位置と回転がゼロ、スケールが 1。
- 既存 Inspector には型ごとの最初のブロックの数値と真偽値を渡す。<br>
  同型の複数インスタンスを個別編集する UI は未実装。型を削除すると同型のブロックをすべて削除する。
- 現行の上限は 4096 Entity、階層の深さ 64、Transform 以外に 32 種類、<br>
  編集用の数値・真偽値は Entity ごとに 256 個。

## 文法

UTF-8、LF または CRLF、インデントはスペース 4 個。空行と文字列外の `#` 以降を無視する。<br>
保存時は整形し、コメントは保持しない。プロパティは `key = value` で同じブロック内のキー重複は禁止。<br>
ブロックには `Type:`、`Type "Label":` を使う。空ブロックも有効。<br>
空白を含む既存の型名は `"Mesh Renderer":` のように引用する。

値は数値、真偽値、二重引用符付き文字列、1 行の配列、`asset("id")`、`entity("id")`、`component("id", 1)`。<br>
参照はデータとして保持し、式を実行しない。<br>
文字列内の引用符とバックスラッシュはバックスラッシュでエスケープする。

## 実装範囲と拡張方針

`SceneData::world` と `SceneSession::World()` から読み込み元の WorldDocument を参照する。<br>
root.children が WorldComponent 一覧で、`Component("Physics3D")` のように取得できる。<br>
entities は再保存用の元データ。編集後の Entity は SceneSession::Objects() が管理する。<br>
再生用コピーは不変の定義を共有する。

設定の合成は `base.WithOverrides(local)` が元データを変えずに行う。<br>
子ブロックは型、ラベル、同名内の出現順で対応させ、配列は全体を置き換える。<br>
呼び出し側が参照元を用意する。アセット検索や自動ロードは未実装。

| 項目 | 今後の設計 |
|---|---|
| 物理・描画・経路探索 | World インスタンスごとに独立した実行状態を持つ。共有設定から生成する |
| Skybox、Fog | Environment のインライン設定または共有アセットを使う |
| LightMap、NavMesh | ベイク範囲と World を分離する。外部生成物を参照し、静的データは配布時の埋め込みも可能にする |
| 外部アセット | 元形式を保ち、永続 ID やインポート設定が必要なフォルダだけに .fmeta を作る |
| ローカル状態 | .flint/ 以下にキャッシュと個人設定を分け、Git 管理から外す |

この版が扱うのは定義の読み書きと既存の編集・再生経路への接続まで。<br>
WorldComponent の記述だけで物理やベイクが動作するわけではない。複数 World の同時シミュレーション、<br>
パッケージへの起動設定の自動収録、モバイル版でのプロジェクト解決は対象外。
