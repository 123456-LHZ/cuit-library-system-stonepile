#include "globals.h"

Book *book_buckets[HASH_BUCKET_COUNT] = {0};
Account *account_buckets[HASH_BUCKET_COUNT] = {0};
BorrowRecord *borrow_buckets[HASH_BUCKET_COUNT] = {0};

Book *book_head = NULL;
Account *account_head = NULL;
BorrowRecord *borrow_record_head = NULL;

int account_count = 0;
int book_count = 0;
int borrow_record_count = 0;
Account *current_user = NULL;
