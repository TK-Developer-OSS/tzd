# アノテーション: 関数のグループ名

[TzD ドキュメント](../README.md) › [アノテーション](README.md) › 関数のグループ名 ・ [English](../../annotations/function-names.md)

```c
// @tzd group=G1,G2
static void function(...) { ... }
```

## 目次

- [目的](#目的)
- [形](#形)
- [名前とは](#名前とは)
- [例: 複数の関数に 1 つのグループ名](#例-複数の関数に-1-つのグループ名)
- [グループ自身の名前をもらった関数](#グループ自身の名前をもらった関数)
- [関数から離れた場所に書く](#関数から離れた場所に書く)
- [バリエーション: 別名](#バリエーション-別名)
- [バリエーション: ヘッダの関数](#バリエーション-ヘッダの関数)
- [バリエーション: ライブラリの関数](#バリエーション-ライブラリの関数)
- [一意性](#一意性)
- [制約](#制約)
- [エラー](#エラー)

## 目的

`writer=` と `onetime=` の名簿に入るのは名前です。関数の識別子は、その関数が持つ名前の 1 つです。このアノテーションは、関数にさらに名前を付けます。それによって:

- 複数の関数を、1 つの名前で名簿に書けます(識別子 6 つの代わりに `cache-io`)。
- 同じ識別子を持つ 2 つの関数(別々のファイルの 2 つの `static void load(void)`)を、区別できる名前で、それぞれ名簿に書けます。
- 関数の名前を変えたり、関数を分けたりしても、名簿を変えずに済みます。

## 形

```
// @tzd group=G1[,G2,...]
```

関数の**定義**のすぐ前に書きます。キーは `group` だけで、関数に付ける名前です。

キー `group=` の意味は、どちらの場所でも同じです。その後ろにあるものが、書かれたグループに属します。変数の前では、変数が属するグループを書きます(名前 1 つ、`G`)。関数の前では、関数が属するグループを書きます(`G1,G2`)。それが、`writer=` や `onetime=` の名簿に書く名前です。

## 名前とは

- 名前は英字、数字、`_`、`-` です。`writer-01` は名前です。
- 名簿の項目 `G1` は、次のものを指します。`G1` という名前を付けられた関数すべて。そして、自身の識別子が `G1` である関数(そういう関数がプログラムにちょうど 1 つで、`G1` が付けられた名前でもある、ということがない場合)。
- 名前は id として管理します。実行時、関数は、付けられた id の集まりを持ちます。検査は、そのどれかがグループの名簿にあるかを尋ねます。名前の文字列を実行時に比較することはありません。

## 例: 複数の関数に 1 つのグループ名

```c
// @tzd group=filecache writer=cache-io
static struct page cached;

// @tzd group=cache-io
static void fill(struct page *p) { /* ... */ }

// @tzd group=cache-io
static void update(struct page *p) { /* ... */ }

static void scan(struct page *p) { /* 名前がない: 書き込みは止まる */ }
```

`fill` と `update` は `filecache` の書き手です。3 つ目の書き手を足すには、その関数にコメントを 1 つ書くだけです。変数のアノテーションは変わりません。

関数には、1 つのアノテーションで(`group=cache-io,journal`)、または複数のアノテーションで、複数の名前を付けられます。

テスト: `ok_name_group_on_function`、`trap_name_other_function`。

## グループ自身の名前をもらった関数

データのグループの名前を付けられた関数は、そのグループの書き手です。`writer=` の名簿は要りません。

```c
struct rec { char tag[4]; char rest[12]; };

// @tzd member=rec.tag group=rec-tail reach=end

// @tzd group=rec-tail
static void fill(struct rec *r)
{
    char *p = r->tag;
    for (int i = 0; i < 16; i++)
        p[i] = 'a';
}
```

`rec-tail` は、メンバのグループであり、`fill` の名前でもあります。テスト: `ok_name_group_direct`。

名前がどの関数にも付けられておらず、名簿もないグループには、持ち主がいません(`trap_reach_no_holder`)。

## 関数から離れた場所に書く

```c
// @tzd function=F group=G1[,G2,...]
```

そのままコンパイルするソースのための形です。`F` が定義されるより前ならどこに置いてもよく、普通は `-include` で渡すヘッダに書きます。そのユニットの関数 `F` に名前を付けます。

```c
// @tzd function=fill group=writer-01
// @tzd member=rec.tag group=g writer=writer-01 reach=end

#include <stdlib.h>
struct rec { char tag[4]; char rest[12]; };

static void fill(struct rec *r)         /* ソースにはアノテーションがない */
{
    char *p = r->tag;
    for (int i = 0; i < 16; i++)
        p[i] = 'a';
}
```

決まり:

- `F` は識別子(英字、数字、`_`)です。
- 1 つの `F` についての複数の `function=F` の行は、足し合わされます。
- `F` を定義しないユニットには影響しません。そのため、この行は、すべてのユニットが共有するヘッダに書けます。`F` を持つユニットそれぞれの `F` に名前が付きます。同じ名前の 2 つの関数の一方だけに名前を付けるには、そのユニットにだけこの行を渡します。

テスト: `ok_name_function_elsewhere`。

## バリエーション: 別名

関数の別名(alias)は、その関数のもう 1 つの名前です。

```c
// @tzd group=cfg writer=set_mode
static int mode;

void set_mode_impl(int m);
extern __typeof(set_mode_impl) set_mode __attribute__((alias("set_mode_impl")));

void set_mode_impl(int m) { mode = m; }
```

名簿は `set_mode` を指し、関数は `set_mode_impl` です。内部の名前と公開の名前を持つライブラリの関数(`__memcpy` と `memcpy`)は、こうして公開の名前で指せます。

制約: 関数の名前は、その本体が始まるときに決まります。名簿が指す別名は、関数を定義する**前に**宣言しなければなりません。あとで宣言するとコンパイルエラーで、代わりに関数の前に `// @tzd group=NAME` を書くように言われます(`err_name_alias_after`)。

テスト: `ok_name_alias`。

## バリエーション: ヘッダの関数

ヘッダで定義した `static inline` の関数は、それを取り込むユニットすべてでコンパイルされます。それは **1 つの関数**です。定義は 1 つ、場所(ファイルと行)も 1 つです。いくつのユニットにコピーがあっても、各ユニットが `#include` でヘッダのパスをどう書いていても同じです。名簿は、それを識別子で指せます。

2 つのファイルにある、同じ識別子の 2 つの違う関数は、2 つの関数です。その識別子はどちらも指しません。

ユニットが一度も使わないヘッダの関数は、そのユニットにコードも名前もありません。

## バリエーション: ライブラリの関数

C ライブラリの関数も、ほかの関数と同じように名前で指します。

- libd は `-ftzd-export-names` でビルドします。公開関数はどれも自身の識別子で指せるので、名簿に `onetime=memcpy,strlen` と書けます。
- libd の公開関数の下で働く関数は、その公開関数の名前をグループ名として持ちます。そのため `onetime=strcat` と書けば、`strcat` を組み立てている `strcpy` と `strlen` も、名簿に書かなくても働けます。
- 既定のモードでは、libc2d の検査つきの関数が両方の名前を持ちます。停止のメッセージに出ます: `by tzd_strcpy [its names: tzd_strcpy,strcpy]`。

ライブラリの関数は、ひとりでに書き手になることも、暗黙に呼び出し側の代理をすることもありません。[1 回の呼び出しの許可](onetime.md#ライブラリの関数) を参照。

## 一意性

名簿に書いた名前は、名簿を書いた人が考えているものを指していなければなりません。そのため:

1. 名簿の名前が、**2 つの関数の自身の識別子**であれば、エラーです。
2. 名前が、**関数に付けたグループ名であり、同時に、それを付けられていない関数の自身の識別子でもある**なら、エラーです。名簿がその関数まで指してしまうからです。

```c
// @tzd member=rec.tag group=g writer=fillers reach=end

// @tzd group=fillers
static char *open_tag(struct rec *r) { return r->tag; }

static void fillers(char *p) { /* ... */ }      /* エラー: これも "fillers" という名前 */
```

これは 3 回検査します。コンパイル時にユニットの中で、リンク時にユニットをまたいで(`bin/tzd` がプログラムを削除)、起動時にランタイムで。

```
tzd: the name load in a writer= or onetime= list is not unique: it is the name of more than one function, or a group name and the name of a function that was not given it.  Give the functions their own group names (// @tzd group=NAME on the function) and list those
```

直し方はいつも同じです。関数にそれぞれのグループ名を付け、それを名簿に書きます。関数がどのファイルにあるかに頼って回避してはいけません。

テスト: `err_name_group_and_function`。リンク: `tests/run_groups_link.sh`。

## 制約

- アノテーションは、プロトタイプの前ではなく、定義の前に置きます。
- どの名簿にも名前がなく、名前も付けられていない関数は、どのグループも持ちません。呼ぶこと、呼ばれること、読むことはできます。
- 関数に付けた名前は、コンパイルされたコードの一部です。変えるには、その関数を定義するユニットをコンパイルし直します。
- 1 つのユニットで、名前を付けられる関数の数には上限があります(4096)。

## エラー

| メッセージ | 原因 |
|---|---|
| `a @tzd annotation on a function is group=G1,G2: the group names of the function` | 関数の前に、ほかのキーがある |
| `a @tzd function= annotation is function=F group=G1,G2` | 形が崩れている |
| `G1: group names (letters, digits, _, -) separated by ,` | 名前が正しくない |
| `G1 is in a writer= or onetime= list and is an alias of function F, which is already defined: write // @tzd group=G1 before that function` | 定義のあとで宣言した別名 |
| `too many functions with group names in one unit` | |
| `the name G1 ... is not unique` | [一意性](#一意性) を参照 |
