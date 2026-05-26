/*
 * 模块：全局内存数据
 * 说明：与 globals.h 声明一一对应。启动时 file_io.load_all_data 填充；
 *       退出前 save_all_data 落盘；program_release_heap_memory 释放堆并清空桶表。
 */
#include "globals.h"

/* --- 逾期汇总数组 --- */
OverdueItem *g_overdue_array = NULL;//逾期汇总数组
int g_overdue_count = 0;//逾期汇总数组数量
int g_overdue_capacity = 0;//逾期汇总数组容量

/* --- 各实体哈希桶表头（与主链表并存，用于按键快速查找）--- */
Book *book_buckets[HASH_BUCKET_COUNT] = {0};//图书哈希桶表头
Account *account_buckets[HASH_BUCKET_COUNT] = {0};//账户哈希桶表头
BorrowRecord *borrow_buckets[HASH_BUCKET_COUNT] = {0};//借阅记录哈希桶表头

/* --- 主双向链表头指针 --- */
Book *book_head = NULL;//图书主双向链表头指针
Account *account_head = NULL;//账户主双向链表头指针
BorrowRecord *borrow_record_head = NULL;//借阅记录主双向链表头指针
PaymentOrder *payment_order_head = NULL;//支付订单主双向链表头指针

/* --- 记数与自增 ID（须与各链表维护逻辑一致更新）--- */
int account_count = 0;//账户数量
int book_count = 0;//图书数量
int borrow_record_count = 0;//借阅记录数量
int payment_order_count = 0;//支付订单数量
int payment_next_id = 0;//支付订单下一个ID
Account *current_user = NULL;//当前用户
