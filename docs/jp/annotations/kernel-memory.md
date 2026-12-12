# アノテーション: カーネルのメモリ

[TzD ドキュメント](../README.md) › [アノテーション](README.md) › カーネルのメモリ ・ [English](../../annotations/kernel-memory.md)

```c
// @tzd memory=NAME group=G writer=G1,G2 onetime=G3,G4
```

カーネルモード(`-ftzd-kernel`)だけです。

## 目次

- [目的](#目的)
- [形](#形)
- [守らせること](#守らせること)
- [バリエーション: ページキャッシュ](#バリエーション-ページキャッシュ)
- [バリエーション: ページテーブル](#バリエーション-ページテーブル)
- [スラブのオブジェクト](#スラブのオブジェクト)
- [バリエーション: メンバの範囲](#バリエーション-メンバの範囲)
- [バリエーション: 1 つのメンバ](#バリエーション-1-つのメンバ)
- [バリエーション: 名前のない構造体のメンバと入れ子の道筋](#バリエーション-名前のない構造体のメンバと入れ子の道筋)
- [バリエーション: 1 つのキャッシュに複数のグループ](#バリエーション-1-つのキャッシュに複数のグループ)
- [バリエーション: 1 つのグループを複数のキャッシュに](#バリエーション-1-つのグループを複数のキャッシュに)
- [アロケータは onetime に](#アロケータは-onetime-に)
- [制約](#制約)
- [エラーと停止](#エラーと停止)
- [グループの足し方](#グループの足し方)

## 目的

カーネルでは、重要なデータはグローバル変数にありません。ページと、アロケータが渡すオブジェクトにあります。ページキャッシュの中のファイルの内容、ページテーブル、資格情報、タスクが誰であり何に届いてよいかを表す構造体です。[変数の書き込みグループ](group-writer.md)では、それらを名指しできません。

`memory=` は、カーネルのランタイムが種類で知っているメモリを、グループの下に置きます。グループを持たない関数がそこに書くと、書き込みが境界の中で、メモリが生きていても、カーネルは止まります。

## 形

```
// @tzd memory=NAME [fields=TYPE.FIRST..LAST] group=G [writer=G1,...] [onetime=G3,...]
```

対象を名指しするので、置かれた場所で効き、あとに続く宣言にはかかりません。カーネルの名簿を持つヘッダに書きます。

| キー | 値 |
|---|---|
| `memory` | ランタイムがそのメモリを何として知っているか: `pagecache`、`pagetable`、`slab:CACHE` |
| `fields` | (スラブだけ)各オブジェクトのうち、グループに属する部分。なければオブジェクト全体 |
| `group` | グループ(名前 1 つ) |
| `writer`、`onetime` | グループの名簿。同じグループのあとの行では省く |

`NAME` は英字、数字、`_`、`-`、`:` です。

## 守らせること

ポインタを通した書き込みの前に、コンパイルされたカーネルのコードが、書き込み先がグループに属するかをランタイムに尋ねます。ランタイムは、番地から調べます。

| メモリ | ランタイムがどう知るか |
|---|---|
| `pagecache` | そのページについてのカーネル自身の記録が、ファイルの内容を持つページだと言っている |
| `pagetable` | そのページがページテーブルのページである |
| `slab:CACHE` | 番地がそのキャッシュのオブジェクトの中にあり、(`fields=` があれば)書かれたメンバの範囲の中にある |

メモリにグループがあり、実行中の関数がそれを持たなければ、カーネルは止まります。

```
[kc2d] write to memory of group cred_identity (an object of a slab cache) at 0xffff8880... by F, which is not named by group cred_identity
```

検査がかかるのは、コンパイルされた C による書き込み、メモリの関数(`memcpy`、`memset` とその仲間。書き込み先の範囲について)、アセンブリで書かれたコピーのルーチンの呼び出し(呼ぶところで、書き込み先の範囲について)です。

読み出しは制限しません。

## バリエーション: ページキャッシュ

```c
// @tzd memory=pagecache group=pagecache writer=generic_perform_write,... onetime=...
```

ファイルの内容を持つページ(ファイルのマッピングを持つ folio。tmpfs を含む)です。無名メモリ、スラブ、ページテーブルは含みません。

書き手は、`write()` とその仲間のために、ファイルの内容を書く関数です。ページキャッシュのページを別の方法で手に入れて(読むために参照で渡された、たとえば splice するため、ある操作の入力として使うため)、そこに書く関数は、書き手の中にいないので、書き込みで止められます。

書き込みグループが作られた元の問題の、カーネル側の形がこれです。共有のキャッシュを、その書き手でないコードがその場で書き換える、という形です。

## バリエーション: ページテーブル

```c
// @tzd memory=pagetable group=pagetable writer=native_set_pte,native_set_pmd,... onetime=...
```

ページテーブルの項目を持つページです。書き手は、項目を設定・消去する関数です。ほかのものがページテーブルのページに書くと止まります。

## スラブのオブジェクト

```c
// @tzd memory=slab:cred fields=cred.uid..group_info group=cred_identity writer=prepare_creds,... onetime=...
```

`slab:CACHE` は、スラブキャッシュを、作られたときの名前(`kmem_cache_create` の最初の引数)で名指しします。そのキャッシュのオブジェクトすべてが、`fields=` があれば各オブジェクトの書かれた部分が、グループに属します。

`fields=` がなければ、オブジェクト全体がグループに入ります。汎用のコードが書くメンバ(参照カウント、リストのリンク、ロック)も含みます。たいていは広すぎるので、次のバリエーションで狭めます。

カーネルは `slab_nomerge` で動かします。1 つのキャッシュが 1 つの型のオブジェクトを持つようにするためです。

## バリエーション: メンバの範囲

```
fields=TYPE.FIRST..LAST
```

各オブジェクトの中の、構造体 `TYPE` のメンバ `FIRST` の先頭から、メンバ `LAST` の末尾までのバイトです。`FIRST` と `LAST` は同じ構造体のメンバで、`FIRST` は `LAST` よりあとではありません。

```c
// @tzd memory=slab:cred fields=cred.uid..group_info group=cred_identity writer=... onetime=...
```

各 `struct cred` の、ユーザー id とグループ id、ケーパビリティ、補助グループです。汎用のコードが書く使用カウントと RCU のリンクは、範囲の外で、グループに入りません。

範囲は、名簿を持つユニットをコンパイルするときに、カーネル自身のヘッダを使って、バイトのオフセットに直します。そのため、カーネルの設定に従います。

## バリエーション: 1 つのメンバ

```
fields=TYPE.FIELD
```

メンバ 1 つです。

```c
// @tzd memory=slab:filp fields=file.f_cred group=file_cred writer=... onetime=...
// @tzd memory=slab:files_cache fields=files_struct.fdt group=files_table writer=... onetime=...
```

## バリエーション: 名前のない構造体のメンバと入れ子の道筋

`TYPE` の中の、名前のない構造体・共用体のメンバは、C での書き方と同じく、道筋なしで名指しします。

```c
// @tzd memory=slab:mm_struct fields=mm_struct.task_size..pgd group=mm_top writer=... onetime=...
```

(`struct mm_struct` のメンバは、名前のない構造体の中にあります。直接のメンバであるかのように名指しします。)

それ自体が構造体であるメンバの中の範囲には、道筋で届きます。

```c
// @tzd memory=slab:shmem_inode_cache fields=shmem_inode_info.vfs_inode.i_mode..i_gid group=inode_owner
```

`TYPE.a.b..c` は、`TYPE` のメンバ `a` である構造体の、メンバ `b` からメンバ `c` までです。範囲の両端は、同じ構造体の中にあります。両端が別の構造体にある範囲は、コンパイルエラーです。

## バリエーション: 1 つのキャッシュに複数のグループ

1 つのキャッシュは、それぞれ自分のメンバの範囲を持つ、複数のグループを持てます。

```c
// @tzd memory=slab:task_struct fields=task_struct.pid..tgid       group=task_ids    writer=... onetime=...
// @tzd memory=slab:task_struct fields=task_struct.real_parent..parent group=task_family writer=... onetime=...
// @tzd memory=slab:task_struct fields=task_struct.signal..sighand group=task_signal writer=... onetime=...
```

範囲ごとに書き手がいます。タスクの親を設定してよい関数が、それによって、タスクの id を設定してよくなることはありません。

決まり: メモリの 1 つの部分に、1 つのグループ。同じ `memory=` と `fields=` をもう一度書くなら、同じグループでなければなりません。

## バリエーション: 1 つのグループを複数のキャッシュに

1 つの型のオブジェクトが、複数のキャッシュに入っていることがあります(ファイルシステムごとの inode の構造体に埋め込まれた `inode`)。そのとき、1 つのグループは、キャッシュごとに 1 行を持ちます。最初の行が名簿を書き、ほかの行は省きます。

```c
// @tzd memory=slab:inode_cache        fields=inode.i_mode..i_gid                       group=inode_owner writer=... onetime=...
// @tzd memory=slab:proc_inode_cache   fields=proc_inode.vfs_inode.i_mode..i_gid        group=inode_owner
// @tzd memory=slab:shmem_inode_cache  fields=shmem_inode_info.vfs_inode.i_mode..i_gid  group=inode_owner
// @tzd memory=slab:sock_inode_cache   fields=socket_alloc.vfs_inode.i_mode..i_gid      group=inode_owner
```

行を書いていないキャッシュは、グループに入りません。あとで足したファイルシステムには、そのための行が要ります。書き忘れはエラーではありません。そのファイルシステムのオブジェクトが検査されないだけです。

`fields=` だけが違う行も同じです。1 つのオブジェクトの離れた 2 つの範囲を、1 つのグループに入れられます。

## アロケータは onetime に

新しいオブジェクトには、スラブのアロケータが書きます(空きのポインタ、解放のときの消去、最初のクリア)。オブジェクト全体は `memcpy` でコピーされます。これらの関数は、資格情報やタスクの構造体の書き手ではありません。`onetime=` に、1 段ずつ書きます。グループを持つ関数が割り当て・解放・コピーをしている間だけ、グループのオブジェクトに書けるようにするためです。

```
onetime=kmem_cache_alloc_noprof,slab_alloc_node,__slab_alloc_node,new_slab,allocate_slab,setup_object,...,memset,memcpy
```

[1 回の呼び出しの許可](onetime.md) を参照。グループを持たない関数がした割り当ては、アロケータがオブジェクトのグループの部分に書くところで止まります。これは意図したものです。グループのオブジェクトを作り、壊すのは、グループの書き手だけです。

## 制約

- カーネルモードだけです。ユーザープログラムでは、`memory=` はコンパイルエラーです。
- `memory=` の行は、[名簿を持つユニット](unit-groups.md)で読まれます。ほかのユニットは、自分の関数に名前を付けるだけです。
- `TYPE` は、そのユニットで完全な構造体・共用体でなければなりません。そのユニットは、名指しされた型を定義するカーネルのヘッダを取り込みます。
- `TYPE` の構造体全体の `memcpy` や代入は、渡された大きさが何であれ、すべてのメンバへの書き込みと数えます。
- initcall が作るキャッシュのオブジェクトは、キャッシュができたときからではなく、その initcall のレベルの終わりから検査されます。
- 一度も存在しないキャッシュの名前は、起動時に(device の initcall のあとで)カーネルを止めます。綴りを間違えた名前が、黙って無視されることはありません。
- `memory=` の行の数と、スラブの範囲の数は、コンパイラとランタイムの表で決まる上限があります。
- 同じ型の、静的に割り当てられたオブジェクト(`init_task`、`init_cred`)は、スラブのオブジェクトではなく、`slab:` の行はかかりません。
- 範囲には、汎用のコードが書くバイトを含められません。特に、共用体を通して汎用のリンクとバイトを共有するメンバ(ほかのメンバに重ねて置かれ、オブジェクトが解放を待つ間に使われる RCU のヘッド)は、グループに入れられません。無関係な呼び出し側の RCU のコードが、そのバイトに書くからです。そういうメンバは、範囲から外します。

## エラーと停止

| メッセージ | 原因 |
|---|---|
| `a @tzd memory= annotation is memory=NAME group=G writer=G1,G2 onetime=G3, with fields=TYPE.FIRST..LAST for a part of each object` | 形が崩れている |
| `@tzd memory= names memory of the kernel runtime: kernel mode only` | ユーザープログラムで使った |
| `memory M belongs to group G: one memory, one group` | 同じメモリと fields に、別のグループ |
| `... knows no complete struct or union with these members, both in the same struct` | `fields=` が、ユニットの知らない型やメンバを名指ししている。または両端が別の構造体にある |
| `too many @tzd memory= annotations` | |
| (起動時)キャッシュの名前を挙げた停止 | `slab:CACHE` が、存在しないキャッシュを名指ししている |
| (実行時)`[kc2d] write to memory of group G (...) at ADDRESS by F, which is not named by group G` | グループを持たない関数による書き込み |

## グループの足し方

1. 前回のビルドの記録から、対象のメンバに書く関数を数えます。
2. `memory=` の行を書きます。正規の書き手を `writer=` に、アロケータの連なりを `onetime=` に書きます。
3. 既存のオブジェクトに対して探索(`bin/tzd-flow --all --why`)を走らせます。範囲に書くのに名前がない関数が、すべて挙がります。1 つずつ、書き手なのか、不具合なのかを判断します。
4. ビルドし直します。ビルドは、厳格モードの探索で終わります。名前のない関数は報告され、探索が追えない場所は、明示するまでビルドを失敗させます([kept=](kept.md))。
5. 起動します。自作の検査が、名前のない関数から範囲に書き、止められなければなりません。正規の経路は動かなければなりません。

名簿は、起動して止まるのを待つのではなく、ソースを探索して仕上げます。
