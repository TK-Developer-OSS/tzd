# アノテーション: 書き込みグループ

[TzD ドキュメント](../README.md) › [アノテーション](README.md) › 書き込みグループ ・ [English](../../annotations/group-writer.md)

```c
// @tzd group=G writer=G1,G2
static T variable;
```

## 目次

- [目的](#目的)
- [形](#形)
- [守らせること](#守らせること)
- [例](#例)
- [バリエーション: 1 つのグループに複数の変数](#バリエーション-1-つのグループに複数の変数)
- [バリエーション: 名簿のないグループ](#バリエーション-名簿のないグループ)
- [バリエーション: onetime と一緒に](#バリエーション-onetime-と一緒に)
- [バリエーション: 構造体のメンバをグループに入れる](#バリエーション-構造体のメンバをグループに入れる)
- [変数から離れた場所に書く](#変数から離れた場所に書く)
- [バリエーション: 同じグループを複数のユニットで](#バリエーション-同じグループを複数のユニットで)
- [制限しないこと](#制限しないこと)
- [制約](#制約)
- [エラー](#エラー)
- [書き手の見つけ方](#書き手の見つけ方)

## 目的

脆弱性の中には、境界の中にあり、生きていて、初期化済みのメモリに、正規の書き手でないコードから書くものがあります。参照で渡された共有のキャッシュを、読むだけのはずだった関数がその場で書き換える、という形です。境界と寿命の検査には、これが見えません。ポインタは正しいからです。

書き込みグループは、あるメモリに誰が書いてよいかを書きます。ほかの関数は、書き込みのところで止められます。

## 形

```
// @tzd group=G [writer=G1,G2,...] [onetime=G3,G4,...]
```

静的な記憶域を持つ変数(グローバル変数、`static` の変数)の定義のすぐ前に書きます。

| キー | 値 |
|---|---|
| `group` | 変数が属するグループの名前(1 つ) |
| `writer` | グループ名。そのグループの関数は、グループのメモリにいつでも書いてよい |
| `onetime` | グループ名。そのグループの関数は、グループを持つ関数のために働いている間だけ書いてよい([1 回の呼び出しの許可](onetime.md)) |

名前については [共通の決まり](README.md#名前) を参照。

## 守らせること

グループ `G` の変数 `v` について:

1. `G` を持たない関数が、**ポインタを通して** `v` に書くと、プログラムはその書き込みで止まります。`v` のどの部分へのどのポインタでも同じです。引数で来たものでも、構造体を通ったものでも、グローバル変数から来たものでも、ずっと前に渡されたものでも、関数への届き方は問いません。
2. `G` を持たない関数の中の、**`v` を名指しした書き込み**(`v = ...`、`v.f = ...`、`v[i] = ...`)は、**コンパイルエラー**です。
3. **ライブラリの関数も関数です。** 書き手が呼んだ `memcpy(&v, ...)` や `strcpy(v, ...)` は、その関数が `onetime=` に書かれていなければ、ライブラリの関数の中で止まります。
4. グループの変数を置く領域の中の、どの変数にも属さない番地への書き込みも止まります。

境界の検査が先で、変わりません。グループを持つ関数も、`v` を越えて書けば、ほかの関数と同じように止まります。

## 例

```c
#include <string.h>

// @tzd group=filecache writer=cache_fill onetime=strcpy
static char cache[32];

static void cache_fill(const char *s)
{
    strcpy(cache, s);               /* 書き手。strcpy はそのために働く */
}

static void to_upper(char *p)       /* 書き手ではない */
{
    for (; *p; p++)
        if (*p >= 'a' && *p <= 'z')
            *p = (char) (*p - 'a' + 'A');
}

int main(void)
{
    cache_fill("hello");
    to_upper(cache);                /* 最初の書き込みで止まる */
    return 0;
}
```

```
tzd: write to memory of group filecache by to_upper, which is not named by group filecache (filecache: writer=cache_fill onetime=strcpy)
```

`to_upper` は、生きているメモリへの正しいポインタを持ち、境界の中にいます。止められるのは、グループに名前がないからです。

テスト: `ok_group_writer`、`trap_group_write`、`trap_group_memcpy`、`err_group_direct_write`。

## バリエーション: 1 つのグループに複数の変数

最初のアノテーションが名簿を宣言します。同じグループのあとのアノテーションは、名簿を省いて共有します。

```c
// @tzd group=cfg writer=load
static int a;

// @tzd group=cfg
static int b;

static void load(void) { a = 1; b = 1; }        /* 可: 両方 */
int main(void) { load(); b = 2; return a + b; } /* エラー: main が b に書く */
```

同じ名簿を繰り返して書くのはかまいません。違う名簿を書くとコンパイルエラーです(`err_group_writers_differ`、`err_group_shared_not_writer`)。

## バリエーション: 名簿のないグループ

```c
// @tzd group=frozen
static const char *banner = "v1";
```

`writer=` の名簿のないグループには、書き手がいません。ただし、その名前を関数に付けた場合は別です([関数のグループ名](function-names.md#グループ自身の名前をもらった関数))。変数は、プログラムが動いている間、初期値のままです。どの書き込みも止まります(`write to memory of group frozen by set, which is not named by group frozen (frozen:)`)。

## バリエーション: onetime と一緒に

```c
// @tzd group=counter writer=bump onetime=add
static int count[2];

static void add(int *p, int n) { *p += n; count[1] += n; }
static void bump(void) { add(&count[0], 2); }
```

`add` は、グループのメモリに、ポインタを通しても名指しでも書きますが、`bump` からの呼び出しの中でだけです。ほかから呼ばれると止まります。[1 回の呼び出しの許可](onetime.md) を参照。テスト: `ok_group_onetime_store`、`trap_group_onetime_store`。

## バリエーション: 構造体のメンバをグループに入れる

メンバのアノテーションと変数のアノテーションは、同じグループを名指しできます。名簿を共有します。

```c
// @tzd group=cfg writer=load onetime=memset
static int cfg_gen;

struct rec {
    int n;
    // @tzd group=cfg reach=end
    int head[2];
    int tail[2];
};

// @tzd group=cfg
static struct rec cfg;
```

メンバのアノテーションは、`head` に、`cfg` を持つ関数だけが使える [reach](member-reach.md) を与えます。変数のアノテーションは、`cfg_gen` と `cfg` を、グループの書き手の下に置きます。テスト: `ok_group_var_member_shared`。

## 変数から離れた場所に書く

```c
// @tzd variable=NAME group=G [writer=...] [onetime=...]
```

そのままコンパイルするソースのための形です。定義より前ならどこに置いてもよく(普通は `-include` で渡すヘッダ)、そのユニットの、ファイルスコープにある `NAME` という変数の定義にかかります。キーと意味は、その場に書く形と同じです。

```c
// @tzd variable=level group=config writer=load_config
static int level;                   /* ソース自体にはアノテーションがない */

static void load_config(void) { level = 2; }
static void bump(int *p) { *p += 1; }

int main(void)
{
    load_config();
    bump(&level);                   /* 止まる */
    return 0;
}
```

決まり:

- 1 つの変数に 1 つのグループ。別のグループを書いた 2 つ目の `variable=NAME` は、コンパイルエラーです(`err_group_variable_two_groups`)。同じグループの 2 つ目はかまいません。
- `NAME` は識別子(英字、数字、`_`)です。
- `NAME` を定義しないユニットには影響しません。
- カーネルモードでは、グローバル変数はこの形でグループをもらいます。行はすべて 1 つのヘッダにあります([カーネルモード](../reference/kernel-mode.md#カーネルの書き込みグループ))。

テスト: `ok_group_variable_remote`、`trap_group_variable_remote`、`err_group_variable_remote`。

## バリエーション: 同じグループを複数のユニットで

グループは、複数の翻訳単位に変数を持てます。アノテーションを書くユニットは、どれも同じ名簿を書くか、名簿を省きます。

- リンク時に、`bin/tzd` がすべてのユニットの名簿を比べます。食い違えば、2 つの名簿を表示して、プログラムを削除します。

  ```
  tzd: group cfg has different lists in different translation units: ...
  ```

- 起動時に、ランタイムが同じ比較をもう一度します。ドライバを通さずにリンクしたプログラムは、`main` の前に止まります。

実際には、名簿は、すべてのユニットが取り込むヘッダに 1 回だけ書きます。

## 制限しないこと

- **読み出し。** どの関数も、直接でもポインタを通してでも、変数を読めます。読み出しのグループはありません。
- **番地を取って渡すこと。** グループのメモリへのポインタは、普通の C と同じように、渡し、保存し、返せます。
- **グループのないメモリ。** アノテーションのないプログラムは、これまでとまったく同じに動きます。
- **書き手が何を書くか。** グループを持つ関数は、グループのメモリのどの部分にも、どんな値でも書けます。

## 制約

- 変数は静的な記憶域を持つものです。自動変数のグループと、ユーザープログラムのヒープのオブジェクトのグループは、実装していません。
- アノテーションは、その宣言が宣言する最初の変数にかかります。アノテーションを付ける宣言では、変数を 1 つだけ宣言してください。`static int a, b;` では、グループに入るのは `a` だけです。
- `-ftzd-delegate-unit` でコンパイルするユニット(呼び出し側の許可で書くライブラリのコード)は、グループを宣言できません。
- 1 つのユニットの中のグループの数は、コンパイラの表で決まる上限があります。
- 名簿に書いた書き手は、プログラムのどこかに関数として存在して、はじめて意味を持ちます。どの関数も持たない名前は、誰も指しません。

## エラー

| メッセージ | 原因 |
|---|---|
| `F writes V of group G, but the group does not name it` | グループを持たない関数の中の、変数を名指しした書き込み |
| `group G was declared with writer=... onetime=...` | ユニットの中の、2 つ目の、違う名簿 |
| `variable V belongs to group G: one variable, one group` | 違うグループを書いた 2 つの `variable=` の行 |
| `a @tzd variable= annotation is variable=NAME group=G writer=G1,G2 onetime=G3` | 形が崩れている |
| `writer= and onetime= need group=` | `group=` のない名簿 |

実行時の停止: [書き込みグループと reach の停止](../reference/stops.md#書き込みグループと-reach-の停止)。

## 書き手の見つけ方

書き手が足りないとき、プログラムが止まるのは、そこを通る経路でだけです。プログラムを動かす前に関数を見つけるために、名簿をプログラム全体と照合します。

- 名指しの書き込みは、コンパイラが見つけます(上の決まり 2)。
- カーネルモードでは、`bin/tzd-flow` が、グループのメモリへのポインタをすべて追い、それを通して書くのに名前がない関数を挙げます([ドライバ: 探索の道具](../reference/driver.md#探索の道具-bintzd-flow))。
- 停止のメッセージ自体に、関数、その名前、グループの名簿が出ます。足りない項目はそこから読み取れます。
