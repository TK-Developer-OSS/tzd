/* Integration test 1, kept as a memento: a plain C "PoC" written by another
   AI (Gemini) from the README alone, meant to show what TzD stops.  The code
   is kept as written; only the statements it left commented out as "this
   stops" are put under #ifdef T_* so that each can be run.  What fails here
   is what TzD lacks, not something to edit away.

   tzd-case: base       0    gap
   tzd-case: cast       134  gap  -DT_CAST
   tzd-case: group_ptr  134  gap  -DT_GROUP_PTR
   tzd-case: uaf        134  gap  -DT_UAF
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_BUF 256

struct FileContext {
    size_t len;
    // void* メンバにはポインタの階層と型を注釈（キャスト時の型ID不一致で即停止）
    // @tzd type=ptr,char
    void *raw_data;
};

// 書き込みグループ（Write group）の指定：
// この共有バッファには「load_text_safely」関数からしか書き込めない。
// 他の関数がポインタを受け取って書き込もうとすると、コンパイルエラーまたは実行時即停止（exit 134）になる。
// @tzd group=secret_text writer=load_text_safely
static char shared_vault[MAX_BUF];

// 許可された唯一の書き込み関数
void load_text_safely(const char *filename, struct FileContext *ctx) {
    FILE *fp = fopen(filename, "rb");
    if (!fp) return;

    // ヒープ確保（TzDの16バイト単位ヒープマップで「未書き込み」状態としてマークされる）
    char *heap_buf = (char *)malloc(MAX_BUF);
    if (!heap_buf) {
        fclose(fp);
        return;
    }

    // 意地悪その1：ファイルサイズより大きい読み取りやポインタ演算をしても、
    // 境界テーブル（256バイト上限）を超えた瞬間に exit 134 で即停止する
    size_t n = fread(heap_buf, 1, MAX_BUF - 1, fp);
    heap_buf[n] = '\0';
    fclose(fp);

    // 意地悪その2：もし n バイト目より後ろ（一度も書き込まれていないヒープ領域）を
    // ポインタをずらして読もうとすると、ヒープマップの「未書き込みビット」に引っかかり即停止！
    char *p = heap_buf;
    char *end = heap_buf + n;
    size_t i = 0;
    while (p <= end && i < MAX_BUF) {
        // 許可された関数内なので shared_vault への書き込みが通る
        shared_vault[i++] = *p++;
    }

    // void* への格納時に「char* 型である」という型IDが記録される
    ctx->raw_data = heap_buf;
    ctx->len = n;
}

// 書き込み権限を持たない別の関数（意地悪な改ざん・誤用テスト）
void evil_or_buggy_reader(struct FileContext *ctx) {
    // 1. 読み取りは許可される（普通のCポインタとして扱える）
    char *view = (char *)ctx->raw_data; // 型IDチェックを通過
    printf("Read: %s\n", view);

    // 2. もし間違った型（int* など）にキャストしてアクセスしようとすると型ID不一致で即停止！
#ifdef T_CAST
    int *wrong_type = (int *)ctx->raw_data; // -> 実行時エラー（exit 134）
    printf("%d\n", *wrong_type);
#endif

    // 3. もしこの関数が shared_vault に書き込もうとすると、
    //    writer=load_text_safely 以外の書き込みなので即停止（またはコンパイルエラー）！
#ifdef T_GROUP_PTR
    char *sneaky = shared_vault;
    sneaky[0] = 'X'; // -> 実行時即停止（exit 134）
#endif

    // 4. ここで解放すると、ヒープマップが「解放済み」になり、アドレスも二度と再利用されない
    free(ctx->raw_data);

    // 5. Use-After-Free：解放後にポインタ経由で1バイトでも読もうとすると即停止！
#ifdef T_UAF
    printf("%c\n", view[0]); // -> 実行時即停止（exit 134）
#endif
}

int main(void) {
    struct FileContext ctx = {0, NULL};
    load_text_safely("text.txt", &ctx);
    if (ctx.raw_data) {
        evil_or_buggy_reader(&ctx);
    }
    return 0;
}
