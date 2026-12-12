# リファレンス: コンパイル時の違い

[TzD ドキュメント](../README.md) › リファレンス › コンパイル時の違い ・ [English](../../reference/compile-errors.md)

GCC が通し、TzD が拒否する C の一覧です。項目ごとに理由を書きます。どれも、検査をするのに必要なことをコードが言っておらず、TzD は推測しない、という場合です。

## 目次

- [決まり](#決まり)
- [実アドレス](#実アドレス)
- [宣言](#宣言)
- [初期化子](#初期化子)
- [属性](#属性)
- [アトミックとスレッドローカル](#アトミックとスレッドローカル)
- [関数ポインタ](#関数ポインタ)
- [共用体](#共用体)
- [ホストとの境界](#ホストとの境界)
- [書き込みグループとアノテーション](#書き込みグループとアノテーション)
- [組み込み関数](#組み込み関数)
- [妥協の場所を示す警告](#妥協の場所を示す警告)

## 決まり

安全は互換性より上です。あいまいなコードはコンパイルエラーであり、コードを変えるか、明示的に書く(アノテーションかプラグマ)ことで直します。検査を弱めて直すことはありません。TzD が検査できない書き方を、黙って落とすこともありません。

## 実アドレス

| ソース | エラー | 出口 |
|---|---|---|
| `(T *) 0x1000`、`(T *) n` | 整数から作ったオブジェクトのポインタは実アドレス | カーネルモード。または値が番兵である。または、そもそも番地でないなら `#pragma tzd integer_in_pointer` |
| `(T *) ((long) p & ~15)` | 整数から作り直したポインタ | `#pragma tzd pointer_via_integer` |

[変換](conversions.md#整数からポインタ) を参照。テスト: `err_real_addr_const`、`err_real_addr_roundtrip`、`err_int_to_ptr_var`、`err_int_to_ptr_const_big`。

## 宣言

| ソース | エラー | 理由 |
|---|---|---|
| 宣言のない関数の呼び出し | 常にエラー | 推測した `int f()` のインターフェースでは、ポインタの引数と戻り値に境界が渡らない(`err_implicit_decl`) |
| ユニットの中で**定義した** weak のオブジェクト | 拒否 | リンクで別の大きさの strong の定義が選ばれることがあるのに、ここで作ったポインタはこの定義の大きさを持つ(`err_weak_object`) |
| `extern T x[];` をポインタとして使う | 大きさが要る | 定義するユニットが大きさを公開する。定義がなければリンクエラー |

## 初期化子

GCC はこれらに警告を出し、オブジェクトの外に書くか、余りを捨てます。TzD は拒否します。

| ソース | テスト |
|---|---|
| 要素より多い初期化子: `int a[2] = { 1, 2, 3 };` | `err_init_excess`、`err_init_excess_elided` |
| 構造体のメンバより多い初期化子 | `err_init_struct_excess` |
| 配列の外を指す指示付きの添字: `int a[2] = { [5] = 1 };` | `err_init_index` |
| 存在しないメンバの指示子 | `err_init_unknown_field` |
| 入れ子の初期化子のあとの、オブジェクトを出てしまう位置指定の初期化子 | `err_init_pos_after_nested` |

C99 の指示付き初期化子と複合リテラルは使えます。

## 属性

ヒントや診断のための属性は受け付け、検査には影響しません。レイアウトや動作を変える属性は、実装するか拒否するかのどちらかで、黙って落とすことはありません。

| 属性 | 決まり | テスト |
|---|---|---|
| ポインタを持ち、大きさが 8 の倍数でない `packed` の構造体の配列 | エラー: 次の要素のポインタのスロットがずれる | `err_attr_packed_align` |
| ポインタのメンバを 8 バイト境界からずらす `packed`(配列でない) | 今はコンパイルでき、スロットを使ったときに実行時に止まる。コンパイル時に拒否する予定(`err_attr_packed_ptr`、`err_attr_packed_nested` が、失敗が分かっている 2 つのテスト) | `trap_packed_slot` |
| 普通の変数に付けた `packed` | エラー(GCC は無視する) | `err_attr_packed_scalar` |
| ポインタのない構造体、またはポインタが 8 バイト境界に合ったままの構造体の `packed` | 受け付ける。GCC のレイアウト | `ok_packed_slot_align` |
| 静的変数に付けた `cleanup` | エラー | `err_cleanup_static` |
| `returns_twice` | `#pragma tzd returns_twice` がなければエラー | `err_returns_twice` |
| libd のユニットの、引数つきのコンストラクタ | エラー | `err_attr_ctor_args` |

## アトミックとスレッドローカル

| ソース | 決まり | テスト |
|---|---|---|
| `_Atomic` | `#pragma tzd atomics` がなければエラー。あれば、アトミックなスカラを受け付ける | `err_atomic` |
| ポインタへのアトミックな fetch-and-add | エラー | `err_atomic_ptr_fetch_add` |
| ヌルでないポインタで初期化したスレッドローカルのオブジェクト | エラー: スレッドごとに TLS のイメージのコピーができるが、起動時に登録した境界は 1 つの番地のもの | `err_tls_ptr_init` |

ポインタへのアトミックな compare-and-swap は、境界を保ち、検査します(`trap_atomic_ptr_bounds`)。

## 関数ポインタ

| ソース | 決まり |
|---|---|
| 関数を、ポインタのインターフェースが違う関数ポインタ型へキャスト | コンパイラがサンクを生成する。できない場合(関数ポインタの変数、可変引数の関数)はエラー |
| 汎用の `void (*)(void)` を、登録なしに、管理されたポインタの引数を持つ型へキャスト | エラー(`err_fnptr_arity_mptr`) |
| 関数ポインタのメンバにデータのポインタを保存 | エラー。メンバが `#pragma tzd fnptr_holds` で名指しされていれば可。その場合も、列挙した型だけ(`err_fnptr_holds_unlisted`) |

## 共用体

- ポインタを含む共用体の型へのキャストは拒否します(`err_union_cast_ptr`)。その値には境界の記録が要りますが、キャストでは作れません。

## ホストとの境界

`--host` のとき:

- ポインタを返すホストの関数で、コンパイラの表に規則がないものはエラーです。TzD がコンパイルしていないコードから来るポインタに、既定の境界はありません。
- 長さの分からないホストのポインタは、どこに現れてもエラーです。システムヘッダのインラインの本体の中でも同じです。

`--libd` では、これらのエラーはありません。外側がないからです。

## 書き込みグループとアノテーション

| ソース | エラー | テスト |
|---|---|---|
| グループの変数を名指しして書く文が、グループに名前のない関数の中にある | `F writes V of group G, but the group does not name it` | `err_group_direct_write` |
| 同じグループの 2 つ目のアノテーションで、名簿が違う | `group G was declared with writer=... onetime=...` | `err_group_writers_differ` |
| アノテーションと宣言の間に何かある。または、かかる宣言がない | エラー | `err_annot_gap`、`err_annot_nothing` |
| 知らないキー | `unknown or repeated key` | `err_annot_unknown_key` |
| `group=` のない `reach=` | エラー | `err_reach_no_group` |
| 構造体の末尾を越える固定の reach | エラー | `err_reach_past_struct` |
| 古い `#pragma tzd member_reach`・`whole_member` | エラー: アノテーションで書く | `err_member_reach_pragma_gone` |

アノテーションのエラーの全部: [アノテーション: 共通の決まり](../annotations/README.md#すべてのアノテーションに共通のエラー)。

## 組み込み関数

- `__builtin_prefetch` はオペランドを評価しません。副作用のあるオペランドは拒否します(`err_prefetch_side_effect`)。
- `__builtin_memcpy` などのメモリの組み込み関数は、検査つきのライブラリ関数です(`trap_builtin_memcpy`)。
- `__builtin_offsetof` は GCC と同じです。

## 妥協の場所を示す警告

reach を付けたメンバの番地を、グループを持つ関数の中で作ると、コンパイラはそこで警告を出します。

```
t.c:15:39: warning: tzd: compromise: the address of member 'tag' reaches past the member by annotation (a fixed extent in its struct)
```

エラーではありません。プログラムがメンバ自身の境界より広く許されている場所を、すべてビルドのログに残すためのものです。
