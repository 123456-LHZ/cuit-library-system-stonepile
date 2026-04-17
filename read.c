#include "read.h"
#include "data.h"
#include "errcodes.h"
#include "book.h"
#include "record.h"
#include "account.h"
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <math.h>

int borrow_book(const char *isbn){
    int ret;
    Account *current_user;
    BorrowRecord *exist; 
    if(isbn==NULL||isbn[0]=='\0'){
        return ERR_PARAM;
    }
    current_user = account_get_current_user();
    if(current_user==NULL){
        return ERR_NOT_LOGIN;
    }
    Book* book = find_book_by_isbn(isbn);
    if(book==NULL){
        printf("图书不存在\n");
        return ERR_BOOK_NOT_FOUND;
    }
    if(book->total<=book->borrowed){
        printf("图书库存不足\n");
        return ERR_BOOK_NOT_ENOUGH;
    }
    if(current_user->borrow_num>=current_user->borrow_limit){
        printf("当前借阅数量达到限制\n");
        return ERR_BORROW_LIMIT_REACHED;
    }
    exist = find_borrow_record(book,current_user);
    if(exist!=NULL){
        printf("该图书已借阅且未归还\n");
        return ERR_DUPLICATE;
    }
    BorrowRecord* record = (BorrowRecord*)malloc(sizeof(BorrowRecord));
    if(record==NULL){
        printf("内存分配失败\n");
        return ERR_MEMORY;
    }
    record->book = book;
    record->account = current_user;
    ret = create_borrow_record(record);
    if(ret!=ERR_OK){
        free(record);
        return ret;
    }
    printf("借阅成功\n");
    return ERR_OK;
}
int return_book(const char *isbn){
    int ret;
    Account *current_user;
    BorrowRecord *record;
    time_t now;
    double overdue_sec;
    double fine;
    if(isbn==NULL||isbn[0]=='\0'){
        printf("图书ISBN不能为空\n");
        return ERR_PARAM;
    }
    current_user = account_get_current_user();
    if(current_user==NULL){
        printf("还未登录，请先登录\n");
        return ERR_NOT_LOGIN;
    }
    Book* book = find_book_by_isbn(isbn);
    if(book==NULL){
        printf("图书不存在\n");
        return ERR_BOOK_NOT_FOUND;
    }
    record = find_borrow_record(book,current_user);
    if(record==NULL){
        printf("未找到该图书的在借记录\n");
        return ERR_NOT_FOUND;
    }
    now = time(NULL);
    overdue_sec = difftime(now, record->borrow_time) - FREE_DAYS * 86400.0;
    if(overdue_sec<0)overdue_sec=0;
    fine = ceil(overdue_sec / 86400.0) * FINE_PER_DAY;
    ret = finalize_return_record(record, now, fine);
    if(ret!=ERR_OK){
        return ret;
    }
    printf("归还成功\n");
    return ERR_OK;
}
int list_my_borrow_records(){
    Account *current_user = account_get_current_user();
    if(current_user==NULL){
        printf("还未登录，请先登录\n");
        return ERR_NOT_LOGIN;
    }
    int count=0;
    printf("我的借阅记录：\n");
    BorrowRecord* record = current_user->borrow_list;
    while(record!=NULL){
        count++;
        char borrow_time_text[32];
        char return_time_text[32];
        if(record->is_returned==0){
            time_t now = time(NULL);
            double overdue_sec = difftime(now, record->borrow_time) - FREE_DAYS * 86400.0;
            if(overdue_sec<0)overdue_sec=0;
            double fine = (int)ceil(overdue_sec / 86400.0) * FINE_PER_DAY;
            printf("第%d条：\tISBN：%s\t书名：%s\t借阅时间：%s\t是否归还：还未归还\t当前的罚款：%.2f\n",
                count,
                record->book->isbn,
                record->book->title,
                format_time_safe(record->borrow_time,borrow_time_text,sizeof(borrow_time_text)),
                fine);
        }
        else{
        printf("第%d条：\tISBN：%s\t书名：%s\t借阅时间：%s\t归还时间：%s\t是否归还:已经归还\t罚款：%.2f\n",
               count,
               record->book->isbn,
               record->book->title,
               format_time_safe(record->borrow_time,borrow_time_text,sizeof(borrow_time_text)),
               format_time_safe(record->return_time,return_time_text,sizeof(return_time_text)),
               record->fine);
        }
        record = record->next_account;
    }
    return ERR_OK;
}
