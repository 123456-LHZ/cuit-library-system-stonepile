#include "globals.h"

/* 全局数据定义 */
OverdueItem *g_overdue_array = NULL;    // 动态数组指针
int g_overdue_count = 0;
int g_overdue_capacity = 0;

Book *book_buckets[HASH_BUCKET_COUNT] = {0};
Account *account_buckets[HASH_BUCKET_COUNT] = {0};
BorrowRecord *borrow_buckets[HASH_BUCKET_COUNT] = {0};

Book *book_head = NULL;
Account *account_head = NULL;
BorrowRecord *borrow_record_head = NULL;
PaymentOrder *payment_order_head = NULL;

int account_count = 0;
int book_count = 0;
int borrow_record_count = 0;
int payment_order_count = 0;
int payment_next_id = 0;
Account *current_user = NULL;
