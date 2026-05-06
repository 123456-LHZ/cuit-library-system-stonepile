#include "data_stats.h"
#include "data.h"
#include <stdlib.h>
#include <stdio.h>
#include "globals.h"
#include "common.h"
#include "account.h"
#include "read.h"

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
static void show_top_borrowed_books(int n){
    if(book_head==NULL){
        printf("暂无图书数据\n");
        return;
    }
    if(n<=0){
        n=10;
    }
    if(n>book_count){
        printf("图书数量不足，最多显示%d本\n",book_count);
        n=book_count;
    }
    int heap_size=0;
    Book *current_book = book_head;
    StatsHeapNode *heap = (StatsHeapNode *)malloc(n * sizeof(StatsHeapNode));
    if (heap == NULL) {
        printf("内存不足，无法生成排行榜。\n");
        return;
    }
    while(current_book!=NULL){
        if(heap_size<n){
            heap[heap_size].data=current_book;
            heap[heap_size].key=current_book->borrowe_count;
            heap_size++;
            if(heap_size==n){
                adjust_min_heap_down(heap,heap_size,0);
            }
        }else{
            if(current_book->borrowe_count>heap[0].key){
                heap[0].data=current_book;
                heap[0].key=current_book->borrowe_count;
                adjust_min_heap_down(heap,heap_size,0);
            }
        }
        current_book=current_book->next;
    }
    quick_sort_desc(heap,0,heap_size-1);
    printf("======= 热门图书排行榜 =======\n");
    printf("┌──────┬──────────────────────────────────────────┬──────────┐\n");
    printf("│ 排名 │ 书名                                     │ 借阅次数 │\n");
    printf("├──────┼──────────────────────────────────────────┼──────────┤\n");
    for(int i = heap_size - 1, rank = 1; i >= 0; i--, rank++){
        const char *title = ((Book*)heap[i].data)->title;
        printf("│ %4d │ ", rank);
        common_print_field(title, 40);
        printf(" │ %8d │\n", (int)heap[i].key);
    }
    printf("└──────┴──────────────────────────────────────────┴──────────┘\n");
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

    printf("┌────────┬────────┬────────┬────────┬────────┐\n");
    printf("│ 分类   │ 种数   │ 总册   │ 外借   │ 在馆   │\n");
    printf("├────────┼────────┼────────┼────────┼────────┤\n");
    for (int category_index = 0; category_index < 8; category_index++) {
        if (category_book_kinds[category_index]) {
            printf("│ ");
            common_print_field(category_names[category_index], 6);
            printf(" │ %6d │ %6d │ %6d │ %6d │\n",
                   category_book_kinds[category_index],
                   category_total_copies[category_index],
                   category_borrowed_copies[category_index],
                   category_total_copies[category_index] - category_borrowed_copies[category_index]);
        }
    }
    printf("└────────┴────────┴────────┴────────┴────────┘\n");

    printf("\n各分类图书明细：\n");
    for (int category_index = 0; category_index < 8; category_index++) {
        if (!category_book_kinds[category_index]) {
            continue;
        }

        printf("\n[%s]（%d种）\n", category_names[category_index], category_book_kinds[category_index]);
        printf("┌──────────────────┬──────────────────────────────────────────┬──────────────────────┬────────────────────────────────┬────────┬────────┬────────┐\n");
        printf("│ ISBN             │ 书名                                     │ 作者                 │ 出版社                         │ 总册   │ 外借   │ 在馆   │\n");
        printf("├──────────────────┼──────────────────────────────────────────┼──────────────────────┼────────────────────────────────┼────────┼────────┼────────┤\n");

        current_book = book_head;
        while (current_book) {
            int current_category = (int)current_book->category;
            if (current_category < 0 || current_category >= 8) {
                current_category = 0;
            }

            if (current_category == category_index) {
                printf("│ ");
                common_print_field(current_book->isbn, 16);
                printf(" │ ");
                common_print_field(current_book->title, 40);
                printf(" │ ");
                common_print_field(current_book->author, 20);
                printf(" │ ");
                common_print_field(current_book->publisher, 30);
                printf(" │ %6d │ %6d │ %6d │\n",
                       current_book->total,
                       current_book->borrowed,
                       current_book->total - current_book->borrowed);
            }
            current_book = current_book->next;
        }
        printf("└──────────────────┴──────────────────────────────────────────┴──────────────────────┴────────────────────────────────┴────────┴────────┴────────┘\n");
    }
}
static void show_monthly_heat(void)
{
    if (borrow_record_head == NULL || borrow_record_count <= 0) {
        printf("暂无借阅记录。\n");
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
        printf("账户数量不足，最多显示%d个人、\n",account_count);
        n=account_count;
    }
    int heap_size = 0;
    Account *current_account = account_head;
    StatsHeapNode *heap = (StatsHeapNode *)malloc(n * sizeof(StatsHeapNode));
    if (heap == NULL) {
        printf("内存不足，无法生成排行榜。\n");
        return;
    }
    while(current_account!=NULL){
        if(heap_size<n){
            heap[heap_size].data=current_account;
            heap[heap_size].key=current_account->fine;
            heap_size++;
            if(heap_size==n){
                adjust_min_heap_down(heap,heap_size,0);
            }
        }else{
            if(current_account->fine>heap[0].key){
                heap[0].data=current_account;
                heap[0].key=current_account->fine;
                adjust_min_heap_down(heap,heap_size,0);
            }
        }
        current_account=current_account->next;
    }
    quick_sort_desc(heap,0,heap_size-1);
    printf("======= 逾期罚款排行榜 =======\n");
    printf("┌──────┬────────────────┬──────────┐\n");
    printf("│ 排名 │ 用户名         │ 罚款金额 │\n");
    printf("├──────┼────────────────┼──────────┤\n");
    for(int i=heap_size-1,rank=1;i>=0;i--,rank++){
        printf("│ %4d │ ", rank);
        common_print_field(((Account*)heap[i].data)->use_name, 14);
        printf(" │ %8.2f │\n", heap[i].key);
    }
    printf("└──────┴────────────────┴──────────┘\n");
    free(heap);
}
static void show_active_readers(int n)
{
    if (account_head == NULL || account_count == 0) {
        printf("暂无读者数据。\n");
        return;
    }
    if(n<=0){
        n=10;
    }
    if(n>account_count){
        printf("账户数量不足，最多显示%d个人",account_count);
        n=account_count;
    }
    int heap_size = 0;
    Account *current_account = account_head;
    StatsHeapNode *heap = (StatsHeapNode *)malloc(n * sizeof(StatsHeapNode));
    if (heap == NULL) {
        printf("内存不足，无法生成排行榜。\n");
        return;
    }
    while(current_account!=NULL){
        if(heap_size<n){
            heap[heap_size].data=current_account;
            heap[heap_size].key=(double)current_account->borrow_count;
            heap_size++;
            if(heap_size==n){
                adjust_min_heap_down(heap,heap_size,0);
            }
        }else{
            if((double)current_account->borrow_count>heap[0].key){
                heap[0].data=current_account;
                heap[0].key=(double)current_account->borrow_count;
                adjust_min_heap_down(heap,heap_size,0);
            }
        }
        current_account=current_account->next;
    }
    quick_sort_desc(heap, 0, heap_size - 1);
    printf("\n========== 读者活跃度 TOP%d ==========\n", heap_size);
    printf("┌──────┬────────────────┬──────────┐\n");
    printf("│ 排名 │ 用户名         │ 累计借阅 │\n");
    printf("├──────┼────────────────┼──────────┤\n");
    for (int i = 0; i < heap_size; i++) {
        Account *acc = (Account *)heap[i].data;
        printf("│ %4d │ ", i + 1);
        common_print_field(acc->use_name, 14);
        printf(" │ %8d │\n", acc->borrow_count);
    }
    printf("└──────┴────────────────┴──────────┘\n");
    free(heap);
}
static void show_unpopular_books(void){
    if (book_head == NULL || book_count == 0) {
        printf("暂无图书数据。\n");
        return;
    }
    printf("\n========== 滞销图书（借阅次数为0）==========\n");
    int count = 0;
    Book *p = book_head;
    while (p != NULL) {
        if (p->borrowe_count == 0) {
            printf("《%s》  作者：%s  ISBN：%s\n", p->title, p->author, p->isbn);
            count++;
        }
        p = p->next;
    }
    if (count == 0)
        printf("所有图书均被借阅过，无滞销图书。\n");
    else
        printf("共 %d 本图书未被借阅。\n", count);
    printf("==========================================\n");
}
void data_stats_menu(void){
    Account *user = account_get_current_user();
    while(1){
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
        switch(input_int("请选择你要进行的操作（0-7）：", 0, 7, "输入错误，请输入 0-7。")){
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
            case 0:
            return ;
        }
    }
}