#include "read.h"
#include "data.h"
#include "errcodes.h"
#include "book.h"
#include "record.h"
#include "account.h"
#include "globals.h"
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <math.h>
#include "common.h"
#include "read_menu.h"
/* 借阅图书 */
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
/* 归还图书 */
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
/* 查看当前读者的借阅记录 */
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
            double fine = ceil(overdue_sec / 86400.0) * FINE_PER_DAY;
            const char *isbn = (record->book != NULL) ? record->book->isbn : "（未知）";
            const char *title = (record->book != NULL) ? record->book->title : "（未知）";
            printf("第%d条：\tISBN：%s\t书名：%s\t借阅时间：%s\t是否归还：还未归还\t当前的罚款：%.2f\n",
                count,
                isbn,
                title,
                format_time_safe(record->borrow_time,borrow_time_text,sizeof(borrow_time_text)),
                fine);
        }
        else{
            const char *isbn = (record->book != NULL) ? record->book->isbn : "（未知）";
            const char *title = (record->book != NULL) ? record->book->title : "（未知）";
        printf("第%d条：\tISBN：%s\t书名：%s\t借阅时间：%s\t归还时间：%s\t是否归还:已经归还\t罚款：%.2f\n",
               count,
               isbn,
               title,
               format_time_safe(record->borrow_time,borrow_time_text,sizeof(borrow_time_text)),
               format_time_safe(record->return_time,return_time_text,sizeof(return_time_text)),
               record->fine);
        }
        record = record->next_account;
    }
    return ERR_OK;
}

/* 按用户名列出该读者的借阅记录 */
int list_borrow_records_by_reader(const char *username)
{
    if (username == NULL || username[0] == '\0') {
        printf("用户名不能为空\n");
        return ERR_PARAM;
    }
    Account *account = find_account_by_username(username);
    if (account == NULL) {
        printf("用户不存在\n");
        return ERR_NOT_FOUND;
    }
    int count = 0;
    printf("用户 %s 的借阅记录：\n", username);
    BorrowRecord *record = account->borrow_list;
    while (record != NULL) {
        count++;
        char borrow_time_text[32];
        char return_time_text[32];
        if (record->is_returned == 0) {
            time_t now = time(NULL);
            double overdue_sec = difftime(now, record->borrow_time) - FREE_DAYS * 86400.0;
            if (overdue_sec < 0)
                overdue_sec = 0;
            double fine = ceil(overdue_sec / 86400.0) * FINE_PER_DAY;
            const char *isbn = (record->book != NULL) ? record->book->isbn : "（未知）";
            const char *title = (record->book != NULL) ? record->book->title : "（未知）";
            printf("第%d条：\tISBN：%s\t书名：%s\t借阅时间：%s\t是否归还：还未归还\t当前的罚款：%.2f\n",
                count,
                isbn,
                title,
                format_time_safe(record->borrow_time, borrow_time_text, sizeof(borrow_time_text)),
                fine);
        } else {
            const char *isbn = (record->book != NULL) ? record->book->isbn : "（未知）";
            const char *title = (record->book != NULL) ? record->book->title : "（未知）";
            printf("第%d条：\tISBN：%s\t书名：%s\t借阅时间：%s\t归还时间：%s\t是否归还:已经归还\t罚款：%.2f\n",
                count,
                isbn,
                title,
                format_time_safe(record->borrow_time, borrow_time_text, sizeof(borrow_time_text)),
                format_time_safe(record->return_time, return_time_text, sizeof(return_time_text)),
                record->fine);
        }
        record = record->next_account;
    }
    return ERR_OK;
}

int list_all_borrow_records(void){
    BorrowRecord* record = borrow_record_head;
    if(record==NULL){
        printf("暂无借阅记录\n");
        return ERR_OK;
    }
    int count=0;
    printf("全部借阅记录：\n");
    while(record!=NULL){
        count++;
        char borrow_time_text[32];
        char return_time_text[32];
        const char *reader = (record->account != NULL) ? record->account->use_name : "（未知）";
        const char *isbn = (record->book != NULL) ? record->book->isbn : "（未知）";
        const char *title = (record->book != NULL) ? record->book->title : "（未知）";
        if(record->is_returned==0){
            time_t now = time(NULL);
            double overdue_sec = difftime(now, record->borrow_time) - FREE_DAYS * 86400.0;
            if(overdue_sec<0)overdue_sec=0;
            double fine = ceil(overdue_sec / 86400.0) * FINE_PER_DAY;
            printf("第%d条：\t用户名：%s\tISBN：%s\t书名：%s\t借阅时间：%s\t是否归还：还未归还\t当前的罚款：%.2f\n",
                count,
                reader,
                isbn,
                title,
                format_time_safe(record->borrow_time,borrow_time_text,sizeof(borrow_time_text)),
                fine);
        }
        else{
        printf("第%d条：\t用户名：%s\tISBN：%s\t书名：%s\t借阅时间：%s\t归还时间：%s\t是否归还:已经归还\t罚款：%.2f\n",
               count,
               reader,
               isbn,
               title,
               format_time_safe(record->borrow_time,borrow_time_text,sizeof(borrow_time_text)),
               format_time_safe(record->return_time,return_time_text,sizeof(return_time_text)),
               record->fine);
        }
        record = record->next;
    }
    if(count==0){
        printf("暂无借阅记录\n");
    }
    return ERR_OK;
}
int list_borrow_records_by_book(const char *isbn){
    if(isbn==NULL||isbn[0]=='\0'){
        printf("ISBN不能为空\n");
        return ERR_PARAM;
    }
    Book *book = find_book_by_isbn(isbn);
    if(book==NULL){
        printf("图书不存在\n");
        return ERR_NOT_FOUND;
    }
    int count=0;
    BorrowRecord *record = book->borrow_list;
    while(record!=NULL){
        count++;
        char borrow_time_text[32];
        char return_time_text[32];
        const char *reader = (record->account != NULL) ? record->account->use_name : "（未知）";
        const char *isbn = (record->book != NULL) ? record->book->isbn : "（未知）";
        const char *title = (record->book != NULL) ? record->book->title : "（未知）";
        if(record->is_returned==0){
            time_t now = time(NULL);
            double overdue_sec = difftime(now, record->borrow_time) - FREE_DAYS * 86400.0;
            if(overdue_sec<0)overdue_sec=0;
            double fine=ceil(overdue_sec / 86400.0) * FINE_PER_DAY;
            printf("第%d条：\t用户名：%s\tISBN：%s\t书名：%s\t借阅时间：%s\t是否归还：还未归还\t当前的罚款：%.2f\n",
                count,
                reader,
                isbn,
                title,
                format_time_safe(record->borrow_time,borrow_time_text,sizeof(borrow_time_text)),
                fine);
        }
        else{
            printf("第%d条：\t用户名：%s\tISBN：%s\t书名：%s\t借阅时间：%s\t归还时间：%s\t是否归还:已经归还\t罚款：%.2f\n",
                count,
                reader,
                isbn,
                title,
                format_time_safe(record->borrow_time,borrow_time_text,sizeof(borrow_time_text)),
                format_time_safe(record->return_time,return_time_text,sizeof(return_time_text)),
                record->fine);
        }
    }
    if(count==0){
        printf("暂无借阅记录\n");
        return ERR_OK;
    }
    return ERR_OK;
}

/* 列出逾期未还排行（管理员功能） */
int list_overdue_records(void)
{
    int ret = overdue_array_rebuild();
    if (ret != ERR_OK)
        return ret;
    if (g_overdue_count == 0) {
        printf("当前没有逾期未还的记录。\n");
        return ERR_OK;
    }
    printf("\n========== 逾期罚款排行 ==========\n");
    for (int i = 0; i < g_overdue_count; i++) {
        BorrowRecord *r = g_overdue_array[i].record;
        printf("第%d名：读者 %s | 图书 %s | 逾期 %.0f 天 | 罚款 %.2f 元\n",
               i + 1,
               r->account ? r->account->use_name : "(未知)",
               r->book ? r->book->title : "(未知)",
               g_overdue_array[i].overdue_days,
               g_overdue_array[i].fine);
    }
    return ERR_OK;
}
int admin_borrow_stats(void)
{
    int total_inventory = 0;//图书总本数
    int lent_from_books = 0;//当前外借册数
    int lent_from_accounts = 0;//当前在借本数
    int reader_accounts = 0;//普通读者人数
    Book *p;
    for (p = book_head; p != NULL; p = p->next) {
        total_inventory += p->total;
        lent_from_books += p->borrowed;
    }
    for (Account *a = account_head; a != NULL; a = a->next) {
        lent_from_accounts += a->borrow_num;
        if (a->role == 0)
            reader_accounts++;
    }
        int ret = overdue_array_rebuild();
        if (ret != ERR_OK)
            return ret;
    printf("\n========== 借阅统计报表 ==========\n");
    printf("图书种数: %d 种\n", book_count);
    printf("馆藏总册数: %d 册\n", total_inventory);
    printf("当前外借册数: %d 册\n", lent_from_books);
    printf("在馆册数: %d 册\n", total_inventory - lent_from_books);
    printf("注册账户数: %d 个，普通读者 %d 人\n",
           account_count, reader_accounts);
    printf("历史借阅记录条数: %d 条\n", borrow_record_count);
    printf("当前在借本数: %d 本\n", lent_from_accounts);
    if (lent_from_books != lent_from_accounts)
        printf("（提示：书目外借册数与账户在借本数不一致，请核对数据。）\n");
    printf("当前逾期未还: %d 本\n", g_overdue_count);
    if (reader_accounts > 0) {
        printf("普通读者人均当前在借: %.2f 本\n",
               (double)lent_from_accounts / reader_accounts);
    }
    printf("===================================\n");
    return ERR_OK;
}
int admin_borrow_menu(void){
    while(1){
        char isbn[30];
        char username[30];
        printf("========== 管理员借阅管理系统 ==========\n");
        printf("1. 查看借阅统计报表\n");
        printf("2. 查看逾期未还排行\n");
        printf("3. 查看所有借阅记录\n");
        printf("4. 查看借阅记录按图书\n");
        printf("5. 查看借阅记录按用户\n");
        printf("0. 退出\n");
        switch(input_int("请选择你要进行的操作（0-5）：", 0, 5, "输入错误，请输入0-5。")){
            case 1:
                admin_borrow_stats();
                break;
            case 2:
                list_overdue_records();
                break;
            case 3:
                list_all_borrow_records();
                break;
            case 4:
                input_string("请输入你要查看的图书的ISBN：", isbn, sizeof(isbn), "输入错误，请输入一个有效的ISBN。");
                list_borrow_records_by_book(isbn);
                break;
            case 5:
                input_string("请输入你要查看的用户的用户名：", username, sizeof(username), "输入错误，请输入一个有效的用户名。");
                list_borrow_records_by_reader(username);
                break;
            case 0:
                printf("退出管理员借阅管理系统\n");
                return ERR_OK;
            default:
                break;
        }
    }
}
//借阅管理系统菜单
void borrow_menu(void){
    while(1){
        char isbn[30];
        printf("========== 借阅管理系统 ==========\n");
        printf("1. 借阅图书\n");
        printf("2. 归还图书\n");
        printf("3. 查看我的借阅记录\n");
        printf("4. 进入管理员操作系统\n");  
        printf("0. 退出\n");
        switch(input_int("请选择你要进行的操作（0-4）：", 0, 4, "输入错误，请输入0-4。")){
            case 1:
                input_string("请输入你要借阅的图书的ISBN：", isbn, sizeof(isbn), "输入错误，请输入一个有效的ISBN。");
                borrow_book(isbn);
                break;
            case 2:
                input_string("请输入你要归还的图书的ISBN：", isbn, sizeof(isbn), "输入错误，请输入一个有效的ISBN。");
                return_book(isbn);
                break;
            case 3:
                list_my_borrow_records();
                break;
            case 4: {
                Account *user = account_get_current_user();
                int ret = check_account_status(user, 1);
                if (ret != ERR_OK) {
                    printf("需要管理员权限，请先以管理员登录。\n");
                    break;
                }
                admin_borrow_menu();
                break;
            }
            case 0:
                printf("退出借阅管理系统\n");
                return;
            default:
                break;
        }
    }
}
