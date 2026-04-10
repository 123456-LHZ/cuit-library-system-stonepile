#pragma once
#include "data.h"

#define HASH_BUCKET_COUNT 64

extern Book *book_buckets[HASH_BUCKET_COUNT];
extern Account *account_buckets[HASH_BUCKET_COUNT];
extern BorrowRecord *borrow_buckets[HASH_BUCKET_COUNT];

extern Book *book_head;
extern Account *account_head;
extern BorrowRecord *borrow_record_head;

/* 注册账号时递增分配 id，程序运行期间单调增加（删除账号也不回收编号） */
extern int account_next_id;
