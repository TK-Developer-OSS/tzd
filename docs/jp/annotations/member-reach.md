# アノテーション: メンバの reach

[TzD ドキュメント](../README.md) › [アノテーション](README.md) › メンバの reach ・ [English](../../annotations/member-reach.md)

```c
struct ctx {
    // @tzd group=G writer=N1,N2 reach=LIMIT
    T member;
    ...
};
```

## 目次

- [目的](#目的)
- [形](#形)
- [決まり](#決まり)
- [例](#例)
- [上限の種類](#上限の種類)
- [バリエーション: reach=end](#バリエーション-reachend)
- [バリエーション: reach=through:MEMBER](#バリエーション-reachthroughmember)
- [バリエーション: reach=bytes:N](#バリエーション-reachbytesn)
- [バリエーション: reach=alloc](#バリエーション-reachalloc)
- [外側のオブジェクトへ戻る](#外側のオブジェクトへ戻る)
- [メンバから離れた場所に書く](#メンバから離れた場所に書く)
- [バリエーション: 名前のない型のメンバ](#バリエーション-名前のない型のメンバ)
- [バリエーション: 入れ子のメンバ](#バリエーション-入れ子のメンバ)
- [台帳とその上限](#台帳とその上限)
- [reach ではないもの](#reach-ではないもの)
- [制約](#制約)
- [エラーと停止](#エラーと停止)
- [プログラムを動かす前に関数を見つける](#プログラムを動かす前に関数を見つける)

## 目的

TzD では、構造体のメンバの番地は、そのメンバの境界を持ちます([ポインタと境界](../reference/pointers.md#メンバの番地))。既存の C のコードは、わざとメンバを越えることがあります。

- 「このメンバから構造体の末尾まで」のクリアやコピー
- C 流の継承。基底の構造体が先頭のメンバで、コードが `&d->base` を派生の型へキャストして戻す
- ヘッダのメンバのあとに本体が続く形
- `[1]` と宣言して、大きく割り当てる末尾の配列

TzD は、これを、明示しなければならない妥協として扱います。メンバのアノテーションが、番地が**どこまで**届いてよいかと、**どの関数が**それを使ってよいかを書きます。

既定より少なくではなく、既定より多くを許すアノテーションは、これだけです。

## 形

```
// @tzd group=G [writer=N1,...] [onetime=M1,...] reach=LIMIT
```

構造体・共用体のメンバのすぐ前に書きます。

| キー | 値 |
|---|---|
| `group` | そのグループを持つ関数が reach を使える(必須) |
| `writer`、`onetime` | グループの名簿。同じグループの別のアノテーションが書いていれば省く |
| `reach` | 上限: `end`、`through:MEMBER`、`bytes:N`、`alloc` |

## 決まり

1. メンバの番地から作ったポインタは、**常にメンバ自身の境界を持ちます**。reach はメンバのものであり、ポインタのものではありません。
2. グループを持つ関数が番地を作ると、ランタイムは、このオブジェクトのこのメンバが*開いている*ことを台帳に書きます。どこまでか、どのグループのためか、です。
3. メンバを越えるアクセスが通るのは、次のすべてが成り立つときだけです。
   - メンバが開いている。
   - アクセスが上限の中にある。
   - **アクセスをする関数がグループを持つ**(書き手、または、グループを持つ関数からの呼び出しの中の `onetime` の関数)。
4. ほかの関数は、メンバの末尾で、普通の境界外の停止になります。

つまり、reach は、アクセスのところで、アクセスをする関数について検査します。ポインタを別の関数に渡しても、reach は渡りません。

グループを持つ関数の中で番地を作る場所では、コンパイラが、妥協の場所を示す警告を出します。

```
t.c:8:57: warning: tzd: compromise: the address of member 'base' reaches past the member by annotation (a fixed extent in its struct)
```

## 例

```c
#include <stdlib.h>

struct base { int id; };
struct derived {
    // @tzd group=g writer=open_it reach=end
    struct base base;
    int extra;
};

static struct base *open_it(struct derived *d) { return &d->base; }
static struct base *other(struct derived *d)   { return &d->base; }

int main(void)
{
    struct derived *d = malloc(sizeof *d);
    ((struct derived *) open_it(d))->extra = 1;     /* 止まる: main はグループを持たない */
    return 0;
}
```

`main` はグループに名前がないので、番地を作ったのが `open_it` でも、`base` を越える `main` のアクセスは止まります。

```
t.c:15: tzd: out-of-bounds pointer access
tzd: access past a member with a declared reach by main, which is not named by group g (g: writer=open_it)
```

`writer=open_it,main` なら、アクセスは通ります。`other` の中で作った番地は、誰が使っても、メンバを開きません。

テスト: `ok_base_member_named`、`trap_reach_not_writer`、`trap_reach_receiver_not_writer`。

## 上限の種類

| `reach=` | 番地が届く範囲 | よくある使い方 |
|---|---|---|
| `end` | メンバが入っている、その 1 つの構造体・共用体の末尾まで | 基底の構造体が先頭。末尾までクリア |
| `through:MEMBER` | 同じ構造体の、あとのメンバ `MEMBER` の末尾まで | 隣り合うメンバの並びを 1 つのバッファとして使う |
| `bytes:N` | メンバの先頭から N バイト | 決まった、分かっている重なり |
| `alloc` | 構造体に届いたときのメモリの末尾まで | 宣言より大きく割り当てる末尾の配列 |

`end`、`through:`、`bytes:` は、1 つの構造体のオブジェクトの中の固定の範囲で、コンパイル時に分かります。`alloc` は割り当てによって決まり、実行時に分かります。

## バリエーション: reach=end

```c
struct req {
    // @tzd group=g writer=main reach=end
    struct hdr n;
    char buf[32];
};
```

`&req.n` は、`g` を持つ関数の中で、`req` の末尾まで届きます。共用体のメンバでは、`end` は共用体の末尾です。小さいメンバの番地が、大きいメンバのバイトに届きます。

```c
union {
    // @tzd group=g writer=main reach=end
    struct sa4 sa;          /* 16 バイト */
    struct sa6 sin6;        /* 28 バイト */
} u;
```

構造体の末尾を越えると、グループを持つ関数でも止まります(`trap_annot_whole_member_end`)。

## バリエーション: reach=through:MEMBER

```c
struct ctx {
    int wbuf[4];
    // @tzd group=hashctx writer=ctx_begin,ctx_end onetime=memset reach=through:hash
    long total[2];
    long hash[4];
    int after;
};

static void ctx_begin(struct ctx *c)
{
    memset(c->total, 0, sizeof c->total + sizeof c->hash);   /* 可 */
}
```

reach は `hash` の末尾で終わります。`after` には届きません(`trap_reach_through_end`)。`MEMBER` は、同じ構造体の、あとのメンバでなければなりません。

## バリエーション: reach=bytes:N

```c
struct db {
    // @tzd group=g writer=scan reach=bytes:5
    char def[4];
    char off[4];
    int n;
};
```

`def` は、5 バイト目、つまり `off` の最初のバイトまで読めます(次のメンバで終わる文字列)。N はメンバの先頭から数えます。6 バイト目は止まります(`trap_reach_bytes_end`)。

制約: 固定の reach は、その構造体の末尾を越えられません。12 バイトの構造体のメンバに `reach=bytes:64` を書くと、コンパイルエラーです(`err_reach_past_struct`)。

## バリエーション: reach=alloc

```c
struct blk {
    int n;
    /* @tzd group=g writer=main reach=alloc */
    char data[1];
};

struct blk *b = malloc(sizeof(struct blk) + 8);
b->data[8] = 3;             /* グループを持つ関数の中では可: 割り当ての中 */
```

reach は、構造体に届いたときのメモリが終わるところ、つまりポインタ `b` の境界で終わります。割り当ての外へは出られません。

入れ子のメンバの中にある `[1]` の末尾の配列では、**各段が**、割り当てまでの reach を書きます。

```c
// @tzd member=SAVED_VAR.desired_setting group=g writer=save,restore onetime=memcpy reach=alloc
// @tzd member=uwp.sv group=g reach=alloc
// @tzd member=uwp.sv.v group=g reach=alloc
```

フレキシブル配列メンバ(`data[]`、`data[0]`)には、アノテーションが要りません。宣言によって、割り当ての末尾まで届きます。

テスト: `ok_reach_alloc_nested`、`trap_tail_one_unnamed`。

## 外側のオブジェクトへ戻る

メンバの番地を受け取って、外側の型へキャストして戻すコードは、メンバがオフセット 0 にないとき、またはオブジェクトの前にヘッダを置いているとき、前へだけでなく*後ろへ*も進みます。

```c
// @tzd member=derived.base group=g writer=open_it,close_it reach=end

static struct base *open_it(void)
{
    long *h = malloc(sizeof(long) + sizeof(struct derived));
    struct derived *d = (struct derived *) (h + 1);
    h[0] = 42;
    return &d->base;
}

static long close_it(struct base *b)
{
    struct derived *d = (struct derived *) b;   /* 明示的なキャスト。グループを持つ関数の中 */
    long *h = (long *) d;
    h--;                                        /* オブジェクトの前のヘッダ */
    long v = h[0];
    free(h);
    return v;
}
```

決まり: グループを持つ関数の中で、メンバの番地を**明示的にキャスト**すると、その番地を作った元のポインタの境界になります。ここでは割り当てです。グループを持つ関数がそのあと渡すのは、またオブジェクトのポインタなので、`d` を受け取るヘルパは、グループを持つ必要がありません。

限度:

- 境界は、番地を作った元のポインタのもので、それ以上にはなりません。番地を内側のオブジェクトへのポインタから作ったなら、キャストで戻るのはその内側のオブジェクトです(`trap_reach_back_inner_object`)。
- メモリが解放されたあとは、戻る先がありません(`trap_reach_back_after_free`)。
- グループを持たない関数は、同じキャストをしても、メンバの境界になります(`trap_reach_back_not_writer`)。

テスト: `ok_reach_back_cast`。

## メンバから離れた場所に書く

```c
// @tzd member=TYPE.FIELD group=G [writer=...] [onetime=...] reach=LIMIT
```

そのままコンパイルするソースのための形です。型が使われるより前ならどこに置いてもよく、普通は `-include` で渡すヘッダに書きます。`TYPE` は、構造体・共用体のタグか、typedef 名です。キーと意味は、その場に書く形と同じです。`group` と `reach` は必須です。

```c
// @tzd member=ctx.total group=g writer=main onetime=memset reach=through:hash
// @tzd member=db.def group=g reach=bytes:5
```

2 行目は、1 行目がグループ `g` に書いた名簿を共有します。

## バリエーション: 名前のない型のメンバ

名前のない構造体・共用体のメンバは、そこまでの道筋で名指しします。

| 形 | 指すもの |
|---|---|
| `member=TYPE.FIELD.FIELD` | `TYPE` のメンバ `FIELD` である、名前のない構造体・共用体の、その中のメンバ |
| `member=FUNCTION:VARIABLE.FIELD` | `FUNCTION` のローカル変数で、型に名前がないものの、メンバ |

```c
// @tzd member=lsa.u.sa group=g writer=main onetime=memset reach=end
// @tzd member=main:req.n group=g reach=end

typedef struct lsa { int len; union { short sa; long sin6[2]; } u; } lsa;

int main(void)
{
    lsa a;
    struct { int n; int ifa; char buf[8]; } req;
    memset(&a.u.sa, 0, sizeof a.u);
    memset(&req.n, 0, sizeof req);
    return 0;
}
```

制約: 道筋が通れるのは、名前のない型だけです。**名前のある**型のメンバは、その型自身の名前で書きます。`in` が `struct inner` であるときの `member=outer.in.a` はコンパイルエラーで、`member=inner.a` と書きます(`err_reach_path_named`)。

その場に書くアノテーションには、道筋が要りません。型に名前があってもなくても、メンバの前に置きます(`ok_annot_whole_member`)。

テスト: `ok_reach_path`。

## バリエーション: 入れ子のメンバ

reach は、1 つの構造体の中の、1 つのメンバの性質です。開いているメンバを持つ構造体が、それ自体、別の構造体のメンバであるとき、外側のメンバは、既定の決まりで狭められます。もっと外へ届くには、上の `reach=alloc` の例のように、外側の段が自分の reach を書きます。内側から受け継ぐものはありません。

## 台帳とその上限

ランタイムは、開いているメンバを台帳に持ちます。オブジェクト、メンバ、上限、グループです。

- 項目は、グループを持つ関数が番地を作ったときにでき、メモリが終わったとき(ローカル変数のブロックが終わる、ヒープのブロックが解放される)に消えます。あとで同じ番地にできたオブジェクトは、何も開いていない状態で始まります(`trap_reach_after_scope`)。
- 台帳は、使うにつれて大きくなります(`ok_reach_many`)。
- 同時に開いておけるメンバの数には上限があります。既定は 163840 で、リンク時に `bin/tzd --reach-limit=N` で決めます。それを超えると、プログラムは止まります。

  ```
  tzd: too many members with an open reach at one time
  ```

## reach ではないもの

- **広いポインタではない。** ポインタはメンバの境界のままです。グループを持たない関数は、これまでどおりメンバの末尾で止められます。
- **無制限ではない。** グループを持つ関数も、上限で止まります。
- **渡せない。** グループを持つ関数は、ポインタを渡すことで、呼んだ先に reach を与えることはできません。呼ばれる関数は、名前がある(`writer=` か `onetime=`)か、止まるかです。
- **書き込みグループの抜け道ではない。** 届いた先のメモリが書き込みグループに入っていれば、そのグループの検査もかかります。
- **さかのぼらない。** 番地は、グループを持つ関数が作らなければなりません。ほかで作った番地は、何も開きません。

## 制約

- `reach=` には `group=` が要ります(`err_reach_no_group`)。メンバには名前がなければなりません。
- 1 つのグループに 1 つの名簿。同じグループの 2 つのメンバのアノテーションは、同じ名簿を書くか、名簿を省きます(`err_reach_group_writers`)。
- reach はあるのに持ち主がいないグループ(名簿がなく、名前がどの関数にも付けられていない)は、何も開きません。メンバはメンバのままです(`trap_reach_no_holder`)。
- 以前の `#pragma tzd member_reach` と `whole_member` は、このページを案内するエラーです。
- 1 つのユニットの中の `member=` のアノテーションの数は、コンパイラの表で決まる上限があります。

## エラーと停止

| メッセージ | 原因 |
|---|---|
| `a @tzd annotation on a member is group=G writer=N1,N2 onetime=M1 reach=LIMIT` | その場に書く形が崩れている |
| `a @tzd member= annotation is member=TYPE.FIELD group=G ... reach=LIMIT; the member may be a path through unnamed types, and the root FUNCTION:VARIABLE` | 名前で書く形が崩れている |
| `reach= needs a named member` | 名前のないメンバ |
| `@tzd member=T.F: no member M on the way` | 存在しない道筋 |
| `@tzd member=T.F: X is not of an unnamed struct or union type; name the type of the member itself` | 名前のある型を通る道筋 |
| (実行時)`access past a member with a declared reach by F, which is not named by group G` | F がグループを持たない |
| (実行時)`access outside a member with a declared reach` | 上限の先 |
| (実行時)`too many members with an open reach at one time` | 台帳の上限 |

## プログラムを動かす前に関数を見つける

メンバを越える関数は、メンバのグループに名前がなければなりません。そして、名前が足りないとき、プログラムが止まるのは、そこを通る経路でだけです。そこで、`bin/tzd` は、リンクのときにプログラム全体を探索します。reach を宣言したメンバすべての番地を、引数、戻り値、構造体のメンバ、グローバル変数、関数ポインタを通して追い、それをメンバを越えて使えるのに名前がない関数を、すべて報告します。

```
tzd-flow: group names: put_at (b.c:6) may reach past a member and is not named by the group
```

`bin/tzd-flow --why PROGRAM` は、ポインタがそこへ届く道筋を 1 つ表示します。探索がポインタを追えない場所では、関数に名前を書くまで、リンクが失敗します。[ドライバ: 探索の道具](../reference/driver.md#探索の道具-bintzd-flow) を参照。
