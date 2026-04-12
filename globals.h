#pragma once
#include "data.h"
#define HASH_BUCKET_COUNT 64
extern Book *book_buckets[HASH_BUCKET_COUNT];
extern Account *account_buckets[HASH_BUCKET_COUNT];
extern BorrowRecord *borrow_buckets[HASH_BUCKET_COUNT];
extern Book *book_head;
extern Account *account_head;
extern BorrowRecord *borrow_record_head;

/* 当前系统中已入库的账户结点个数（与 account_head 链表一致；注册 +1，删除成功 -1） */
extern int account_count;

/* 当前已登录用户（指向链表/哈希中的结点，勿 free；登出置 NULL） */
extern Account *current_user;
