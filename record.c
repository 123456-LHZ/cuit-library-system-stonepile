/*
 * 模块：借阅记录生命周期与逾期汇总
 * 说明：创建/归还记录、罚金计算、逾期数组排序与释放。
 */
#include "record.h"
#include "globals.h"
#include "common.h"
#include <stdio.h>
#include <time.h>
#include <string.h>
#include <stddef.h>
#include <stdlib.h>
#include <math.h>
void overdue_array_sort_by_fine_desc(void);
/*快速排序，按照罚款金额从高到低排序*/
static void quickSort(OverdueItem *a, int left, int right)
{
    if (left >= right)
        return;
    int i = left;
    int j = right;
    double pivot = a[left].fine;
    while (i < j) {
        while (i < j && a[j].fine <= pivot)
            j--;
        while (i < j && a[i].fine >= pivot)
            i++;
        if (i < j) {
            OverdueItem t = a[i];
            a[i] = a[j];
            a[j] = t;
        }
    }
    OverdueItem m = a[i];
    a[i] = a[left];
    a[left] = m;
    quickSort(a, left, i - 1);
    quickSort(a, i + 1, right);
}

/* 登记借阅记录到哈希表 */
static int insert_borrow_record_to_hash(BorrowRecord* record){
    if(record==NULL || record->id[0]=='\0'){
        return ERR_PARAM;
    }
    return common_hash_push_front(
        (void **)borrow_buckets,
        HASH_BUCKET_COUNT,
        record->id,
        record,
        offsetof(BorrowRecord, prev_hash),
        offsetof(BorrowRecord, next_hash)
    ) ? ERR_OK : ERR_MEMORY;
}

/* 登记借阅记录到总表 */
static int insert_borrow_record_to_list(BorrowRecord* record){
    if(record==NULL){
        return ERR_PARAM;
    }
    return common_dlist_push_front(
        (void **)&borrow_record_head,
        record,
        offsetof(BorrowRecord, prev),
        offsetof(BorrowRecord, next)
    ) ? ERR_OK : ERR_MEMORY;
}

/* 把借阅记录关联到图书 */
static int insert_borrow_record_to_book(Book* book,BorrowRecord* record){
    if(book==NULL||record==NULL){
        return ERR_PARAM;
    }
    return common_dlist_push_front(
        (void **)&book->borrow_list,
        record,
        offsetof(BorrowRecord, prev_book),
        offsetof(BorrowRecord, next_book)
    ) ? ERR_OK : ERR_MEMORY;
}

/* 把借阅记录关联到读者 */
static int insert_borrow_record_to_account(Account* account,BorrowRecord* record){
    if(account==NULL||record==NULL){
        return ERR_PARAM;
    }
    return common_dlist_push_front(
        (void **)&account->borrow_list,
        record,
        offsetof(BorrowRecord, prev_account),
        offsetof(BorrowRecord, next_account)
    ) ? ERR_OK : ERR_MEMORY;
}

/* 从系统中移除借阅记录 */
static int remove_borrow_record(BorrowRecord* record){
    if(record==NULL){
        return ERR_PARAM;
    }
    return common_remove_node_with_hash((void**)&borrow_record_head,
    (void**)borrow_buckets,
    HASH_BUCKET_COUNT,
    record->id,
    record,
    offsetof(BorrowRecord,prev),
    offsetof(BorrowRecord,next),
    offsetof(BorrowRecord,prev_hash),
    offsetof(BorrowRecord,next_hash))?ERR_OK:ERR_MEMORY;
}

/* 解除图书与某条借阅记录的关联 */
static int remove_borrow_record_from_book(Book* book,BorrowRecord* record){
    if(book==NULL||record==NULL){
        return ERR_PARAM;
    }
    return common_slist_remove_node(
        (void **)&book->borrow_list,
        record,
        offsetof(BorrowRecord, prev_book),
        offsetof(BorrowRecord, next_book)
    ) ? ERR_OK : ERR_MEMORY;
}

/* 撤销借阅时的计数变更 */
static void rollback_borrow_stats(BorrowRecord* record){
    if(record==NULL||record->book==NULL||record->account==NULL){
        return;
    }
    record->account->current_borrow_count--;
    record->account->total_borrow_count--;
    record->book->borrowed--;
    record->book->borrow_count--;
}

static int borrow_record_id_match(const void *node, const void *key)
{
    const BorrowRecord *record = (const BorrowRecord *)node;
    const char *record_id = (const char *)key;
    return record != NULL && record_id != NULL && common_str_equal_trimmed(record->id, record_id);
}

/* 查找读者对某本书的未归还记录 */
BorrowRecord* find_borrow_record(Book* book,Account* account){
    BorrowRecord *p;
    if(book==NULL||account==NULL){
        return NULL;
    }
    p = account->borrow_list;
    while(p!=NULL){
        if(p->book!=NULL &&
           (p->book == book || strcmp(p->book->isbn,book->isbn)==0) &&
           p->is_returned==0){
            return p;
        }
        p = p->next_account;
    }
    return NULL;
}

BorrowRecord* find_borrow_record_by_id(const char *record_id)
{
    if (record_id == NULL || record_id[0] == '\0') {
        return NULL;
    }
    return (BorrowRecord *)common_hash_find_node(
        (void **)borrow_buckets,
        HASH_BUCKET_COUNT,
        record_id,
        offsetof(BorrowRecord, next_hash),
        borrow_record_id_match
    );
}

/* 把时间格式化成可读字符串 */
const char* format_time_safe(time_t t,char *buf,size_t buf_size){
    struct tm tm_buf;
    size_t written;
    if(buf==NULL||buf_size==0){
        return "";
    }
    if(t==0){
        snprintf(buf,buf_size,"-");
        return buf;
    }
    if(localtime_s(&tm_buf,&t)!=0){
        snprintf(buf,buf_size,"-");
        return buf;
    }
    written = strftime(buf,buf_size,"%Y-%m-%d %H:%M:%S",&tm_buf);
    if(written==0){
        snprintf(buf,buf_size,"-");
    }
    return buf;
}

/* 办理还书并更新罚款与计数 */
int finalize_return_record(BorrowRecord* record,time_t return_time,double fine){
    if(record==NULL||record->book==NULL||record->account==NULL){
        return ERR_PARAM;
    }
    if(record->is_returned!=0){
        common_print_warning("该借阅记录已归还，无需重复办理。");
        return ERR_DUPLICATE;
    }
    if(record->account->current_borrow_count<=0||record->book->borrowed<=0){
        common_print_error("借阅数据状态异常，无法完成归还，请联系管理员检查数据。");
        return ERR_PARAM;
    }
    record->is_returned = 1;
    record->return_time = return_time;
    record->fine = fine;
    record->account->fine += fine;
    record->account->current_borrow_count--;
    record->book->borrowed--;
    return ERR_OK;
}

/* 创建并保存一条借阅记录 */
int create_borrow_record(BorrowRecord* record){
    int ret;//错误码
    if(record==NULL||record->book==NULL||record->account==NULL){
        return ERR_PARAM;
    }
    if(record->book->borrowed>=record->book->total){
        common_print_error("该书在架可借册数不足，暂时无法借阅。");
        return ERR_BOOK_NOT_ENOUGH;
    }
    if(record->account->current_borrow_count>=record->account->borrow_limit){
        common_print_warning("当前账户借阅已达上限，请先归还或在账户管理中调整限额。");
        return ERR_BORROW_LIMIT_REACHED;
    }
    borrow_record_count++;
    snprintf(record->id,sizeof(record->id),"%06d",borrow_record_count);
    record->borrow_time = time(NULL);
    record->return_time = 0;
    record->is_returned = 0;
    record->fine = 0.0;
    record->account->current_borrow_count++;
    record->account->total_borrow_count++;
    record->book->borrowed++;
    record->book->borrow_count++;
/* 插入借阅记录到总表 */
    ret = insert_borrow_record_to_list(record);
    if(ret!=ERR_OK){
        rollback_borrow_stats(record);
        borrow_record_count--;
        return ret;
    }
/* 插入借阅记录到哈希表 */
    ret = insert_borrow_record_to_hash(record);
    if(ret!=ERR_OK){
        common_slist_remove_node(
            (void **)&borrow_record_head,
            record,
            offsetof(BorrowRecord, prev),
            offsetof(BorrowRecord, next)
        );
        rollback_borrow_stats(record);
        borrow_record_count--;
        return ret;
    }
/* 插入借阅记录到图书 */
    ret = insert_borrow_record_to_book(record->book,record);
    if(ret!=ERR_OK){
        remove_borrow_record(record);
        rollback_borrow_stats(record);
        borrow_record_count--;
        return ret;
    }
/* 插入借阅记录到账户 */
    ret = insert_borrow_record_to_account(record->account,record);
    if(ret!=ERR_OK){
        remove_borrow_record_from_book(record->book,record);
        remove_borrow_record(record);
        rollback_borrow_stats(record);
        borrow_record_count--;
        return ret;
    }
    return ERR_OK;
}
void overdue_array_init(void)
{
    g_overdue_capacity = 16;
    g_overdue_array = (OverdueItem *)malloc(g_overdue_capacity * sizeof(OverdueItem));
    if (g_overdue_array == NULL) {
        g_overdue_capacity = 0;
    }
    g_overdue_count = 0;
}
int overdue_array_add(BorrowRecord* record,double overdue_days,double fine){
    if(record==NULL||overdue_days<0||fine<0){
        return ERR_PARAM;
    }
    if(g_overdue_count>=g_overdue_capacity){
        int new_cap = g_overdue_capacity ? g_overdue_capacity * 2 : 16;
        OverdueItem *new_array = (OverdueItem *)realloc(g_overdue_array, (size_t)new_cap * sizeof(OverdueItem));
        if(new_array==NULL){
            return ERR_MEMORY;
        }
        g_overdue_array = new_array;
        g_overdue_capacity = new_cap;
    }
    g_overdue_array[g_overdue_count].record = record;
    g_overdue_array[g_overdue_count].overdue_days = overdue_days;
    g_overdue_array[g_overdue_count].fine = fine;
    g_overdue_count++;
    return ERR_OK;
}
int overdue_array_remove(BorrowRecord* record){
    if(record==NULL){
        return ERR_PARAM;
    }
    for(int i=0;i<g_overdue_count;i++){
        if(g_overdue_array[i].record==record){
            g_overdue_array[i] = g_overdue_array[g_overdue_count-1];
            g_overdue_count--;
            return ERR_OK;
        }
    }
    return ERR_NOT_FOUND;
}
int overdue_array_rebuild(void){
    time_t now = time(NULL);

    if (g_overdue_array == NULL) {
        g_overdue_capacity = 16;
        g_overdue_array = (OverdueItem *)malloc(g_overdue_capacity * sizeof(OverdueItem));
        if (g_overdue_array == NULL)
            return ERR_MEMORY;
    }
    g_overdue_count = 0;
    if (borrow_record_head == NULL) {
        return ERR_OK;
    }
    BorrowRecord *p = borrow_record_head;
    while (p != NULL) {
        if (p->is_returned == 0) {
            double overdue_sec = difftime(now, p->borrow_time) - FREE_DAYS * 86400.0;
            if (overdue_sec > 0) {
                double fine = ceil(overdue_sec / 86400.0) * FINE_PER_DAY;
                double overdue_days = ceil(overdue_sec / 86400.0);
                int ret = overdue_array_add(p, overdue_days, fine);
                if (ret != ERR_OK)
                    return ret;
            }
        }
        p = p->next;
    }
    overdue_array_sort_by_fine_desc();
    return ERR_OK;
}

void overdue_array_sort_by_fine_desc(void)
{
    if (g_overdue_array == NULL || g_overdue_count <= 1)
        return;
    quickSort(g_overdue_array, 0, g_overdue_count - 1);
}

void overdue_array_free(void)
{
    free(g_overdue_array);
    g_overdue_array = NULL;
    g_overdue_count = 0;
    g_overdue_capacity = 0;
}
