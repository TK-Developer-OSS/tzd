# リファレンス: プラグマ

[TzD ドキュメント](../README.md) › リファレンス › プラグマ ・ [English](../../reference/pragmas.md)

## 目次

- [プラグマは何のためにあるか](#プラグマは何のためにあるか)
- [プラグマを書く場所](#プラグマを書く場所)
- [一覧](#一覧)
- [atomics](#atomics)
- [returns_twice](#returns_twice)
- [lazy_pointer](#lazy_pointer)
- [align_member](#align_member)
- [fnptr_holds](#fnptr_holds)
- [integer_in_pointer](#integer_in_pointer)
- [pointer_via_integer](#pointer_via_integer)
- [arg_block](#arg_block)
- [refuse_call](#refuse_call)
- [managed_override](#managed_override)
- [stack_reader](#stack_reader)
- [libd](#libd)
- [なくなったプラグマ](#なくなったプラグマ)

## プラグマは何のためにあるか

`#pragma tzd NAME ...` は、それを含むユニットについて、明示的で、あとから監査できる例外を 1 つ書くものです。既定は厳しいままです。例外が要るコードは、プラグマを書くまでコンパイルできないか、止まります。プラグマが検査を全体として切ることはありません。1 つのプラグマは、名前の付いた 1 つの決まりだけを変え、ほとんどはアクセスの検査そのものを残します。

プラグマは[アノテーション](../annotations/README.md)とは違います。アノテーションはコメントで、誰が書いてよいか、メンバがどこまで届くかを書きます。プラグマは指令で、コンパイラが 1 つの書き方をどう扱うかを調整します。

## プラグマを書く場所

- ソースファイルの中の、関係するコードより前。
- または、そのままコンパイルするソフトウェアでは、`-include` ですべてのユニットに渡す小さなヘッダ。bash、OpenSSL、OpenSSH、BusyBox、カーネルのビルドは、`tests/*/tzd-*.h` に置いています。そのファイルが、そのビルドがしている例外のすべてです。

プラグマは、その翻訳単位にかかります。形の崩れたプラグマはコンパイルエラーです。

## 一覧

| プラグマ | 変えること | 残る検査 |
|---|---|---|
| `atomics` | `_Atomic` のスカラを受け付ける | すべて |
| `returns_twice` | `returns_twice` 属性を受け付ける | すべて |
| `lazy_pointer TYPE.FIELD` | 名指ししたポインタのメンバを、別のバイトが入っている間に読むと、境界のないポインタになる | それを通したアクセスは止まる |
| `align_member TYPE.FIELD N` | メンバを N バイトに整列する | すべて |
| `fnptr_holds TYPE.FIELD T1 ...` | 関数ポインタのメンバが、列挙した型へのポインタも持てる | 読み戻すときに型を検査する |
| `integer_in_pointer` | 計算した整数をポインタ型にキャストしたものは、番地ではなく値 | それを通したアクセスは止まる |
| `pointer_via_integer` | 1 つの式の中のポインタ → 整数 → ポインタは、境界を保つ | 境界はこれまでどおり検査する |
| `arg_block` | 引数と環境の文字列を 1 つのオブジェクトにする | ブロック全体の境界 |
| `refuse_call F N` | F の呼び出しは起きず、N になる | — |
| `managed_override F ...` | システムヘッダが宣言している F を、プログラムが Managed C で定義する | すべて |
| `stack_reader F ...` | (カーネル)F は、実行中のタスクのスタックの語を、境界の外でもコピーから読める | 書くことはできない |
| `libd` | ユニットを libd の上でビルドする | すべて |

## atomics

```c
#pragma tzd atomics
```

これがなければ `_Atomic` はコンパイルエラーです。あれば、アトミックなスカラを受け付けます。

ポインタ: ポインタのスロットへのアトミックな load、store、exchange、compare-exchange は、境界の表を通ります。読み戻したポインタは、保存したときの境界を持ちます(`trap_atomic_ptr_bounds`)。ポインタのスロットへのアトミックな演算(`__atomic_fetch_add`)は拒否します(`err_atomic_ptr_fetch_add`)。

## returns_twice

```c
#pragma tzd returns_twice
```

`returns_twice` 属性(`setjmp` の類)を受け付けます。これがなければ、属性はコンパイルエラーです。黙って落とすことはしません。

## lazy_pointer

```c
#pragma tzd lazy_pointer REDIR.filename
```

`TYPE` は構造体・共用体のタグか typedef 名、`FIELD` はポインタのメンバです。

- 既定: ポインタとして保存されていないポインタのメンバを読むと、読み出しで止まります。
- プラグマがあるとき: 名指ししたメンバのそういう読み出しは、止まる代わりに**境界のない**ポインタになります。プログラムは、比較することも捨てることもできます。それを通したアクセスは止まります(`trap_lazy_pointer_use`、`trap_lazy_struct_member_use`)。

ポインタのメンバを先に読み、あとで別のフィールドを見て判断する共用体と、設定する前に読まれる構造体のメンバのためのものです。ほかの読み出しは厳しいままです。

## align_member

```c
#pragma tzd align_member SAVED_VAR.desired_setting 8
```

`TYPE` のメンバ `FIELD` を N バイト(2 のべき乗、最大 64)に整列します。メンバに `__attribute__((aligned(N)))` を付けたのと同じです。

ポインタを含むメモリのコピーを受け取るバイトのバッファのためのものです。コピーされたスロットが境界の記録を保つには、8 バイト境界に合っていなければなりません。これがなければ、戻したポインタには記録がなく、読み出しで止まります(`trap_align_member_missing`)。

制約: 構造体のレイアウトが変わります。その型を使うユニットは、すべてこのプラグマを見ていなければなりません。

## fnptr_holds

```c
#pragma tzd fnptr_holds KEYMAP_ENTRY.function KEYMAP_ENTRY char
```

`TYPE` の関数ポインタのメンバ `FIELD` は、列挙した型(構造体のタグ、typedef 名、`char`)へのポインタを、関数ポインタ型にキャストして持つこともできます。

- 列挙した型のデータのポインタを保存すると、境界と型を記録します。
- メンバを `T *` として読み戻すとき、型を検査します。別の型なら止まります(`trap_fnptr_holds_wrong_type`)。関数をデータとして読んでも止まります(`trap_fnptr_holds_function`)。
- 列挙していない型へのポインタの保存は、コンパイルエラーです(`err_fnptr_holds_unlisted`)。

## integer_in_pointer

```c
#pragma tzd integer_in_pointer
```

このユニットでは、計算した整数をオブジェクトのポインタ型へ明示的にキャストしたものは、ポインタ型のスロットで運ばれる整数であり、番地ではありません。保存、比較、キャストで戻すことができます。それを通したアクセスは止まります(`trap_integer_in_pointer`)。

データの最終的な置き場所が決まるまで、ポインタ型のメンバにオフセットを入れておき、あとで基点を足し戻すコードのためのものです。プラグマがなければ、そのキャストはコンパイルエラーです。

## pointer_via_integer

```c
#pragma tzd pointer_via_integer
```

このユニットでは、1 つの式の中で、1 つのポインタから作った整数(キャストし、普通の整数と `+ - & | ^` をして、キャストで戻す)から作り直したポインタは、そのポインタを動かしたものです。元のポインタの境界を保ち、アクセスはその境界と照合されます(`trap_ptr_int_roundtrip`)。

ポインタの整列と、ポインタの下位ビットに入れるタグのためのものです。

制約:

- 入るポインタはちょうど 1 つです。2 つのポインタを混ぜた式は拒否します。
- 変数を経由した整数は追いません。

## arg_block

```c
#pragma tzd arg_block
```

プログラム全体にかかります。カーネルは、引数の文字列と環境の文字列を、隙間なく並べてプログラムに渡します。既定では、文字列 1 つが 1 つのオブジェクトです。プラグマがあると、起動時の処理が、隣り合う文字列にその並び全体の境界を与えます。自分のタイトルを変えるためにこのブロックを上書きするプログラム(`setproctitle`)のためのものです。

これがなければ、同じ書き込みは `argv[0]` の末尾で止まります(`trap_arg_block_off`)。あっても、ブロックの末尾を越える書き込みは止まります(`trap_arg_block_end`)。ユーザープログラムだけです。

## refuse_call

```c
#pragma tzd refuse_call pthread_create 11
```

名指しした関数の呼び出しは起きません。引数は評価され、呼び出しは整数 N になります。

ランタイムが安全に提供できない機能のためのものです。この例は、スレッドの作成を `EAGAIN` で断ります。呼び出し側はこれを「これ以上スレッドを作れない」として扱います。

## managed_override

```c
#pragma tzd managed_override error error_at_line
```

名指しした libc の関数を、プログラム自身が Managed C で定義します(ホストのものを置き換える移植用のライブラリ)。その関数の宣言は、システムヘッダのものも含めて、すべて管理された呼び出し規約になり、呼び出し側と定義が一致します。`--host` のビルドだけです。

## stack_reader

```c
#pragma tzd stack_reader unwind_next_frame
```

カーネルモード。名指しした関数(スタックの巻き戻しの関数)の中では、境界の外のポインタを通した語の読み出しが、その語が実行中のタスクのカーネルスタックにあるときに限り、許されます。ランタイムは専用のコピーの番地を返すので、この方法でスタックに書くことはできません。

## libd

```c
#pragma tzd libd
```

ユニットを libd(`cc1tzd` でコンパイルした C ライブラリ)の上でビルドします。後ろにホストのライブラリはありません。`environ`、`stdin`、`optarg` などは、普通の Managed C のオブジェクトです。`bin/tzd --libd` が、すべてのユニットの先頭にこのプラグマを置きます。手では書きません。

## なくなったプラグマ

`#pragma tzd member_reach` と `#pragma tzd whole_member` は、アノテーション `// @tzd member=TYPE.FIELD group=G writer=... reach=LIMIT` に置き換えられました。使うと、そのことを伝えるコンパイルエラーになります。違いは、アノテーションは、誰がその reach を使ってよいかを書く点です。[メンバの reach](../annotations/member-reach.md) を参照。
