# 標準ライブラリの利用状況

初回移行で src、tests、tools の177ファイルを対象に145種類、計2,678件を移行した。<br>
うち Query.cpp の2件はコメント内の例。名前空間は先頭の名前で集計し、別名経由の呼び出しは含めない。

エンジンの型は Array、List、Span、UTF8String、UTF8StringView、Path を直接使う。<br>
標準ライブラリとの変換や共通関数には Domain/Std の該当ヘッダーを使う。<br>
ファイル操作の境界では Path::FromNative と Native() で変換する。

## 共通実装のリンク

パス、文字列、標準ライブラリとの変換、アロケーターの実装は [FlintCore](../cmake/FlintCore.cmake) にまとめる。<br>
FlintDomain と FlintScript はこの依存を利用側に伝える。<br>
単独のツールやプラットフォーム別のビルドで直接使う場合は FlintCore をリンクする。<br>
宣言は .h、通常の実装は .cpp に置く。<br>
テンプレートや定数式で利用側に公開する必要がある定義を分ける場合は、.h の末尾で対応する .hpp を読み込む。

## 文字列の独自実装

UTF8String は所有型、UTF8StringView は参照型。添字、範囲 for、Length() はコードポイント単位。<br>
ByteAt()、ByteLength()、size()、検索結果、substr の位置と長さはバイト単位。<br>
初回調査の件数は下の分類表に残している。

| 型 | 役割と操作 | 利用例 |
| --- | --- | --- |
| [UTF8String](../src/Domain/UTF8/UTF8String.h) | `List<UTF8Byte>` に所有し、長さに含めない終端 NUL を維持する。コピー、ムーブ、連結、追記、挿入、削除、置換、部分文字列、reserve、resize、swap、可変 data、c_str、入力イテレーターからの構築に対応 | Terminal の行編集、Compiler のバイナリ出力、TextFile の読み込み |
| [UTF8StringView](../src/Domain/UTF8/UTF8StringView.h) | ポインターとバイト数を保持する。定数式、範囲走査、辞書順比較、find、find_first_of、find_first_not_of、find_last_not_of、starts_with、ends_with、substr、remove_prefix、remove_suffix に対応 | LayoutParser の字句解析、Version の解析、ウィンドウタイトルの部分範囲 |
| [UTF8Text](../src/Domain/UTF8/UTF8Text.h) | UTF8String を受け取って文字コードを検証し、読み取り専用ビューを返す | シーン名、UI ラベル、パス変換 |

- [UTF8Char](../src/Domain/UTF8/UTF8Char.h) は Unicode スカラー値を1個保持する。GetSize() は UTF-8 に符号化したときのバイト数を返す。<br>
  「あいう」の [1] は「い」、ByteAt(1) は 0x81。添字アクセスは先頭から走査する。<br>
  文字の置換には Set()、バイトの追記には AppendByte() を使う。
- UTF8String の data() は UTF8Byte へのポインターを返す。<br>
  外部 API の char 配列には Bytes()、終端付き文字列には c_str() を使う。<br>
  UTF8StringView はリテラルも参照できるよう元のバイト列を保持し、添字と走査では UTF8Char を値で返す。
- UTF8String は埋め込み NUL や未検証のバイト列も保持する。<br>
  UTF-8 として保証する必要がある箇所では UTF8Text を構築する。
- 旧 UTF8String の非所有用途は UTF8StringView に移行した。<br>
  ビューの終端に NUL があるとは限らない。所有元の破棄・再確保後には使わず、編集後は取得し直す。
- 所有型の substr はコピー、ビューの substr は参照を返す。<br>
  文字列自身を参照するビューを挿入・置換する場合は変更前にコピーする。
- 標準文字列が必要な箇所でだけ NativeString と FromNativeString を使う。<br>
  ストリームと引用符処理は [Streams.h](../src/Domain/Std/Streams.h)、書式化は [Format.h](../src/Domain/Std/Format.h) にまとめた。<br>
  ハッシュと書式化では標準のビューを一時的に使う。wstring、wstring_view、u8string は今回の対象外。
- [TextPath.cpp](../tests/TextPath.cpp) で不正な UTF-8、埋め込み NUL、部分参照と自己編集、<br>
  所有権、標準文字列との往復、引用符と書式化を検証する。

## 配列と連続領域の独自実装

Array、List、[Span](../src/Domain/Collections/Span.hpp) は FlintEngine 名前空間で定義し、Domain/Collections.h から利用する。

| 型 | 対応する操作 | 主な利用箇所 |
| --- | --- | --- |
| `Array<T, N>` | 要素を列挙するコンストラクター、型推論、定数式、添字、at、data、size、begin/end、辞書順比較 | RenderGraph の定数式、Shortcuts の設定、ObjMesh のキー、JIT の bit_cast |
| `Span<T>` | ポインターと長さ、Pointer、Length、連続領域からの型推論、const への変換、添字、front/back、data、size、size_bytes、empty、begin/end、first、subspan（実行時オフセット、テンプレート引数） | SceneView の入出力、SceneViewport の部分範囲、Vulkan のバッファ転送 |
| `List<T>` | 個数、初期値、範囲、初期化リスト、コピー、ムーブ、比較、添字、at、front/back、data、size、empty、capacity、begin/end、逆順走査、reserve、resize、assign、clear、swap、push_back、emplace_back、pop_back、insert、erase、erase_if | SceneSession の枝の移動、Renderer2D の頂点追加、Docking のタブ削除、WorldTransforms の範囲検査 |

- `Array<T, N>` は正の固定長で、非公開の配列に要素を直接保持する。<br>
  例えば `Array<ui1, 3>{ 1, 2 }` の末尾は 0 になる。<br>
  算術型の要素数超過は定数式ではコンパイルエラーになり、実行時には `std::length_error` を送出する。<br>
  その他の型では引数の数をコンパイル時に制限する。
- `Array<T>` は実行時に長さを決め、以後は伸縮しない。
- `Span` は動的な長さを持つ非所有ビュー。元の領域の寿命と部分範囲の妥当性は呼び出し側が保証する。<br>
  元の List の再確保後はビューを作り直す。
- `List` は容量を原則2倍に拡張する。領域の確保には指定した Allocator を使い、<br>
  要素の構築・破棄と移動には標準の低水準関数とアルゴリズムを使う。<br>
  bool も1要素ずつ保持する。範囲挿入の入力は別の領域を前提にする。
- Vulkan のスワップチェーン画像は API の戻り値から範囲コピーする。<br>
  クリア色は Vulkan のフィールドに直接書き込む。

### アロケーターの選択

実装は [Infrastructure/Allocator](../src/Infrastructure/Allocator/) に集約する。<br>
コンテナは要素の構築・破棄と容量を管理し、アロケーターはバイト単位の領域を管理する。

| ヘッダー | 役割 |
| --- | --- |
| [Allocator.h](../src/Infrastructure/Allocator/Allocator.h) | アロケーターをまとめて使う場合の公開ヘッダー |
| [AllocatorTraits.h](../src/Infrastructure/Allocator/AllocatorTraits.h) | 型 A に応じて確保と解放を選択する。状態を持つ A は参照で受け取り、OSAllocator 用の特殊化は状態を持たない |
| [ArenaAllocator.h](../src/Infrastructure/Allocator/ArenaAllocator.h) | 呼び出し元のバッファから順番に確保し、Reset で全領域を再利用する |
| [OSAllocator.h](../src/Infrastructure/Allocator/OSAllocator.h) | 既定のアロケーター。通常の確保と拡張アラインメント付き確保を直接扱う。通常の確保も従来の Alloc(bytes) と Free(pointer) も FlintCore にリンクする。Alloc は確保失敗時に nullptr を返す |

独自の確保方法は Allocate と Free を持つ型を渡すか、AllocatorTraits を特殊化して実装する。<br>
サイズとアラインメントは Domain/Type.h の `::size` を使う。<br>
Allocate にはバイト数と 2 の累乗のアラインメントを渡す。失敗時は bad_alloc を送出する。<br>
Free には同じサイズとアラインメントを渡し、例外を送出しない。

```cpp
#include "Domain/Collections.h"
#include "Infrastructure/Allocator/ArenaAllocator.h"

FlintEngine::Array<ui4> _pixels(1024);
FlintEngine::List<ui4> _indices(128);
_indices.Add(3);

alignas(64) ui1 _buffer[4096]{};
FlintEngine::ArenaAllocator _arena(_buffer, sizeof(_buffer));
{
    FlintEngine::Array<ui4, FlintEngine::DYNAMIC_EXTENT, FlintEngine::ArenaAllocator> _scratch(256, _arena);
    FlintEngine::List<ui4, FlintEngine::ArenaAllocator> _visible(128, _arena);
    _visible.Add(7);
    auto _flags = FlintEngine::List<bool, FlintEngine::ArenaAllocator>::WithSize(128, _arena);
}
_arena.Reset();
```

- 既定は OSAllocator。List の丸括弧の単一整数引数は初期容量で、Count はゼロ。<br>
  WithSize は指定数の要素を値初期化する。波括弧は要素リストとして扱う。
- アロケーターとバッファは所有者より長く生存させる。List のコピー構築は確保元を引き継ぎ、<br>
  コピー代入は代入先の確保元を維持する。ムーブと swap では領域と確保元が一緒に移る。
- ArenaAllocator では要素のデストラクターは通常どおり実行される。<br>
  領域は再確保前の分も含めて Reset まで消費するため、初期容量を見積もっておく。<br>
  全所有者の破棄後に Reset する。容量不足時は bad_alloc を送出する。

## Core

`move` (149)、`bit_cast` (20)、`same_as` (9)、`is_convertible_v` (8)、`pair` (8)、<br>
`is_trivially_copyable_v` (7)、`numeric_limits` (7)、`is_standard_layout_v` (6)、<br>
`forward` (5)、`initializer_list` (5)、`is_constructible_v` (5)、`size_t` (5)、<br>
`is_default_constructible_v` (3)、`countr_zero` (2)、`swap` (2)、`bit_ceil` (1)、<br>
`convertible_to` (1)、`exchange` (1)、`is_constant_evaluated` (1)、`is_integral_v` (1)、`make_pair` (1)

## Containers

`vector` (254)、`span` (104)、`array` (62)、`map` (25)、`set` (11)、`erase` (8)、<br>
`erase_if` (8)、`deque` (4)、`unordered_map` (4)、`unordered_set` (1)

## Algorithm

`min` (76)、`max` (63)、`clamp` (38)、`ranges` (37)、`find` (10)、`sort` (7)、`size` (5)、`copy_n` (3)、<br>
`any_of` (2)、`max_element` (2)、`replace` (2)、`rotate` (2)、`stable_sort` (2)、`copy` (1)、<br>
`count_if` (1)、`end` (1)、`equal` (1)、`find_if` (1)、`iota` (1)、`nth_element` (1)、`upper_bound` (1)

## Math

`isfinite` (42)、`abs` (32)、`cos` (18)、`sin` (17)、`numbers` (10)、`floor` (8)、`hypot` (6)、`tan` (6)、<br>
`sqrt` (4)、`trunc` (4)、`atan2` (3)、`ceil` (3)、`fmod` (3)、`lerp` (2)、`exp2` (1)、`round` (1)

## Memory

`unique_ptr` (64)、`make_unique` (46)、`shared_ptr` (46)、<br>
`make_shared` (37)、`memcpy` (14)、`strlen` (3)、`memcmp` (1)、`weak_ptr` (1)

## Text

`string` (228)、`string_view` (141)、`to_string` (27)、`wstring` (21)、`wstring_view` (18)、`from_chars` (12)、<br>
`to_wstring` (8)、`snprintf` (7)、`from_chars_result` (2)、`stoi` (2)、`u8string` (2)、`printf` (1)、`strtof` (1)

## Format

`format` (25)

## Streams

`cout` (34)、`ios` (31)、`quoted` (25)、`cerr` (23)、`istringstream` (16)、`ifstream` (11)、`getline` (9)、<br>
`ofstream` (9)、`endl` (7)、`ostream` (6)、`istream` (5)、`istreambuf_iterator` (5)、`locale` (4)、<br>
`ostringstream` (4)、`streamoff` (4)、`setprecision` (2)、`flush` (1)、`ios_base` (1)、`wcin` (1)、`ws` (1)

## Filesystem

`filesystem` (99)

## Errors

`runtime_error` (219)、`invalid_argument` (64)、`exception` (35)、`errc` (14)、<br>
`logic_error` (7)、`error_code` (5)、`out_of_range` (4)、`source_location` (2)、`length_error` (1)

## Values

`optional` (34)、`function` (27)、`nullopt` (14)、`get` (10)、<br>
`get_if` (10)、`variant` (4)、`less` (3)、`monostate` (1)

## Time

`chrono` (37)、`micro` (4)、`nano` (4)、`milli` (1)

## Thread

`atomic` (6)、`memory_order_relaxed` (5)、`jthread` (3)、`lock_guard` (3)、<br>
`this_thread` (3)、`async` (1)、`condition_variable_any` (1)、`future` (1)、<br>
`future_status` (1)、`launch` (1)、`mutex` (1)、`stop_token` (1)、`unique_lock` (1)

## 名前空間ごとの利用項目

- `chrono` — duration, duration_cast, high_resolution_clock, milliseconds, seconds, steady_clock

- `numbers` — pi_v

- `ranges` — all_of, any_of, find, find_if, lower_bound, none_of, sort

- `this_thread` — sleep_for

- `filesystem` — absolute, canonical, copy, copy_file, copy_options, create_directories,<br>
  create_directory, directory_iterator, equivalent, exists, file_size, filesystem_error, is_directory,<br>
  is_regular_file, path, recursive_directory_iterator, remove, remove_all, rename, temp_directory_path
