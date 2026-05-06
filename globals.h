#pragma once
#include "data.h"
typedef struct {
    BorrowRecord *record;
    double overdue_days;
    double fine;
} OverdueItem;
#define HASH_BUCKET_COUNT 64
extern OverdueItem *g_overdue_array;    // 动态数组指针
extern int g_overdue_count;             // 当前逾期记录数量
extern int g_overdue_capacity;          // 数组当前容量
extern Book *book_buckets[HASH_BUCKET_COUNT];
extern Account *account_buckets[HASH_BUCKET_COUNT];
extern BorrowRecord *borrow_buckets[HASH_BUCKET_COUNT];
extern Book *book_head;
extern Account *account_head;
extern BorrowRecord *borrow_record_head;
extern PaymentOrder *payment_order_head;
extern int account_count;
extern int book_count;
extern int borrow_record_count ;
extern int payment_order_count;
extern int payment_next_id;
extern Account *current_user;