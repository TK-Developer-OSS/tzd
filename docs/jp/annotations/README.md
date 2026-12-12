# アノテーション: 共通の決まり

[TzD ドキュメント](../README.md) › アノテーション ・ [English](../../annotations/README.md)

## 目次

- [アノテーションとは](#アノテーションとは)
- [パターン](#パターン)
- [書式](#書式)
- [置く場所](#置く場所)
- [対象を名指しするアノテーション](#対象を名指しするアノテーション)
- [名前](#名前)
- [1 つのグループに 1 つの名簿](#1-つのグループに-1-つの名簿)
- [誰がグループを持つか](#誰がグループを持つか)
- [決まりはいつ検査されるか](#決まりはいつ検査されるか)
- [すべてのアノテーションに共通のエラー](#すべてのアノテーションに共通のエラー)
- [実装していないもの](#実装していないもの)

## アノテーションとは

アノテーションは、`@tzd` で始まるコメントです。

```c
// @tzd group=filecache writer=cache_fill onetime=memcpy
static struct page cached;
```

C のソースは、あるメモリに誰が書いてよいかを記録しません。関数がわざと構造体のメンバを越えることも記録しません。コンパイラも推測できません。アノテーションがそれを書き、コンパイラとランタイムがそれを守らせます。

アノテーションはコメントなので、ほかのコンパイラからは普通の C に見えます。同じソースが GCC でも TzD でもビルドできます。

アノテーションは検査を**足します**。例外は 1 つで、`reach=` は、名指しした関数が、書かれた上限までメンバを越えることを許します([メンバの reach](member-reach.md))。

## パターン

| パターン | 形 | ページ |
|---|---|---|
| 書き込みグループ | 変数の前に `// @tzd group=G writer=G1,G2` | [group-writer.md](group-writer.md) |
| 関数のグループ名 | 関数の前に `// @tzd group=G1,G2` | [function-names.md](function-names.md) |
| 1 回の呼び出しの許可 | グループのアノテーションの中の `onetime=G3,G4` | [onetime.md](onetime.md) |
| メンバの reach | 構造体のメンバの前に `// @tzd group=G reach=LIMIT` | [member-reach.md](member-reach.md) |
| カーネルのメモリ | `// @tzd memory=NAME group=G`(カーネルモード) | [kernel-memory.md](kernel-memory.md) |
| 探索が止まる場所の明示 | `// @tzd kept=TYPE.FIELD group=G`(カーネルモード) | [kept.md](kept.md) |
| 名簿を持つユニット | `// @tzd unit=groups`(カーネルモード) | [unit-groups.md](unit-groups.md) |

## 書式

```
// @tzd key=value key=value ...
/* @tzd key=value key=value ... */
```

- 行コメントでもブロックコメントでもかまいません。`@tzd` がコメントの最初の語で、そのあとに空白が続きます。
- 残りは、空白で区切った `key=value` の語です。
- キーは英字、数字、`_`。値は次の空白までです。**値の中に空白は書けません**。名簿のコンマのあとにも書けません。
- 1 つのアノテーションに、同じキーは 1 回だけです。

```c
// @tzd group=cfg writer=load,save        正しい
// @tzd group=cfg writer=load, save       エラー: "save" がキーと見なされる
// @tzd group = cfg                       エラー: 形が崩れている
// @tzd                                   エラー: 空
```

`@tzd` で始まらないコメントは、あとのほうにその語が出てきても、普通のコメントです(`ok_annot_plain_comments`)。

## 置く場所

アノテーションは、**すぐあとに**続く宣言にかかります。コメントの終わりと、プログラムの次のトークンの間に置けるのは、空白だけです。プリプロセッサの指令も、ほかの文字も置けません。

```c
// @tzd group=g writer=f
static int v;              /* v にかかる */
```

```c
// @tzd group=g writer=f
#define N 4                /* 間に指令がある */
static int v[N];           /* エラー: アノテーションがどこにもかからない */
```

決まり:

- 1 つの宣言の前に、複数のアノテーションを、それぞれ別のコメントで置けます。
- アノテーションは、その宣言が宣言する最初の変数にかかります。アノテーションを付ける宣言では、変数を 1 つだけ宣言してください。`static int a, b;` では、グループに入るのは `a` だけです。
- プリプロセッサの指令の中(たとえばマクロの本体)のアノテーションはエラーです。
- どの宣言にもかからなかったアノテーションは、ユニットの終わりでエラーになります。黙って無視されるものはありません。

アノテーションを前に置けるもの:

| 何の前か | 使えるキー |
|---|---|
| 変数の定義 | `group`、`writer`、`onetime` |
| 構造体・共用体のメンバ | `group`、`writer`、`onetime`、`reach` |
| 関数の定義 | `group`(関数に付ける名前) |

## 対象を名指しするアノテーション

そのままコンパイルするソフトウェアには、ソースにコメントを足せません。そのために、どのパターンにも、対象を名指しする形があります。対象が使われるより前ならどこに置いてもよく、普通は、`-include` ですべてのユニットに渡すヘッダに書きます。

| 形 | 何の代わりか |
|---|---|
| `// @tzd variable=NAME group=G ...` | 変数 `NAME` の前のアノテーション |
| `// @tzd member=TYPE.FIELD group=G ... reach=LIMIT` | `TYPE` のメンバ `FIELD` の前のアノテーション |
| `// @tzd function=F group=G1,G2` | 関数 `F` の前のアノテーション |
| `// @tzd memory=...`、`// @tzd kept=...`、`// @tzd unit=groups` | カーネルモード。その場に書く形はない |

これらは、置かれた場所で効き、あとに続く宣言にはかかりません。置く場所の決まりは当てはまりません。意味は、その場に書く形と同じです。

## 名前

`group=`、`writer=`、`onetime=` に入るのは**名前**です。どれも同じ種類のグループ名で、名前の空間は 1 つです。

このドキュメントで使う文字は、どのページでも、コンパイラのメッセージでも同じです。

| 文字 | 指すもの |
|---|---|
| `G`、`G1`、`G2`、… | グループ名。どこに書かれていても同じです。数字のない `G` は、データが属するグループ(変数やメンバの前の `group=G`。`variable=`、`member=`、`memory=`、`kept=` と並べる `group=G`)。`G1`、`G2` は `writer=` の名簿に書く関数のグループ、`G3`、`G4` は `onetime=` の名簿に書く関数のグループ。関数の前の `group=G1,G2` は、関数をそのグループに入れる |
| `F` | 関数の識別子(`function=F`) |
| `NAME` | 変数の識別子(`variable=NAME`)、または、ランタイムがそのメモリを何として知っているか(`memory=NAME`) |
| `TYPE`、`FIELD`、`FIRST..LAST` | 構造体の型と、そのメンバ(`member=TYPE.FIELD`、`kept=TYPE.FIELD`、`reach=through:FIELD`、`fields=TYPE.FIRST..LAST`) |
| `CACHE` | スラブキャッシュの名前(`memory=slab:CACHE`) |
| `LIMIT` | reach の上限(`reach=LIMIT`) |

どれも同じ種類のグループ名で、数字は 1 行の中で区別するためだけのものです。データのグループの名前 `G` を付けられた関数は、そのグループの書き手です。

- 名前は英字、数字、`_`、`-` です。
- 名前はプログラム全体で一意です。
- 関数には自身の名前(識別子)があります。さらに名前を付けることもできます([関数のグループ名](function-names.md))。そのとき名簿は、その名前を付けられた関数すべてを指します。
- 名簿にファイル名やパスは入りません。同じ識別子を持つ 2 つの関数を、1 つの名前で両方指すことはできません。別々のグループ名を付けます。
- 実行時に名前の文字列を比較することはありません。名前は id です。文字列はメッセージにだけ使います。

関数の自身の名前が名簿で使えるのは、それがプログラムの中で一意だからであり、一意である間だけです。

## 1 つのグループに 1 つの名簿

グループは、プログラム全体で、`writer=` の名簿を 1 つ、`onetime=` の名簿を 1 つ持ちます。

- 名簿を書いた最初のアノテーションが、そのグループの名簿を宣言します。
- 同じグループのあとのアノテーションは、ユニットのどこにあっても、**同じ名簿**を書くか、**名簿を省いて**共有します。
- ユニットの中で違う名簿を書くと、コンパイルエラーです。ユニットをまたぐ場合は、リンクのときに名簿を比べ(食い違えば出力を削除)、起動時にもう一度比べます。
- 名簿がなく、名前がどの関数にも付けられていないグループには、持ち主がいません。誰もそのメモリに書けず、その reach も使えません。

```c
// @tzd group=cfg writer=load onetime=memset
static int cfg_gen;

// @tzd group=cfg                       /* writer=load onetime=memset を共有 */
static struct rec cfg;

// @tzd group=cfg writer=load,save      /* エラー: このグループは writer=load で宣言された */
static int other;
```

## 誰がグループを持つか

関数がグループ G を**持つ**のは、次のときです。

1. G の `writer=` の名簿に(自身の名前で、または付けられたグループ名で)名前がある。または、G という名前そのものを付けられている。
2. G の `onetime=` の名簿に名前があり、**かつ**、G を持つ関数からの呼び出しの中で動いている。

実行時の検査が尋ねるのは、持っているかどうかだけです。ポインタは許可ではありません。グループのメモリへのポインタを関数に渡しても、その関数が書けるようにはなりません。

どの関数も、ひとりでに呼び出し側の代理をすることはありません。書き手が呼んだ `memcpy` は書き手ではありません。書き手がグループのメモリに対して使うなら、`onetime=` に書きます。

## 決まりはいつ検査されるか

| いつ | 何を |
|---|---|
| コンパイル時 | アノテーションの書式と置く場所。ユニットの中で食い違う名簿。グループを持たない関数の中の、グループの変数を名指しした書き込み。構造体を越える reach |
| リンク時(`bin/tzd`) | ユニットをまたいで、1 つのグループに 1 つの名簿。名前がプログラムの中で一意。名前のない関数の探索(`bin/tzd-flow`) |
| 起動時 | リンク時の検査を、ランタイムの中でもう一度 |
| 実行時 | グループのメモリへの書き込みすべて。reach のあるメンバを越えるアクセスすべて |

決めるのは実行時の検査です。その前の検査は、間違いを早く見つけるためのものです。

## すべてのアノテーションに共通のエラー

| メッセージ | 原因 |
|---|---|
| `malformed @tzd annotation: write key=value words` | `=` のない語、空の値、余計な文字 |
| `empty @tzd annotation` | `// @tzd` だけで何もない |
| `too many keys in one @tzd annotation` | |
| `@tzd annotation inside a preprocessor directive` | コメントが `#` の行か、その継続行にある |
| `a @tzd annotation applies to a variable definition or a function here` | 次の宣言が別のものである。または、間に何かある |
| `unknown or repeated key K in a @tzd annotation on a variable` | その対象が取らないキー。または同じキーが 2 回 |
| `writer= and onetime= need group=` | グループのない名簿 |
| `group name G: letters, digits, _ and -` | ほかの文字を含む名前 |
| `group G was declared with writer=... onetime=...: a later annotation of the group gives the same lists or leaves them out` | ユニットの中で、1 つのグループに違う名簿が 2 つ |
| `too many groups in one unit` | コンパイラの固定の表が一杯 |

テスト: `err_annot_gap`、`err_annot_nothing`、`err_annot_unknown_key`、`err_annot_member_key`、`err_group_writers_differ`。

## 実装していないもの

- **型つきの void ポインタ**(`void *` の宣言に `// @tzd type=array,struct_a`。ポインタの各段の役割)は、設計済みで、実装していません。
- **ユーザープログラムのヒープのオブジェクトのグループ**は、実装していません。カーネルモードでは、スラブのオブジェクトとページがグループに属せます([カーネルのメモリ](kernel-memory.md))。
- **`-ftzd-mpx` での `onetime=`** は使えません。
