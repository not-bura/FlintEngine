# ブランチ運用とリリース手順

常設ブランチは開発用の `develop`（既定）と、動作確認済みの版を置く `main` の2本です。<br>
通常の PR は `develop` に向けます。どちらの履歴も強制 push で書き換えません。

## 作業を始める

誤字修正など影響の小さい変更は `develop` に直接コミットできます。<br>
機能追加や複数箇所に及ぶ修正は、独立してテストできる単位で短期ブランチを作ります。<br>
名前は `種類/機能領域/作業内容` とし、小文字の英数字とハイフンを使います。

| 種類 | 用途 | 例 |
| --- | --- | --- |
| feature | 機能追加 | `feature/renderer/render-graph` |
| fix | 不具合修正 | `fix/editor/docking` |
| refactor | 動作を変えない内部整理 | `refactor/core/memory-allocator` |
| experiment | 採用を判断するための試作 | `experiment/script/jit` |

```powershell
git switch develop
git pull --ff-only origin develop
git switch -c feature/renderer/render-graph
# 実装とテストを済ませ、変更をコミットしてから公開
git push -u origin feature/renderer/render-graph
```

## 作業を取り込む

1. PR に変更の目的、確認した構成と結果、未確認の範囲を書きます。
2. Windows CI の Debug と Release が通ったら、`develop` に **Squash and merge** します。<br>
   コミット名は既存の履歴に合わせて `feat: 描画パスの依存関係を追加` などとします。
3. PR がマージ済みで、その後に追加コミットがないことを確認して GitHub で作業ブランチを削除します。<br>
   手元では `develop` に戻り、`git pull --ff-only` と `git fetch --prune` で同期します。<br>
   squash 後は元のコミットが履歴に残らず、`git branch -d` が拒否することがあります。<br>
   強制削除の前に PR の最終コミットとローカルの先端が一致し、取り込み漏れがないことを確認します。

## リリースを確認する

[Windows CI](../.github/workflows/windows.yml) は両常設ブランチへの push と PR で Vulkan SDK を必要としないビルドと CTest を実行します。<br>
Editor、Player、SDK 依存のシェーダー出力は対象外です。<br>
リリース前には対象コミットを Windows で次のように確認します。

```powershell
./Setup.ps1 -Target Windows -Configuration Debug -Test
./Setup.ps1 -Target Windows -Configuration Release -Test
```

失敗した場合は修正後に再確認します。Android などに影響する場合は該当環境でも確認します。<br>
確認したコミットと公開するコミットが一致することを確かめます。

## main とタグを更新する

開発履歴を残すため、`develop` から `main` へは fast-forward または通常のマージを使います。<br>
タグはエンジン本体の版に合わせた `vX.Y.Z`、先行版は `vX.Y.Z-alpha.N` とします。<br>
公開済みタグは移動せず、修正版には新しい番号を割り当てます。

次は fast-forward できる場合の例です。版番号とハッシュは毎回置き換えます。

```powershell
git fetch origin --tags
$version = 'v0.1.0-alpha.1'
$tested = git rev-parse --verify '確認済みコミットのハッシュ^{commit}'
if (!$tested -or $tested -ne (git rev-parse origin/develop)) { throw '開発版の先端を再確認してください' }
git switch main
if ($LASTEXITCODE -or (git rev-parse HEAD) -ne (git rev-parse origin/main)) { throw 'main の同期が必要です' }
git merge --ff-only $tested
if ($LASTEXITCODE) { throw '分岐を確認してください' }
git tag -a $version -m "FlintEngine $version"
if ($LASTEXITCODE) { throw 'タグを確認してください' }
git push --atomic origin main "refs/tags/$version"
if (!$LASTEXITCODE) { git switch develop }
```

履歴が分岐した場合は通常のマージで統合し、結果を再テストしてからタグを付けます。<br>
配布開始後、必要に応じて次の短期ブランチを使います。

- `release/0.2.0` は `develop` から切り、リリース調整だけを行います。
- `hotfix/0.2.1` は `main` から切り、配布済みの版に対する緊急修正だけを行います。

どちらも確認後に通常のマージで `main` に取り込み、タグを付けます。<br>
その後 `main` を `develop` にマージし、修正が両方に入ったことを確認して短期ブランチを削除します。
