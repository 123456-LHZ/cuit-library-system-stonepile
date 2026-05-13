/*
 * 模块：数据统计与排行榜
 * 说明：借阅量 TopN、读者/图书维度统计等（堆上小顶堆辅助选取 Top K）。
 */
#include "data_stats.h"
#include "data.h"
#include "book.h"
#include <stdlib.h>
#include <stdio.h>
#include "globals.h"
#include "common.h"
#include "account.h"
#include "borrow.h"
typedef struct{
   const void *data;
   double key;
} StatsHeapNode;
static void quick_sort_desc(StatsHeapNode *heap, int left, int right){
    if(left>=right)
        return;
    int i=left,j=right;
    StatsHeapNode pivot=heap[left];
    while(i<j){
        while(i<j&&heap[j].key<=pivot.key){
            j--;
        }
        heap[i]=heap[j];
        while(i<j&&heap[i].key>=pivot.key){
            i++;
        }
        heap[j]=heap[i];
    }
    heap[i]=pivot;
    quick_sort_desc(heap,left,i-1);
    quick_sort_desc(heap,i+1,right);
}
static void adjust_min_heap_down(StatsHeapNode *heap, int size, int parent){
    StatsHeapNode temp = heap[parent];
    int child=2*parent+1;
    while(child<size){
        if(child+1<size&&heap[child+1].key<heap[child].key){
            child++;
        }
        if(temp.key>=heap[child].key){
            break;
        }
        heap[parent]=heap[child];
        parent=child;
        child=2*parent+1;
    }
    heap[parent]=temp;
}
static void adjust_min_heap_up(StatsHeapNode *heap, int child)
{
    StatsHeapNode temp = heap[child];
    while (child > 0) {
        int parent = (child - 1) / 2;
        if (heap[parent].key <= temp.key) {
            break;
        }
        heap[child] = heap[parent];
        child = parent;
    }
    heap[child] = temp;
}

static void stats_heap_keep_top(StatsHeapNode *heap, int *heap_size, int limit, const void *data, double key)
{
    if (limit <= 0) {
        return;
    }
    if (*heap_size < limit) {
        heap[*heap_size].data = data;
        heap[*heap_size].key = key;
        adjust_min_heap_up(heap, *heap_size);
        (*heap_size)++;
    } else if (key > heap[0].key) {
        heap[0].data = data;
        heap[0].key = key;
        adjust_min_heap_down(heap, *heap_size, 0);
    }
}
static void show_top_borrowed_books(int n){
    if(book_head==NULL){
        common_style_println(COMMON_STYLE_HINT, "暂无图书数据");
        return;
    }
    if(n<=0){
        n=10;
    }
    if(n>book_count){
        common_style_println(COMMON_STYLE_WARNING, "图书数量不足，最多显示%d本", book_count);
        n=book_count;
    }
    int heap_size=0;
    Book *current_book = book_head;
    StatsHeapNode *heap = (StatsHeapNode *)malloc(n * sizeof(StatsHeapNode));
    if (heap == NULL) {
        common_style_println(COMMON_STYLE_ERROR, "内存不足，无法生成排行榜。");
        return;
    }
    while(current_book!=NULL){
        stats_heap_keep_top(heap, &heap_size, n, current_book, (double)current_book->borrow_count);
        current_book=current_book->next;
    }
    quick_sort_desc(heap,0,heap_size-1);
    printf("======= 热门图书排行榜 =======\n");
    {
        int widths[] = {4, 4, 8};
        common_update_table_width(&widths[0], "排名");
        common_update_table_width(&widths[1], "书名");
        common_update_table_width(&widths[2], "借阅次数");
        for (int i = 0, rank = 1; i < heap_size; i++, rank++) {
            common_update_table_width_int(&widths[0], rank);
            common_update_table_width(&widths[1], ((Book *)heap[i].data)->title);
            common_update_table_width_int(&widths[2], (int)heap[i].key);
        }
        common_table_border(widths, 3, "┌", "┬", "┐");
        printf("│"); common_table_cell("排名", widths[0]); common_table_cell("书名", widths[1]); common_table_cell("借阅次数", widths[2]); printf("\n");
        common_table_border(widths, 3, "├", "┼", "┤");
        for(int i = 0, rank = 1; i < heap_size; i++, rank++){
            char rbuf[16];
            char kbuf[16];
            const char *row[3];
            snprintf(rbuf, sizeof(rbuf), "%d", rank);
            snprintf(kbuf, sizeof(kbuf), "%d", (int)heap[i].key);
            row[0] = rbuf;
            row[1] = ((Book *)heap[i].data)->title;
            row[2] = kbuf;
            common_table_row_wrapped(3, row, widths);
        }
        common_table_border(widths, 3, "└", "┴", "┘");
    }
    free(heap);
}
static void show_category_stats(void) {
    int category_book_kinds[8] = {0};
    int category_total_copies[8] = {0};
    int category_borrowed_copies[8] = {0};
    Book *current_book = book_head;
    const char *category_names[] = {"未分类","文学","科技","历史","艺术","教育","经济","其他"};

    while (current_book) {
        int category_index = (int)current_book->category;
        if (category_index < 0 || category_index >= 8) {
            category_index = 0;
        }
        category_book_kinds[category_index]++;
        category_total_copies[category_index] += current_book->total;
        category_borrowed_copies[category_index] += current_book->borrowed;
        current_book = current_book->next;
    }

    {
        int widths_cat[] = {8, 6, 6, 6, 6};
        char n1[16], n2[16], n3[16], n4[16];
        int ci;
        common_update_table_width(&widths_cat[0], "分类");
        common_update_table_width(&widths_cat[1], "种数");
        common_update_table_width(&widths_cat[2], "总册");
        common_update_table_width(&widths_cat[3], "外借");
        common_update_table_width(&widths_cat[4], "在馆");
        for (ci = 0; ci < 8; ci++) {
            if (!category_book_kinds[ci]) {
                continue;
            }
            snprintf(n1, sizeof(n1), "%d", category_book_kinds[ci]);
            snprintf(n2, sizeof(n2), "%d", category_total_copies[ci]);
            snprintf(n3, sizeof(n3), "%d", category_borrowed_copies[ci]);
            snprintf(n4, sizeof(n4), "%d", category_total_copies[ci] - category_borrowed_copies[ci]);
            common_update_table_width(&widths_cat[0], category_names[ci]);
            common_update_table_width(&widths_cat[1], n1);
            common_update_table_width(&widths_cat[2], n2);
            common_update_table_width(&widths_cat[3], n3);
            common_update_table_width(&widths_cat[4], n4);
        }
        common_table_border(widths_cat, 5, "┌", "┬", "┐");
        {
            const char *hdr[] = { "分类", "种数", "总册", "外借", "在馆" };
            common_table_row_wrapped(5, hdr, widths_cat);
        }
        common_table_border(widths_cat, 5, "├", "┼", "┤");
        for (ci = 0; ci < 8; ci++) {
            const char *row[5];
            if (!category_book_kinds[ci]) {
                continue;
            }
            snprintf(n1, sizeof(n1), "%d", category_book_kinds[ci]);
            snprintf(n2, sizeof(n2), "%d", category_total_copies[ci]);
            snprintf(n3, sizeof(n3), "%d", category_borrowed_copies[ci]);
            snprintf(n4, sizeof(n4), "%d", category_total_copies[ci] - category_borrowed_copies[ci]);
            row[0] = category_names[ci];
            row[1] = n1;
            row[2] = n2;
            row[3] = n3;
            row[4] = n4;
            common_table_row_wrapped(5, row, widths_cat);
        }
        common_table_border(widths_cat, 5, "└", "┴", "┘");
    }

    printf("\n各分类图书明细：\n");
    for (int category_index = 0; category_index < 8; category_index++) {
        if (!category_book_kinds[category_index]) {
            continue;
        }

        printf("\n[%s]（%d种）\n", category_names[category_index], category_book_kinds[category_index]);
        {
            int widths[] = {4, 4, 4, 6, 4, 4, 4};
            common_update_table_width(&widths[0], "ISBN");
            common_update_table_width(&widths[1], "书名");
            common_update_table_width(&widths[2], "作者");
            common_update_table_width(&widths[3], "出版社");
            common_update_table_width(&widths[4], "总册");
            common_update_table_width(&widths[5], "外借");
            common_update_table_width(&widths[6], "在馆");
            current_book = book_head;
            while (current_book) {
                int current_category = (int)current_book->category;
                if (current_category < 0 || current_category >= 8) {
                    current_category = 0;
                }
                if (current_category == category_index) {
                    common_update_table_width(&widths[0], current_book->isbn);
                    common_update_table_width(&widths[1], current_book->title);
                    common_update_table_width(&widths[2], current_book->author);
                    common_update_table_width(&widths[3], current_book->publisher);
                    common_update_table_width_int(&widths[4], current_book->total);
                    common_update_table_width_int(&widths[5], current_book->borrowed);
                    common_update_table_width_int(&widths[6], current_book->total - current_book->borrowed);
                }
                current_book = current_book->next;
            }
            common_table_border(widths, 7, "┌", "┬", "┐");
            printf("│");
            common_table_cell("ISBN", widths[0]);
            common_table_cell("书名", widths[1]);
            common_table_cell("作者", widths[2]);
            common_table_cell("出版社", widths[3]);
            common_table_cell("总册", widths[4]);
            common_table_cell("外借", widths[5]);
            common_table_cell("在馆", widths[6]);
            printf("\n");
            common_table_border(widths, 7, "├", "┼", "┤");
            current_book = book_head;
            while (current_book) {
                int current_category = (int)current_book->category;
                if (current_category < 0 || current_category >= 8) {
                    current_category = 0;
                }
                if (current_category == category_index) {
                    char s4[16], s5[16], s6[16];
                    const char *row[7];
                    snprintf(s4, sizeof(s4), "%d", current_book->total);
                    snprintf(s5, sizeof(s5), "%d", current_book->borrowed);
                    snprintf(s6, sizeof(s6), "%d", current_book->total - current_book->borrowed);
                    row[0] = current_book->isbn;
                    row[1] = current_book->title;
                    row[2] = current_book->author;
                    row[3] = current_book->publisher;
                    row[4] = s4;
                    row[5] = s5;
                    row[6] = s6;
                    common_table_row_wrapped(7, row, widths);
                }
                current_book = current_book->next;
            }
            common_table_border(widths, 7, "└", "┴", "┘");
        }
    }
}
static void show_monthly_heat(void)
{
    if (borrow_record_head == NULL || borrow_record_count <= 0) {
        common_style_println(COMMON_STYLE_HINT, "暂无借阅记录。");
        return;
    }
    int months[12] = {0};
    BorrowRecord *p = borrow_record_head;
    while (p != NULL) {
        struct tm *tm_buf = localtime(&p->borrow_time);
        if (tm_buf != NULL) {
            months[tm_buf->tm_mon]++;
        }
        p = p->next;
    }
    int max_count = 0;
    for (int i = 0; i < 12; i++) {
        if (months[i] > max_count) max_count = months[i];
    }
    printf("\n========== 每月借阅热度 ==========\n");
    for (int i = 0; i < 12; i++) {
        printf("%2d月：%4d 次  ", i + 1, months[i]);
        int bar_len = (max_count > 0) ? (months[i] * 40 / max_count) : 0;
        for (int j = 0; j < bar_len; j++) {
            putchar('*');
        }
        putchar('\n');
    }
    printf("===================================\n");
}
static void show_top_fine_readers(int n){
    if(account_head==NULL||account_count<=0){
        return ;
    }
    if(n<=0){
        n=10;
    }
    if(n>account_count){
        common_style_println(COMMON_STYLE_WARNING, "账户数量不足，最多显示%d个人、", account_count);
        n=account_count;
    }
    int heap_size = 0;
    Account *current_account = account_head;
    StatsHeapNode *heap = (StatsHeapNode *)malloc(n * sizeof(StatsHeapNode));
    if (heap == NULL) {
        common_style_println(COMMON_STYLE_ERROR, "内存不足，无法生成排行榜。");
        return;
    }
    while(current_account!=NULL){
        stats_heap_keep_top(heap, &heap_size, n, current_account, current_account->fine);
        current_account=current_account->next;
    }
    quick_sort_desc(heap,0,heap_size-1);
    printf("======= 逾期罚款排行榜 =======\n");
    {
        int widths[] = {4, 6, 8};
        common_update_table_width(&widths[0], "排名");
        common_update_table_width(&widths[1], "用户名");
        common_update_table_width(&widths[2], "罚款金额");
        for (int i = 0, rank = 1; i < heap_size; i++, rank++) {
            common_update_table_width_int(&widths[0], rank);
            common_update_table_width(&widths[1], ((Account *)heap[i].data)->username);
            common_update_table_width_double(&widths[2], heap[i].key);
        }
        common_table_border(widths, 3, "┌", "┬", "┐");
        printf("│"); common_table_cell("排名", widths[0]); common_table_cell("用户名", widths[1]); common_table_cell("罚款金额", widths[2]); printf("\n");
        common_table_border(widths, 3, "├", "┼", "┤");
        for(int i = 0, rank = 1; i < heap_size; i++, rank++){
            char rbuf[16];
            char fbuf[48];
            const char *row[3];
            snprintf(rbuf, sizeof(rbuf), "%d", rank);
            snprintf(fbuf, sizeof(fbuf), "%.2f", heap[i].key);
            row[0] = rbuf;
            row[1] = ((Account *)heap[i].data)->username;
            row[2] = fbuf;
            common_table_row_wrapped(3, row, widths);
        }
        common_table_border(widths, 3, "└", "┴", "┘");
    }
    free(heap);
}
static void show_active_readers(int n)
{
    if (account_head == NULL || account_count == 0) {
        common_style_println(COMMON_STYLE_HINT, "暂无读者数据。");
        return;
    }
    if(n<=0){
        n=10;
    }
    if(n>account_count){
        common_style_println(COMMON_STYLE_WARNING, "账户数量不足，最多显示%d个人", account_count);
        n=account_count;
    }
    int heap_size = 0;
    Account *current_account = account_head;
    StatsHeapNode *heap = (StatsHeapNode *)malloc(n * sizeof(StatsHeapNode));
    if (heap == NULL) {
        common_style_println(COMMON_STYLE_ERROR, "内存不足，无法生成排行榜。");
        return;
    }
    while(current_account!=NULL){
        stats_heap_keep_top(heap, &heap_size, n, current_account, (double)current_account->total_borrow_count);
        current_account=current_account->next;
    }
    quick_sort_desc(heap, 0, heap_size - 1);
    printf("\n========== 读者活跃度 TOP%d ==========\n", heap_size);
    {
        int widths[] = {4, 6, 8};
        common_update_table_width(&widths[0], "排名");
        common_update_table_width(&widths[1], "用户名");
        common_update_table_width(&widths[2], "累计借阅");
        for (int i = 0; i < heap_size; i++) {
            Account *acc = (Account *)heap[i].data;
            common_update_table_width_int(&widths[0], i + 1);
            common_update_table_width(&widths[1], acc->username);
            common_update_table_width_int(&widths[2], acc->total_borrow_count);
        }
        common_table_border(widths, 3, "┌", "┬", "┐");
        printf("│"); common_table_cell("排名", widths[0]); common_table_cell("用户名", widths[1]); common_table_cell("累计借阅", widths[2]); printf("\n");
        common_table_border(widths, 3, "├", "┼", "┤");
        for (int i = 0; i < heap_size; i++) {
            Account *acc = (Account *)heap[i].data;
            char rbuf[16];
            char cbuf[16];
            const char *row[3];
            snprintf(rbuf, sizeof(rbuf), "%d", i + 1);
            snprintf(cbuf, sizeof(cbuf), "%d", acc->total_borrow_count);
            row[0] = rbuf;
            row[1] = acc->username;
            row[2] = cbuf;
            common_table_row_wrapped(3, row, widths);
        }
        common_table_border(widths, 3, "└", "┴", "┘");
    }
    free(heap);
}
static void show_unpopular_books(void){
    Book *p;
    int count = 0;
    int idx;
    int widths[] = {4, 10, 12, 10, 10, 8, 6, 8};
    if (book_head == NULL || book_count == 0) {
        common_style_println(COMMON_STYLE_HINT, "暂无图书数据。");
        return;
    }
    printf("\n========== 滞销图书（借阅次数为0）==========\n");
    common_update_table_width(&widths[0], "序号");
    common_update_table_width(&widths[1], "ISBN");
    common_update_table_width(&widths[2], "书名");
    common_update_table_width(&widths[3], "作者");
    common_update_table_width(&widths[4], "出版社");
    common_update_table_width(&widths[5], "分类");
    common_update_table_width(&widths[6], "馆藏总数");
    common_update_table_width(&widths[7], "累计借出次");
    p = book_head;
    while (p != NULL) {
        if (p->borrow_count == 0) {
            count++;
            common_update_table_width_int(&widths[0], count);
            common_update_table_width(&widths[1], p->isbn);
            common_update_table_width(&widths[2], p->title);
            common_update_table_width(&widths[3], p->author);
            common_update_table_width(&widths[4], p->publisher);
            common_update_table_width(&widths[5], book_category_name(p->category));
            common_update_table_width_int(&widths[6], p->total);
            common_update_table_width_int(&widths[7], p->borrow_count);
        }
        p = p->next;
    }
    if (count == 0) {
        common_style_println(COMMON_STYLE_HINT, "所有图书均被借阅过，无滞销图书。");
        printf("==========================================\n");
        return;
    }
    p = book_head;
    idx = 0;
    common_table_border(widths, 8, "┌", "┬", "┐");
    printf("│");
    common_table_cell("序号", widths[0]);
    common_table_cell("ISBN", widths[1]);
    common_table_cell("书名", widths[2]);
    common_table_cell("作者", widths[3]);
    common_table_cell("出版社", widths[4]);
    common_table_cell("分类", widths[5]);
    common_table_cell("馆藏总数", widths[6]);
    common_table_cell("累计借出次", widths[7]);
    printf("\n");
    common_table_border(widths, 8, "├", "┼", "┤");
    while (p != NULL) {
        if (p->borrow_count == 0) {
            char ix[16];
            char tot[16], bct[16];
            const char *row[8];
            idx++;
            snprintf(ix, sizeof(ix), "%d", idx);
            snprintf(tot, sizeof(tot), "%d", p->total);
            snprintf(bct, sizeof(bct), "%d", p->borrow_count);
            row[0] = ix;
            row[1] = p->isbn;
            row[2] = p->title;
            row[3] = p->author;
            row[4] = p->publisher;
            row[5] = book_category_name(p->category);
            row[6] = tot;
            row[7] = bct;
            common_table_row_wrapped(8, row, widths);
        }
        p = p->next;
    }
    common_table_border(widths, 8, "└", "┴", "┘");
    common_style_println(COMMON_STYLE_SUCCESS, "共 %d 本图书未被借阅。", count);
    printf("==========================================\n");
}
/* 列出全部图书：管理端入口见完整表；基础入口（admin_table=0）只见书目 + 彩色「可借阅 / 暂无可借」 */
int list_books(int admin_table)
{
    Book *current = book_head;
    int count = 0;
    int widths[9] = {4, 4, 4, 4, 6, 4, 4, 4, 4};
    int admin_view = (admin_table != 0);
    int ncols = admin_view ? 9 : 6;

    printf("================== 图书列表 ==================\n");
    if (current == NULL) {
        common_style_println(COMMON_STYLE_HINT, "（暂无图书）");
        return ERR_OK;
    }
    if (admin_view) {
        common_update_table_width(&widths[0], "序号");
        common_update_table_width(&widths[1], "ISBN");
        common_update_table_width(&widths[2], "书名");
        common_update_table_width(&widths[3], "作者");
        common_update_table_width(&widths[4], "出版社");
        common_update_table_width(&widths[5], "分类");
        common_update_table_width(&widths[6], "馆藏总数");
        common_update_table_width(&widths[7], "外借在册");
        common_update_table_width(&widths[8], "累计借出次");
    } else {
        common_update_table_width(&widths[0], "ISBN");
        common_update_table_width(&widths[1], "书名");
        common_update_table_width(&widths[2], "作者");
        common_update_table_width(&widths[3], "出版社");
        common_update_table_width(&widths[4], "分类");
        common_update_table_width(&widths[5], "借阅状态");
        common_update_table_width(&widths[5], "暂无可借");
    }
    while (current != NULL) {
        count++;
        if (admin_view) {
            common_update_table_width_int(&widths[0], count);
            common_update_table_width(&widths[1], current->isbn);
            common_update_table_width(&widths[2], current->title);
            common_update_table_width(&widths[3], current->author);
            common_update_table_width(&widths[4], current->publisher);
            common_update_table_width(&widths[5], book_category_name(current->category));
            common_update_table_width_int(&widths[6], current->total);
            common_update_table_width_int(&widths[7], current->borrowed);
            common_update_table_width_int(&widths[8], current->borrow_count);
        } else {
            common_update_table_width(&widths[0], current->isbn);
            common_update_table_width(&widths[1], current->title);
            common_update_table_width(&widths[2], current->author);
            common_update_table_width(&widths[3], current->publisher);
            common_update_table_width(&widths[4], book_category_name(current->category));
        }
        current = current->next;
    }
    current = book_head;
    count = 0;
    common_table_border(widths, ncols, "┌", "┬", "┐");
    printf("│");
    if (admin_view) {
        common_table_cell("序号", widths[0]);
        common_table_cell("ISBN", widths[1]);
        common_table_cell("书名", widths[2]);
        common_table_cell("作者", widths[3]);
        common_table_cell("出版社", widths[4]);
        common_table_cell("分类", widths[5]);
        common_table_cell("馆藏总数", widths[6]);
        common_table_cell("外借在册", widths[7]);
        common_table_cell("累计借出次", widths[8]);
    } else {
        common_table_cell("ISBN", widths[0]);
        common_table_cell("书名", widths[1]);
        common_table_cell("作者", widths[2]);
        common_table_cell("出版社", widths[3]);
        common_table_cell("分类", widths[4]);
        common_table_cell("借阅状态", widths[5]);
    }
    printf("\n");
    common_table_border(widths, ncols, "├", "┼", "┤");
    while (current != NULL) {
        char s0[16], s6[16], s7[16], s8[16];
        const char *row[9];
        count++;
        if (admin_view) {
            snprintf(s0, sizeof(s0), "%d", count);
            snprintf(s6, sizeof(s6), "%d", current->total);
            snprintf(s7, sizeof(s7), "%d", current->borrowed);
            snprintf(s8, sizeof(s8), "%d", current->borrow_count);
            row[0] = s0;
            row[1] = current->isbn;
            row[2] = current->title;
            row[3] = current->author;
            row[4] = current->publisher;
            row[5] = book_category_name(current->category);
            row[6] = s6;
            row[7] = s7;
            row[8] = s8;
            common_table_row_wrapped(ncols, row, widths);
        } else {
            int avail = current->total - current->borrowed;
            if (avail < 0)
                avail = 0;
            printf("│");
            printf(" ");
            common_print_field(current->isbn, widths[0]);
            printf(" │");
            printf(" ");
            common_print_field(current->title, widths[1]);
            printf(" │");
            printf(" ");
            common_print_field(current->author, widths[2]);
            printf(" │");
            printf(" ");
            common_print_field(current->publisher, widths[3]);
            printf(" │");
            printf(" ");
            common_print_field(book_category_name(current->category), widths[4]);
            printf(" │");
            printf(" ");
            common_print_borrow_availability_field(avail, widths[5]);
            printf(" │\n");
        }
        current = current->next;
    }
    common_table_border(widths, ncols, "└", "┴", "┘");
    if (admin_view)
        common_style_println(COMMON_STYLE_HINT, "共 %d 本图书", count);
    else {
        common_style_println(COMMON_STYLE_HINT, "共 %d 本图书。", count);
        printf("图例：");
        common_style_begin(COMMON_STYLE_SUCCESS);
        printf("可借阅");
        common_style_end();
        printf(" = 当前在馆尚有可借册；");
        common_style_begin(COMMON_STYLE_ERROR);
        printf("暂无可借");
        common_style_end();
        printf(" = 当前无在馆可借。\n");
    }
    return count;
}
static void data_stats_handle_choice(int choice)
{
    Account *user = account_get_current_user();
    switch (choice) {
    case 1:
        show_top_borrowed_books(10);
        common_wait_for_continue(NULL);
        break;
    case 2:
        show_category_stats();
        common_wait_for_continue(NULL);
        break;
    case 3:
        show_monthly_heat();
        common_wait_for_continue(NULL);
        break;
    case 4:
        show_unpopular_books();
        common_wait_for_continue(NULL);
        break;
    case 5:
        if (check_account_status(user, 1) != ERR_OK) {
            common_print_error("需要管理员权限，请先以管理员登录。");
            common_wait_for_continue(NULL);
            break;
        }
        admin_borrow_stats();
        common_wait_for_continue(NULL);
        break;
    case 6:
        if (check_account_status(user, 1) != ERR_OK) {
            common_print_error("需要管理员权限，请先以管理员登录。");
            common_wait_for_continue(NULL);
            break;
        }
        show_active_readers(10);
        common_wait_for_continue(NULL);
        break;
    case 7:
        if (check_account_status(user, 1) != ERR_OK) {
            common_print_error("需要管理员权限，请先以管理员登录。");
            common_wait_for_continue(NULL);
            break;
        }
        show_top_fine_readers(10);
        common_wait_for_continue(NULL);
        break;
    default:
        common_style_println(COMMON_STYLE_WARNING, "输入错误，请重新输入。");
        common_wait_for_continue(NULL);
        break;
    }
}

/*************************************************
  Function:       data_stats_menu
  Description:   管理员数据统计入口：热门书、分类、月度热度、滞销、概览与排行等。
  Others:         无管理员权限时红字提示并仅单次停驻，不进入循环。
*************************************************/
void data_stats_menu(void)
{
    Account *user = account_get_current_user();
    if (check_account_status(user, 1) != ERR_OK) {
        common_print_error("需要管理员权限，请先以管理员登录后再使用数据统计管理。");
        common_wait_for_continue(NULL);
        return;
    }

    while (1) {
        common_print_title("数据统计管理");
        common_print_menu_item(1, "热门图书排行榜");
        common_print_menu_item(2, "图书分类统计");
        common_print_menu_item(3, "每月借阅热度");
        common_print_menu_item(4, "滞销图书列表");
        common_print_menu_item(5, "借阅概览（管理员）");
        common_print_menu_item(6, "读者活跃度排行（管理员）");
        common_print_menu_item(7, "罚款排行榜（管理员）");
        common_print_menu_exit("返回主菜单");
        common_print_menu_end();
        common_print_menu_tip("项 5-7 为敏感管理数据，仅限管理员；无权限时会红字提示。[0]=返回");
        int c = input_int("请选择你要进行的操作（0-7）：", 0, 7, "输入错误，请输入 0-7。");
        if (c == 0)
            return;
        data_stats_handle_choice(c);
    }
}