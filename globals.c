/*
 * 模块：全局内存数据
 * 说明：与 globals.h 声明一一对应。启动时 file_io.load_all_data 填充；
 *       退出前 save_all_data 落盘；program_release_heap_memory 释放堆并清空桶表。
 */
#include "globals.h"

/* --- 逾期汇总数组 --- */
OverdueItem *g_overdue_array = NULL;
int g_overdue_count = 0;
int g_overdue_capacity = 0;

/* --- 各实体哈希桶表头（与主链表并存，用于按键快速查找）--- */
Book *book_buckets[HASH_BUCKET_COUNT] = {0};
Account *account_buckets[HASH_BUCKET_COUNT] = {0};
BorrowRecord *borrow_buckets[HASH_BUCKET_COUNT] = {0};

/* --- 主双向链表头指针 --- */
Book *book_head = NULL;
Account *account_head = NULL;
BorrowRecord *borrow_record_head = NULL;
PaymentOrder *payment_order_head = NULL;

/* --- 记数与自增 ID（须与各链表维护逻辑一致更新）--- */
int account_count = 0;
int book_count = 0;
int borrow_record_count = 0;
int payment_order_count = 0;
int payment_next_id = 0;
Account *current_user = NULL;
