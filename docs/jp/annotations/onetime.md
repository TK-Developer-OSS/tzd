# アノテーション: 1 回の呼び出しの許可

[TzD ドキュメント](../README.md) › [アノテーション](README.md) › 1 回の呼び出しの許可 ・ [English](../../annotations/onetime.md)

```c
// @tzd group=G writer=N1 onetime=M1,M2
```

## 目次

- [目的](#目的)
- [形](#形)
- [決まり](#決まり)
- [例](#例)
- [バリエーション: 段ごとに書く](#バリエーション-段ごとに書く)
- [バリエーション: 間に名前のない関数がある](#バリエーション-間に名前のない関数がある)
- [バリエーション: 別の関数から呼ばれた](#バリエーション-別の関数から呼ばれた)
- [バリエーション: コールバック](#バリエーション-コールバック)
- [ライブラリの関数](#ライブラリの関数)
- [バリエーション: メンバの reach での onetime](#バリエーション-メンバの-reach-での-onetime)
- [writer か onetime か](#writer-か-onetime-か)
- [呼び出し側をどう知るか](#呼び出し側をどう知るか)
- [制約](#制約)
- [エラーと停止](#エラーと停止)

## 目的

汎用の関数(`memcpy`、`strlen`、書式の関数、解放する関数)は、何かの正規の書き手ではありません。しかし、書き手は、自分の仕事のためにそれらを呼びます。それらを書き手として名簿に書くと、プログラムの中で `memcpy` を呼ぶすべての関数が、それを通してグループのメモリに書けるようになり、グループは何も止めなくなります。

`onetime=` は、そういう関数に、**グループを持つ関数がした呼び出しの間だけ**グループを与え、呼び出しが戻ると取り上げます。

## 形

`onetime=M1,M2,...` は、グループのアノテーションのキーで、`writer=` の隣に書きます。

```
// @tzd group=G writer=N1,... onetime=M1,...                     (変数の前)
// @tzd group=G writer=N1,... onetime=M1,... reach=LIMIT         (メンバの前)
// @tzd variable=NAME group=G writer=... onetime=...             (名前で)
// @tzd member=TYPE.FIELD group=G writer=... onetime=... reach=LIMIT  (名前で)
// @tzd memory=NAME group=G writer=... onetime=...               (カーネルモード)
```

値は、`writer=` の値と同じく[名前](README.md#名前)です。writer の名簿と同じく、グループは、プログラム全体で `onetime=` の名簿を 1 つ持ちます。

## 決まり

`onetime=` に名前がある関数は、**グループを持つ関数からの呼び出しの中で動いている間**、グループを持ちます。グループを持つ関数とは、書き手、または、それ自身がそういう呼び出しの中にいる別の `onetime` の関数です。

- 許可は、**その呼び出し**と**その関数**のものです。
- その関数が呼ぶ関数には、それぞれの項目が要ります。呼び出しの連なりが深くなるたびに、その段を書きます。
- 間に名前のない関数があると、連なりはそこで切れます。
- 呼び出しが戻ると、何も残りません。関数は、許可をあとのために取っておけません。ほかからの呼び出しには、許可がありません。
- ポインタは許可ではありません。グループのメモリへのポインタを一度受け取ったことは、役に立ちません。

## 例

```c
#include <stdlib.h>
#include <string.h>

struct rec { char tag[4]; char rest[12]; };

// @tzd member=rec.tag group=g writer=fill onetime=memset reach=end

static void fill(struct rec *r)
{
    memset(r->tag, 'a', 16);        /* memset は fill のために働く: 可 */
}

int main(void)
{
    struct rec *r = malloc(sizeof *r);
    fill(r);
    return r->rest[11] == 'a' ? 0 : 1;
}
```

`onetime=memset` がなければ、同じプログラムは `memset` の中で止まります。`memset` もほかと同じ関数であり、グループに名前がないからです(`trap_onetime_library_not_listed`)。

テスト: `ok_onetime_library`。

## バリエーション: 段ごとに書く

許可が届くのは、名前を書いた関数までです。その関数が呼ぶものも、書かなければなりません。

```c
// @tzd member=rec.tag group=g writer=fill onetime=put reach=end

static void deeper(char *p, int n)
{
    for (int i = 0; i < n; i++)
        p[i] = 'a';                 /* 止まる: deeper に名前がない */
}
static void put(char *p, int n) { deeper(p, n); }
static void fill(struct rec *r) { put(r->tag, 16); }
```

```
tzd: access past a member with a declared reach by deeper, which is not named by group g (g: writer=fill onetime=put)
```

`onetime=put,deeper` なら動きます。メモリに触れる段は、すべて書きます。名簿は、誰が、誰のために、グループのメモリに対して働くかの、完全な記述です。これは意図したものです。名簿の関数が呼ぶものすべてに広がる許可は、監査できません。

テスト: `trap_onetime_depth`、`ok_onetime_depth_listed`。

## バリエーション: 間に名前のない関数がある

```c
// @tzd member=rec.tag group=g writer=fill onetime=put reach=end

static void put(char *p, int n) { /* p[0..n) に書く */ }
static void plain(char *p) { put(p, 16); }      /* 名前がない */
static void fill(struct rec *r) { plain(r->tag); }
```

`put` は名簿にありますが、呼んだのは、グループを持たない `plain` です。`put` は止まります。`plain` も名簿に書くか、`fill` が自分で `put` を呼ぶかです。

テスト: `trap_onetime_through_plain`。

## バリエーション: 別の関数から呼ばれた

```c
static char *kept;

static void fill(struct rec *r) { kept = r->tag; put(r->tag, 16); }   /* 可 */
static void other(void)         { put(kept, 16); }                    /* 止まる */
```

同じ関数、同じポインタ、同じメモリです。2 つ目の呼び出しをしたのは、何も持たない `other` なので、その中の `put` には許可がありません。

テスト: `trap_onetime_other_caller`。

## バリエーション: コールバック

プログラムを呼び戻すライブラリの関数が 1 段、コールバックが次の段です。

```c
// @tzd member=rec.keys group=g writer=sort_them onetime=qsort,cmp reach=end

static int cmp(const void *a, const void *b)
{
    return *(const int *) a - *(const int *) b;
}
static void sort_them(struct rec *r) { qsort(r->keys, 8, sizeof(int), cmp); }
```

`sort_them` がグループを持ち、`qsort`(名簿にある)を呼び、それが `cmp`(名簿にある)を呼びます。

誰が呼んだかは、共有の 1 か所にではなく、**呼び出しごとに**記録します。そのため、コールバックが戻ると、それを呼んだ関数は、また*自分の*呼び出し側のために働いています。

- グループを持たない関数が呼んだ `qsort` には、許可がありません。それ自身が書き手である比較関数を呼んだあとでも同じです(`trap_onetime_callback_caller`)。

テスト: `ok_onetime_callback`。

## ライブラリの関数

どのライブラリの関数も、ひとりでに呼び出し側の代理をすることはありません。`memcpy`、`strlen`、`printf` が通るのは、グループが名簿に書いたときだけです。

- libd では、公開関数は識別子で指せます。公開関数の下で働く関数は、その公開関数の名前を持ちます。`onetime=strcat` は、`strcat` の中の `strcpy` と `strlen` にも効きます。名簿の 1 つの名前が 1 段より多くに効くのは、ここだけです。効くのは、その公開関数の、ライブラリ自身の内部だけです。
- 停止のメッセージに、拒否された関数、そこまでの呼び出しの連なり、その関数の名前、グループの名簿が出ます。足りない項目はメッセージから読み取れます。

```
tzd: write to memory of group filecache by tzd_strcpy [its names: tzd_strcpy,strcpy], which is not named by group filecache (filecache: writer=cache_fill)
```

ここでは、`cache_fill` が書き手で、`strcpy` を呼んでいます。直し方は `onetime=strcpy` です。

## バリエーション: メンバの reach での onetime

`onetime=` は、[メンバの reach](member-reach.md) でも同じように働きます。`onetime` の関数は、グループを持つ関数のために働いている間、上限までメンバを越えられます。このページの例の多くがその形です。「このメンバから末尾まで」のクリアやコピーは、たいてい `memset` や `memcpy` でするからです。

## writer か onetime か

| 関数を書く場所 | どういうとき |
|---|---|
| `writer=` | そのメモリの正規の書き手である。データを持つモジュールに属し、動いているときはいつでも書いてよい |
| `onetime=` | 渡されたものに対して働く汎用の道具である。文字列・メモリの関数、書式、割り当てと解放、ソート、無関係なコードと共有するヘルパ |

`writer=` の関数は、誰から呼ばれても書けます。`onetime=` の関数は、グループを持つ関数が呼んだときだけ書けます。迷ったら、`onetime=` のほうが狭い選択です。

## 呼び出し側をどう知るか

- どれかのグループに名前がある関数は、呼び出しをするたびに、その直前に、この呼び出しは自分がしたものだとランタイムに知らせます。
- 呼ばれた関数は、入口でそれを受け取ります。スタック上の位置も照合するので、別の方法で入った関数(シグナルハンドラ、ジャンプ)は、呼び出しのための許可を受け取れません。
- 記録は、呼び出しごと、スレッドごとです。最新の呼び出しが上書きする 1 つの変数ではありません。
- どのグループにも名前がない関数は、このどれもしません。

## 制約

- `onetime=` には `group=` が要ります。さらに、`writer=` の名簿か、グループの名前を付けた関数が要ります。持ち主がいなければ、誰もその呼び出しをできません。
- グループを持つ関数のどれからも呼ばれない `onetime=` の関数は、`bin/tzd-flow` が挙げます。許可がそこまで届かないので、途中の呼び出し側が名簿から抜けている、ということです。
- 関数ポインタ経由の呼び出しも呼び出しです。呼ばれる関数は、ほかと同じように名前が要ります。
- `-ftzd-mpx` では使えません。
- カーネルモードでも決まりは同じです。カーネルのアロケータの関数、`memcpy`、`memset` を、1 段ずつ名簿に書きます([カーネルモード](../reference/kernel-mode.md#カーネルでの-1-回の呼び出しの許可))。

## エラーと停止

| メッセージ | 原因 |
|---|---|
| `writer= and onetime= need group=` | グループのない名簿 |
| `group G was declared with writer=... onetime=...` | そのグループの、2 つ目の、違う `onetime=` の名簿 |
| (実行時)`write to memory of group G by F ..., which is not named by group G` | F が名簿にない。または、`onetime` であり、グループを持つ関数から呼ばれていない |
| (実行時)`access past a member with a declared reach by F, which is not named by group G` | 同じことが reach で起きた |
| (リンク時)`tzd-flow: ... is not named by the group` | 探索が、途中にある、名簿にない関数を見つけた |
