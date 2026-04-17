#include "record.h"
#include "globals.h"
#include "errcodes.h"
#include "list_utils.h"
#include <stdio.h>
#include <time.h>
#include <string.h>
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
    offsetof(BorrowRecord,prev_hash),
    offsetof(BorrowRecord,next_hash))?ERR_OK:ERR_MEMORY;
}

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

static void rollback_borrow_stats(BorrowRecord* record){
    if(record==NULL||record->book==NULL||record->account==NULL){
        return;
    }
    record->account->borrow_num--;
    record->account->borrow_count--;
    record->book->borrowed--;
    record->book->borrowe_count--;
}

BorrowRecord* find_borrow_record(Book* book,Account* account){
    BorrowRecord *p;
    if(book==NULL||account==NULL){
        return NULL;
    }
    p = account->borrow_list;
    while(p!=NULL){
        if(p->book!=NULL &&
           strcmp(p->book->isbn,book->isbn)==0 &&
           p->is_returned==0){
            return p;
        }
        p = p->next_account;
    }
    return NULL;
}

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
#if defined(_WIN32)
    if(localtime_s(&tm_buf,&t)!=0){
        snprintf(buf,buf_size,"-");
        return buf;
    }
#else
    if(localtime_r(&t,&tm_buf)==NULL){
        snprintf(buf,buf_size,"-");
        return buf;
    }
#endif
    written = strftime(buf,buf_size,"%Y-%m-%d %H:%M:%S",&tm_buf);
    if(written==0){
        snprintf(buf,buf_size,"-");
    }
    return buf;
}

int finalize_return_record(BorrowRecord* record,time_t return_time,double fine){
    if(record==NULL||record->book==NULL||record->account==NULL){
        return ERR_PARAM;
    }
    if(record->is_returned!=0){
        printf("该借阅记录已归还\n");
        return ERR_DUPLICATE;
    }
    if(record->account->borrow_num<=0||record->book->borrowed<=0){
        printf("借阅数据状态异常，无法完成归还\n");
        return ERR_PARAM;
    }
    record->is_returned = 1;
    record->return_time = return_time;
    record->fine = fine;
    record->account->fine += fine;
    record->account->borrow_num--;
    record->book->borrowed--;
    return ERR_OK;
}

int create_borrow_record(BorrowRecord* record){
    int ret;
    if(record==NULL||record->book==NULL||record->account==NULL){
        return ERR_PARAM;
    }
    if(record->book->borrowed>=record->book->total){
        printf("图书库存不足\n");
        return ERR_BOOK_NOT_ENOUGH;
    }
    if(record->account->borrow_num>=record->account->borrow_limit){
        printf("当前借阅数量已达上限\n");
        return ERR_BORROW_LIMIT_REACHED;
    }
    borrow_record_count++;
    snprintf(record->id,sizeof(record->id),"%06d",borrow_record_count);
    record->borrow_time = time(NULL);
    record->return_time = 0;
    record->is_returned = 0;
    record->fine = 0.0;
    record->account->borrow_num++;
    record->account->borrow_count++;
    record->book->borrowed++;
    record->book->borrowe_count++;

    ret = insert_borrow_record_to_list(record);
    if(ret!=ERR_OK){
        rollback_borrow_stats(record);
        borrow_record_count--;
        return ret;
    }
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
    ret = insert_borrow_record_to_book(record->book,record);
    if(ret!=ERR_OK){
        remove_borrow_record(record);
        rollback_borrow_stats(record);
        borrow_record_count--;
        return ret;
    }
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
