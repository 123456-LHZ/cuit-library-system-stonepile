#include "read.h"
#include "data.h"
#include "globals.h"
#include "errcodes.h"
#include "book.h"
#include "account.h"
#include "list_utils.h"
#include "common.h"
#include <stdio.h>
#include <time.h>
#include <string.h>
#include <stdlib.h>
#include <stddef.h>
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
    offsetof(BorrowRecord,next_hash),
    offsetof(BorrowRecord,prev_hash))?ERR_OK:ERR_MEMORY;
}
static int remove_borrow_record_from_book(Book* book,BorrowRecord* record){
    if(book==NULL||record==NULL){
        return ERR_PARAM;
    }
    return common_remove_node_with_hash((void**)&book->borrow_list,
    (void**)borrow_buckets,
    HASH_BUCKET_COUNT,
    record->id,
    record,
    offsetof(BorrowRecord,prev_book),
    offsetof(BorrowRecord,next_book),
    offsetof(BorrowRecord,next_hash),
    offsetof(BorrowRecord,prev_hash))?ERR_OK:ERR_MEMORY;  
}
static int remove_borrow_record_from_account(Account* account,BorrowRecord* record){
    if(account==NULL||record==NULL){
        return ERR_PARAM;
    }
    return common_remove_node_with_hash((void**)&account->borrow_list,
    (void**)borrow_buckets,
    HASH_BUCKET_COUNT,
    record->id,
    record,
    offsetof(BorrowRecord,prev_account),
    offsetof(BorrowRecord,next_account),
    offsetof(BorrowRecord,next_hash),
    offsetof(BorrowRecord,prev_hash))?ERR_OK:ERR_MEMORY;
}
static int auto_generate_borrow_records(BorrowRecord* record){
    if(record==NULL){
        return ERR_PARAM;
    }
    if(record->book==NULL||record->account==NULL){
        printf("借阅的书籍或账户不存在\n");
        return ERR_PARAM;
    }
    if(record->book->total<=record->book->borrowed){
        printf("借阅的书籍库存不足\n");
        return ERR_PARAM;
    }
    if(record->account->borrow_count>=record->account->borrow_limit){
        printf("借阅的账户借阅次数超过限制\n");
        return ERR_PARAM;
    }
    if(record->book->borrowed>=record->book->total){
        printf("借阅的书籍库存不足\n");
        return ERR_PARAM;
    }
    record->borrow_time = time(NULL);
    record->return_time = 0;
    record->is_returned = 0;
    record->fine = 0.0;
    record->account->borrow_count++;
    record->account->borrow_num++;
    record->book->borrowed++;
    record->book->borrowe_count++;
    return ERR_OK;
}