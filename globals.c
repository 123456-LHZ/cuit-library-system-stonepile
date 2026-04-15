#include "globals.h"

Book *book_buckets[HASH_BUCKET_COUNT] = {0};
Account *account_buckets[HASH_BUCKET_COUNT] = {0};
BorrowRecord *borrow_buckets[HASH_BUCKET_COUNT] = {0};

Book *book_head = NULL;
Account *account_head = NULL;
BorrowRecord *borrow_record_head = NULL;

int account_count = 0;
int book_count = 0;

static Account default_admin_user = {
    .use_name = "admin",
    .password = "admin",
    .id = "0",
    .fine = 0.0,
    .role = 1,
    .borrow_num = 0,
    .prev = NULL,
    .next = NULL,
    .next_hash = NULL,
    .prev_hash = NULL
};

Account *current_user = &default_admin_user;
