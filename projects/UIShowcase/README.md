# UI Showcase

Windows 版 Editor の **File → Open Project...** から [UIShowcase.flint](UIShowcase.flint) を開くと、Preview タブに UI が表示されます。再生操作は不要です。リポジトリのルートから起動する場合は次を実行します。

```powershell
./projects/UIShowcase/Preview.ps1
```

ビルド済みの Debug 版を優先し、なければ Release 版を使います。別のビルドを使う場合は `editor.exe projects/UIShowcase/UIShowcase.flint` を実行してください。

- [Main.fview](Main.fview) で要素と並び順を、[Gallery.fstyle](Gallery.fstyle) で色・寸法・角丸・影を編集します。F5 で再読み込みできます。
- 上段で影なし、浅い影、深い影を比較できます。中段のボタンは Play 中にクリックすると選択色が切り替わります。停止中と一時停止中は表示のみです。Disabled は反応しません。下段の進捗は `#fill` の幅で指定しています。
- `box-shadow: -2px 4px 8px #14274740;` は左に 2 px、下に 4 px 移動し、輪郭から 8 px かけて透明になる影です。色は #RRGGBB または #RRGGBBAA で指定します。ぼかしは 0 以上の整数 px です。0px ならくっきりした影になります。
- ビューにも `@ box-shadow 0px 4px 8px #00000040` と書けます。`none` でスタイルシートの影を解除できます。影は配置とクリック範囲を変えません。
- プレビューのボタンは状態確認用です。保存や公開などの処理は実行しません。
