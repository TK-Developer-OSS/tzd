# リファレンス: 実行時の停止

[TzD ドキュメント](../README.md) › リファレンス › 実行時の停止 ・ [English](../../reference/stops.md)

## 目次

- [停止とは](#停止とは)
- [メッセージの読み方](#メッセージの読み方)
- [境界の検査による停止](#境界の検査による停止)
- [ポインタのスロットの停止](#ポインタのスロットの停止)
- [ヒープの停止](#ヒープの停止)
- [書き込みグループと reach の停止](#書き込みグループと-reach-の停止)
- [関数ポインタの停止](#関数ポインタの停止)
- [起動時の停止](#起動時の停止)
- [資源の不足による停止](#資源の不足による停止)
- [カーネルでの停止](#カーネルでの停止)
- [起きないこと](#起きないこと)

## 停止とは

検査が通らないと、ランタイムは標準エラーにメッセージを出し、`abort` でプログラムを終わらせます(終了ステータス 134、シグナル SIGABRT)。カーネルでは、同じ出来事は panic です。

- 止まるのは**決まりを破る文で**、アクセスが起きる前です。メモリは元のままです。
- プログラムを続行させるハンドラも、「報告だけ」のモードも、停止を警告に変えるオプションもありません。
- 決まりの下で正しいプログラムは止まりません。正しいプログラムが止まるなら、TzD の不具合か、プログラムが意図を書かなければならない場所(アノテーションかプラグマ)です。

## メッセージの読み方

```
tests/managed/trap_overflow.c:11: tzd: out-of-bounds pointer access
  access : 0x00007fffd7772f80, 1 bytes
  object : 0x00007fffd7772f7c .. 0x00007fffd7772f80 (4 bytes)
  where  : 0 bytes past the end of the object
  bytes  : +0x00: 0x78 0x78 0x78 0x78
  calls  : 0x000000407244 0x0000004013ff 0x00000040113b ...   (addr2line -f -e <program> <address>)
```

| 行 | 意味 |
|---|---|
| 最初の行 | アクセスのソース行と、破られた決まり |
| `access` | 拒否されたアクセスの番地と幅 |
| `object` | ポインタの境界。そのポインタが作られた元のオブジェクト |
| `where` | オブジェクトから見たアクセスの位置 |
| `bytes` | オブジェクトの先頭のバイト |
| `slot`、`value` | (スロットの停止)メモリの中のポインタの番地と、そこに入っている値 |
| `calls` | 呼び出しの連なりの戻り番地。`addr2line -f -e PROGRAM ADDRESS` で名前が分かる |

書き込みグループの停止では、関数、その関数に付いている名前(あれば)、グループの名簿が 1 行に出ます。

```
tzd: write to memory of group filecache by tzd_strcpy [its names: tzd_strcpy,strcpy], which is not named by group filecache (filecache: writer=cache_fill)
```

## 境界の検査による停止

| メッセージ | 原因 |
|---|---|
| `tzd: out-of-bounds pointer access` | ポインタの境界の外へのアクセス。末尾の先、先頭の手前、バイトのないポインタ(番兵、関数の番地、ポインタに入れた整数)経由、ヌルポインタ経由 |
| `tzd: out-of-bounds pointer access (MPX bound check, #BR)` | 同じものを MPX の命令が見つけた(`-ftzd-mpx`) |

[ポインタと境界](pointers.md) を参照。

## ポインタのスロットの停止

メモリからポインタを**読み出す**ところで、使う前に止まります。

| メッセージ | 原因 |
|---|---|
| `tzd: pointer in memory was overwritten by a non-pointer store` | スロットの 8 バイトが、ポインタの保存でないもの(バイト、整数、`memset`、TzD の外のコード)で変えられた |
| `tzd: pointer in memory has no bounds (not stored as a pointer)` | スロットがポインタとして保存されたことがない。初期化されていないメモリ、共用体を違うメンバで読んだ、検査のないコードが作ったコピー |
| `tzd: pointer in memory points to a local whose block has ended (CWE-562)` | ローカル変数が生きている間にポインタが保存された。そのローカル変数はもうない |
| `tzd: pointer slot read by a signal handler while its own thread was storing to it` | ハンドラが、同じスロットへの保存に割り込んだ |
| `libc2d: pointer slot is not 8-byte aligned` | 8 バイト境界からずれた位置でポインタを保存・読み出しした(`packed` のレイアウト) |

[メモリに保存されたポインタ](pointers.md#メモリに保存されたポインタ)、[寿命](lifetime.md#ローカル変数-終わったブロックへのポインタ) を参照。

## ヒープの停止

| メッセージ | 原因 |
|---|---|
| `tzd: use of freed heap memory` | 解放済みのブロックの読み書き |
| `libc2d: free of memory that is not a live allocation (freed already, or not from malloc)` | 二重解放。ローカル変数やグローバル変数の解放 |
| `libc2d: free of a pointer that is not the allocation start` | `free(p + n)` |
| `libc2d: read of heap memory that was never written` | 一度も書いていないヒープのバイトの読み出し |

[寿命と消去](lifetime.md) を参照。

## 書き込みグループと reach の停止

| メッセージ | 原因 |
|---|---|
| `tzd: write to memory of group G by F [its names: ...], which is not named by group G (G: writer=... onetime=...)` | グループを持たない関数が、グループのメモリに書いた |
| `tzd: write into the group section outside any grouped object by F` | グループの変数を置く領域の中の、どの変数にも属さない番地に書いた |
| `tzd: access past a member with a declared reach by F, which is not named by group G (...)` | ポインタには reach が宣言されているが、メンバを越えて使った関数がグループを持たない |
| `tzd: access outside a member with a declared reach (...)` | 宣言した上限の先。グループを持つ関数でも止まる |
| `tzd: too many members with an open reach at one time` | 台帳が一杯。`--reach-limit` を参照 |

reach の停止のメッセージは、同じアクセスの普通の境界外のメッセージのあとに出ます。境界とグループの両方が分かります。

[書き込みグループ](../annotations/group-writer.md)、[1 回の呼び出しの許可](../annotations/onetime.md)、[メンバの reach](../annotations/member-reach.md) を参照。

## 関数ポインタの停止

| メッセージ | 原因 |
|---|---|
| `tzd: function pointer member read as a data pointer but it ...` | `fnptr_holds` のメンバに関数が入っているのに、データとして読んだ |
| `tzd: data pointer read back as a different type` | `fnptr_holds` のメンバに `T1 *` が入っているのに、`T2 *` として読んだ |
| インターフェースの照合での停止 | 汎用の関数ポインタを、登録されたときとは違うインターフェースで戻した |

[変換](conversions.md#関数ポインタ) を参照。

## 起動時の停止

`main` の前に、ランタイムは、リンクのあとにドライバがした検査をもう一度します。ドライバを通さずにリンクしたプログラムは、ここで止まります。

| メッセージ | 原因 |
|---|---|
| `tzd: a group has different lists of names in different translation units` | グループの `writer=`・`onetime=` の名簿が、ユニットの間で食い違っている |
| `tzd: the name G1 in a writer= or onetime= list is not unique: ...` | G1 が 2 つの関数の自身の名前である。または、グループ名であり、それを付けられていない関数の自身の名前でもある |
| `tzd: this program checks bounds with Intel MPX (-ftzd-mpx), ...` | CPU か OS に MPX がない |

## 資源の不足による停止

ランタイムは、自分の表なしには続行しません。

| メッセージ | 原因 |
|---|---|
| `tzd: no memory for the reach ledger`、`tzd: no memory for the table of groups` | 表を割り当てられなかった |
| `tzd: too many threads for the record of calls` | 誰が誰を呼んだかの、スレッドごとの記録が一杯 |
| アロケータの中での停止 | ヒープの領域か境界の表を使い切った(番地は再利用しない) |

## カーネルでの停止

TzD でビルドしたカーネルでは、ランタイムは `kc2d` です。メッセージは `[kc2d]` を頭に付けてコンソールに出て、戻り番地が続き、panic になります。

```
[kc2d] write to memory of group pagecache (a page of the page cache) at 0xffff88803ffdf000 by F, which is not named by group pagecache (pagecache: writer=...)
Kernel panic - not syncing: ...
```

```
[kc2d] arch/x86/kernel/apic/io_apic.c:381: tzd: null pointer access
[kc2d] access 0x0000000000000010 n 0x0000000000000008 object 0x0000000000000000 size 0x0000000000000000
```

カーネルのランタイムは起動時にも止まります。`memory=slab:CACHE` のアノテーションが名指ししたキャッシュが、initcall が終わっても存在しないときと、名簿の名前が一意でないときです。[カーネルモード](kernel-mode.md) を参照。

## 起きないこと

- 停止が、あとの無関係な文まで遅れることはありません。検査はアクセスの前です。
- 停止が、途中まで書いた状態を残すことはありません。拒否されたアクセスは起きていません。
- 止まったプログラムは、その状態のまま後始末のハンドラ(`atexit`)を動かしません。abort します。
- メッセージに推測は入りません。ランタイムがオブジェクトを知らないとき(境界のないポインタ)は、そう書きます。
