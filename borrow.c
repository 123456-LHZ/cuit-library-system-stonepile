#include "borrow.h"
#include "data.h"
#include "errcodes.h"
#include "book.h"
#include "record.h"
#include "account.h"
#include "payment.h"
#include "globals.h"
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <math.h>
#include "common.h"
/* 辅助：状态转字符串 */
static const char *status_to_string(int is_returned)
{
    return is_returned ? "已归还" : "未归还";
}
/* 计算借阅记录的罚款金额 */
static double borrow_record_display_fine(const BorrowRecord *record)
{
    double fine;
    if (record == NULL) {
        return 0.0;
    }
    fine = record->fine;
    if (record->is_returned == 0) {
        time_t now = time(NULL);
        double overdue_sec = difftime(now, record->borrow_time) - FREE_DAYS * 86400.0;
        if (overdue_sec > 0) {
            fine = ceil(overdue_sec / 86400.0) * FINE_PER_DAY;
        }
    }
    return fine;
}

static void print_stat_row_text(const char *name, const char *value, const char *unit)
{
    printf("║  ");
    common_print_field(name, 18);
    printf(" │ ");
    common_print_field(value, 12);
    printf(" │ ");
    common_print_field(unit, 12);
    printf(" ║\n");
}

static void print_stat_row_int(const char *name, int value, const char *unit)
{
    char value_text[32];
    snprintf(value_text, sizeof(value_text), "%d", value);
    print_stat_row_text(name, value_text, unit);
}

static void print_stat_row_double(const char *name, double value, const char *unit, int precision)
{
    char value_text[32];
    snprintf(value_text, sizeof(value_text), precision == 1 ? "%.1f" : "%.2f", value);
    print_stat_row_text(name, value_text, unit);
}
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
    if(current_user->current_borrow_count>=current_user->borrow_limit){
        printf("当前借阅数量达到限制\n");
        return ERR_BORROW_LIMIT_REACHED;
    }
    exist = find_borrow_record(book,current_user);
    if(exist!=NULL){
        printf("该图书已借阅且未归还\n");
        return ERR_DUPLICATE;
    }
    printf("准备借阅图书：\n");
    printf("ISBN: %s\n", book->isbn);
    printf("书名: %s\n", book->title);
    printf("作者: %s\n", book->author);
    printf("当前库存: %d，已借出: %d\n", book->total, book->borrowed);
    if (common_confirm_yes_no("确认借阅这本书吗？(y/n): ") != 1) {
        printf("已取消借阅。\n");
        return ERR_OK;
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
    printf("准备归还图书：\n");
    printf("ISBN: %s\n", book->isbn);
    printf("书名: %s\n", book->title);
    printf("本次归还预计罚款: %.2f\n", fine);
    if (common_confirm_yes_no("确认归还这本书吗？(y/n): ") != 1) {
        printf("已取消归还。\n");
        return ERR_OK;
    }
    ret = finalize_return_record(record, now, fine);
    if(ret!=ERR_OK){
        return ret;
    }
    printf("归还成功\n");
    return ERR_OK;
}
/* 查看当前读者的借阅记录（表格形式） */
int list_my_borrow_records(){
    Account *current_user = account_get_current_user();
    if(current_user==NULL){
        printf("还未登录，请先登录\n");
        return ERR_NOT_LOGIN;
    }
    int count=0;
    BorrowRecord* record = current_user->borrow_list;
    if(record==NULL){
        printf("暂无借阅记录\n");
        return ERR_OK;
    }
    int widths[] = {4, 4, 4, 19, 19, 6, 8};
    common_update_table_width(&widths[0], "序号");
    common_update_table_width(&widths[1], "ISBN");
    common_update_table_width(&widths[2], "书名");
    common_update_table_width(&widths[3], "借阅时间");
    common_update_table_width(&widths[4], "归还时间");
    common_update_table_width(&widths[5], "状态");
    common_update_table_width(&widths[6], "罚款金额");
    while (record != NULL) {
        char borrow_time_text[32];
        char return_time_text[32];
        const char *isbn = (record->book != NULL) ? record->book->isbn : "（未知）";
        const char *title = (record->book != NULL) ? record->book->title : "（未知）";
        count++;
        common_update_table_width_int(&widths[0], count);
        common_update_table_width(&widths[1], isbn);
        common_update_table_width(&widths[2], title);
        common_update_table_width(&widths[3], format_time_safe(record->borrow_time, borrow_time_text, sizeof(borrow_time_text)));
        common_update_table_width(&widths[4], record->is_returned ? format_time_safe(record->return_time, return_time_text, sizeof(return_time_text)) : "-");
        common_update_table_width(&widths[5], status_to_string(record->is_returned));
        common_update_table_width_double(&widths[6], borrow_record_display_fine(record));
        record = record->next_account;
    }
    record = current_user->borrow_list;
    count = 0;
    printf("================== 我的借阅记录 ==================\n");
    {
        common_table_border(widths, 7, "┌", "┬", "┐");
        printf("│");
        common_table_cell("序号", widths[0]);
        common_table_cell("ISBN", widths[1]);
        common_table_cell("书名", widths[2]);
        common_table_cell("借阅时间", widths[3]);
        common_table_cell("归还时间", widths[4]);
        common_table_cell("状态", widths[5]);
        common_table_cell("罚款金额", widths[6]);
        printf("\n");
        common_table_border(widths, 7, "├", "┼", "┤");
        while(record!=NULL){
            count++;
            char borrow_time_text[32];
            char return_time_text[32];
            const char *isbn = (record->book != NULL) ? record->book->isbn : "（未知）";
            const char *title = (record->book != NULL) ? record->book->title : "（未知）";
            double fine = borrow_record_display_fine(record);
            printf("│");
            common_table_cell_int(count, widths[0]);
            common_table_cell(isbn, widths[1]);
            common_table_cell(title, widths[2]);
            common_table_cell(format_time_safe(record->borrow_time, borrow_time_text, sizeof(borrow_time_text)), widths[3]);
            common_table_cell(record->is_returned ? format_time_safe(record->return_time, return_time_text, sizeof(return_time_text)) : "-", widths[4]);
            common_table_cell(status_to_string(record->is_returned), widths[5]);
            common_table_cell_double(fine, widths[6]);
            printf("\n");
            record = record->next_account;
        }
        common_table_border(widths, 7, "└", "┴", "┘");
    }
    printf("共 %d 条记录\n", count);
    return ERR_OK;
}

/* 按用户名列出该读者的借阅记录（表格形式） */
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
    BorrowRecord *record = account->borrow_list;
    if(record==NULL){
        printf("用户 %s 暂无借阅记录\n", username);
        return ERR_OK;
    }
    int widths[] = {4, 4, 4, 19, 19, 6, 8};
    common_update_table_width(&widths[0], "序号");
    common_update_table_width(&widths[1], "ISBN");
    common_update_table_width(&widths[2], "书名");
    common_update_table_width(&widths[3], "借阅时间");
    common_update_table_width(&widths[4], "归还时间");
    common_update_table_width(&widths[5], "状态");
    common_update_table_width(&widths[6], "罚款金额");
    while (record != NULL) {
        char borrow_time_text[32];
        char return_time_text[32];
        const char *isbn = (record->book != NULL) ? record->book->isbn : "（未知）";
        const char *title = (record->book != NULL) ? record->book->title : "（未知）";
        count++;
        common_update_table_width_int(&widths[0], count);
        common_update_table_width(&widths[1], isbn);
        common_update_table_width(&widths[2], title);
        common_update_table_width(&widths[3], format_time_safe(record->borrow_time, borrow_time_text, sizeof(borrow_time_text)));
        common_update_table_width(&widths[4], record->is_returned ? format_time_safe(record->return_time, return_time_text, sizeof(return_time_text)) : "-");
        common_update_table_width(&widths[5], status_to_string(record->is_returned));
        common_update_table_width_double(&widths[6], borrow_record_display_fine(record));
        record = record->next_account;
    }
    record = account->borrow_list;
    count = 0;
    printf("================== %s 的借阅记录 ==================\n", username);
    {
        common_table_border(widths, 7, "┌", "┬", "┐");
        printf("│");
        common_table_cell("序号", widths[0]);
        common_table_cell("ISBN", widths[1]);
        common_table_cell("书名", widths[2]);
        common_table_cell("借阅时间", widths[3]);
        common_table_cell("归还时间", widths[4]);
        common_table_cell("状态", widths[5]);
        common_table_cell("罚款金额", widths[6]);
        printf("\n");
        common_table_border(widths, 7, "├", "┼", "┤");
        while (record != NULL) {
            count++;
            char borrow_time_text[32];
            char return_time_text[32];
            const char *isbn = (record->book != NULL) ? record->book->isbn : "（未知）";
            const char *title = (record->book != NULL) ? record->book->title : "（未知）";
            double fine = borrow_record_display_fine(record);
            printf("│");
            common_table_cell_int(count, widths[0]);
            common_table_cell(isbn, widths[1]);
            common_table_cell(title, widths[2]);
            common_table_cell(format_time_safe(record->borrow_time, borrow_time_text, sizeof(borrow_time_text)), widths[3]);
            common_table_cell(record->is_returned ? format_time_safe(record->return_time, return_time_text, sizeof(return_time_text)) : "-", widths[4]);
            common_table_cell(status_to_string(record->is_returned), widths[5]);
            common_table_cell_double(fine, widths[6]);
            printf("\n");
            record = record->next_account;
        }
        common_table_border(widths, 7, "└", "┴", "┘");
    }
    printf("共 %d 条记录\n", count);
    return ERR_OK;
}

/* 列出全部借阅记录（表格形式） */
int list_all_borrow_records(void){
    BorrowRecord* record = borrow_record_head;
    if(record==NULL){
        printf("暂无借阅记录\n");
        return ERR_OK;
    }
    int count=0;
    int widths[] = {4, 6, 4, 4, 19, 19, 6, 8};
    common_update_table_width(&widths[0], "序号");
    common_update_table_width(&widths[1], "用户名");
    common_update_table_width(&widths[2], "ISBN");
    common_update_table_width(&widths[3], "书名");
    common_update_table_width(&widths[4], "借阅时间");
    common_update_table_width(&widths[5], "归还时间");
    common_update_table_width(&widths[6], "状态");
    common_update_table_width(&widths[7], "罚款金额");
    while (record != NULL) {
        char borrow_time_text[32];
        char return_time_text[32];
        const char *reader = (record->account != NULL) ? record->account->username : "（未知）";
        const char *isbn = (record->book != NULL) ? record->book->isbn : "（未知）";
        const char *title = (record->book != NULL) ? record->book->title : "（未知）";
        count++;
        common_update_table_width_int(&widths[0], count);
        common_update_table_width(&widths[1], reader);
        common_update_table_width(&widths[2], isbn);
        common_update_table_width(&widths[3], title);
        common_update_table_width(&widths[4], format_time_safe(record->borrow_time, borrow_time_text, sizeof(borrow_time_text)));
        common_update_table_width(&widths[5], record->is_returned ? format_time_safe(record->return_time, return_time_text, sizeof(return_time_text)) : "-");
        common_update_table_width(&widths[6], status_to_string(record->is_returned));
        common_update_table_width_double(&widths[7], borrow_record_display_fine(record));
        record = record->next;
    }
    record = borrow_record_head;
    count = 0;
    printf("================== 全部借阅记录 ==================\n");
    {
        common_table_border(widths, 8, "┌", "┬", "┐");
        printf("│");
        common_table_cell("序号", widths[0]);
        common_table_cell("用户名", widths[1]);
        common_table_cell("ISBN", widths[2]);
        common_table_cell("书名", widths[3]);
        common_table_cell("借阅时间", widths[4]);
        common_table_cell("归还时间", widths[5]);
        common_table_cell("状态", widths[6]);
        common_table_cell("罚款金额", widths[7]);
        printf("\n");
        common_table_border(widths, 8, "├", "┼", "┤");
        while(record!=NULL){
            count++;
            char borrow_time_text[32];
            char return_time_text[32];
            const char *reader = (record->account != NULL) ? record->account->username : "（未知）";
            const char *isbn = (record->book != NULL) ? record->book->isbn : "（未知）";
            const char *title = (record->book != NULL) ? record->book->title : "（未知）";
            double fine = borrow_record_display_fine(record);
            printf("│");
            common_table_cell_int(count, widths[0]);
            common_table_cell(reader, widths[1]);
            common_table_cell(isbn, widths[2]);
            common_table_cell(title, widths[3]);
            common_table_cell(format_time_safe(record->borrow_time, borrow_time_text, sizeof(borrow_time_text)), widths[4]);
            common_table_cell(record->is_returned ? format_time_safe(record->return_time, return_time_text, sizeof(return_time_text)) : "-", widths[5]);
            common_table_cell(status_to_string(record->is_returned), widths[6]);
            common_table_cell_double(fine, widths[7]);
            printf("\n");
            record = record->next;
        }
        common_table_border(widths, 8, "└", "┴", "┘");
    }
    printf("共 %d 条记录\n", count);
    return ERR_OK;
}
/* 按图书列出借阅记录（表格形式） */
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
    if(record==NULL){
        printf("该图书暂无借阅记录\n");
        return ERR_OK;
    }
    int widths[] = {4, 6, 19, 19, 6, 8};
    common_update_table_width(&widths[0], "序号");
    common_update_table_width(&widths[1], "用户名");
    common_update_table_width(&widths[2], "借阅时间");
    common_update_table_width(&widths[3], "归还时间");
    common_update_table_width(&widths[4], "状态");
    common_update_table_width(&widths[5], "罚款金额");
    while (record != NULL) {
        char borrow_time_text[32];
        char return_time_text[32];
        const char *reader = (record->account != NULL) ? record->account->username : "（未知）";
        count++;
        common_update_table_width_int(&widths[0], count);
        common_update_table_width(&widths[1], reader);
        common_update_table_width(&widths[2], format_time_safe(record->borrow_time, borrow_time_text, sizeof(borrow_time_text)));
        common_update_table_width(&widths[3], record->is_returned ? format_time_safe(record->return_time, return_time_text, sizeof(return_time_text)) : "-");
        common_update_table_width(&widths[4], status_to_string(record->is_returned));
        common_update_table_width_double(&widths[5], borrow_record_display_fine(record));
        record = record->next_book;
    }
    record = book->borrow_list;
    count = 0;
    printf("================== %s 的借阅记录 ==================\n", book->title);
    {
        common_table_border(widths, 6, "┌", "┬", "┐");
        printf("│");
        common_table_cell("序号", widths[0]);
        common_table_cell("用户名", widths[1]);
        common_table_cell("借阅时间", widths[2]);
        common_table_cell("归还时间", widths[3]);
        common_table_cell("状态", widths[4]);
        common_table_cell("罚款金额", widths[5]);
        printf("\n");
        common_table_border(widths, 6, "├", "┼", "┤");
        while(record!=NULL){
            count++;
            char borrow_time_text[32];
            char return_time_text[32];
            const char *reader = (record->account != NULL) ? record->account->username : "（未知）";
            double fine = borrow_record_display_fine(record);
            printf("│");
            common_table_cell_int(count, widths[0]);
            common_table_cell(reader, widths[1]);
            common_table_cell(format_time_safe(record->borrow_time, borrow_time_text, sizeof(borrow_time_text)), widths[2]);
            common_table_cell(record->is_returned ? format_time_safe(record->return_time, return_time_text, sizeof(return_time_text)) : "-", widths[3]);
            common_table_cell(status_to_string(record->is_returned), widths[4]);
            common_table_cell_double(fine, widths[5]);
            printf("\n");
            record = record->next_book;
        }
        common_table_border(widths, 6, "└", "┴", "┘");
    }
    printf("共 %d 条记录\n", count);
    return ERR_OK;
}

/* 列出逾期未还排行（管理员功能，表格形式） */
int list_overdue_records(void)
{
    int ret = overdue_array_rebuild();
    if (ret != ERR_OK)
        return ret;
    if (g_overdue_count == 0) {
        printf("当前没有逾期未还的记录。\n");
        return ERR_OK;
    }
    printf("================== 逾期罚款排行 ==================\n");
    {
        int widths[] = {4, 4, 4, 8, 8};
        common_update_table_width(&widths[0], "排名");
        common_update_table_width(&widths[1], "读者");
        common_update_table_width(&widths[2], "图书");
        common_update_table_width(&widths[3], "逾期天数");
        common_update_table_width(&widths[4], "罚款");
        for (int i = 0; i < g_overdue_count; i++) {
            BorrowRecord *r = g_overdue_array[i].record;
            char days_text[32];
            snprintf(days_text, sizeof(days_text), "%.0f", g_overdue_array[i].overdue_days);
            common_update_table_width_int(&widths[0], i + 1);
            common_update_table_width(&widths[1], r->account ? r->account->username : "(未知)");
            common_update_table_width(&widths[2], r->book ? r->book->title : "(未知)");
            common_update_table_width(&widths[3], days_text);
            common_update_table_width_double(&widths[4], g_overdue_array[i].fine);
        }
        common_table_border(widths, 5, "┌", "┬", "┐");
        printf("│");
        common_table_cell("排名", widths[0]);
        common_table_cell("读者", widths[1]);
        common_table_cell("图书", widths[2]);
        common_table_cell("逾期天数", widths[3]);
        common_table_cell("罚款", widths[4]);
        printf("\n");
        common_table_border(widths, 5, "├", "┼", "┤");
        for (int i = 0; i < g_overdue_count; i++) {
            BorrowRecord *r = g_overdue_array[i].record;
            char days_text[32];
            snprintf(days_text, sizeof(days_text), "%.0f", g_overdue_array[i].overdue_days);
            printf("│");
            common_table_cell_int(i + 1, widths[0]);
            common_table_cell(r->account ? r->account->username : "(未知)", widths[1]);
            common_table_cell(r->book ? r->book->title : "(未知)", widths[2]);
            common_table_cell(days_text, widths[3]);
            common_table_cell_double(g_overdue_array[i].fine, widths[4]);
            printf("\n");
        }
        common_table_border(widths, 5, "└", "┴", "┘");
    }
    printf("共 %d 条逾期记录\n", g_overdue_count);
    return ERR_OK;
}
int admin_borrow_stats(void)
{
    // ================= 基础数据统计 =================
    int total_books = 0;           // 图书种数
    int total_copies = 0;          // 总册数
    int total_borrowed = 0;        // 当前外借册数
    int total_readers = 0;         // 普通读者人数
    int total_records = 0;         // 历史借阅记录总数
    int current_borrowed = 0;      // 当前在借本数（从账户累加）
    double total_fines = 0.0;      // 累计罚款

    // 1. 统计图书信息
    Book *b = book_head;
    while (b != NULL) {
        total_books++;
        total_copies += b->total;
        total_borrowed += b->borrowed;
        b = b->next;
    }

    // 2. 统计读者信息
    Account *a = account_head;
    while (a != NULL) {
        current_borrowed += a->current_borrow_count;     // 读者当前在借数量之和
        total_fines += a->fine;               // 读者账户中已记录的罚款
        if (a->role == 0) total_readers++;     // 只统计普通读者
        a = a->next;
    }

    // 3. 统计借阅记录及逾期情况
    // 3. 增加逾期统计
    int overdue_count = 0;         // 当前逾期记录数
    double total_overdue_days = 0; // 累计逾期天数（用于求平均）
    time_t now = time(NULL);
    BorrowRecord *r = borrow_record_head;
    while (r != NULL) {
        total_records++;
        if (r->is_returned == 0) {
            double days = difftime(now, r->borrow_time) / 86400.0;
            if (days > FREE_DAYS) {
                overdue_count++;
                total_overdue_days += (days - FREE_DAYS);
            }
        }
        r = r->next;
    }

    // ================= 输出统计报表 =================

    printf("\n");
    // 美化分隔线
    printf("╔══════════════════ 借阅概览仪表盘 ═══════════════════╗\n");
    printf("║                                                    ║\n");

    // 表格第一行
    printf("║  ");
    common_print_field("指标名称", 18);
    printf(" │ ");
    common_print_field("数值", 12);
    printf(" │ ");
    common_print_field("单位", 12);
    printf(" ║\n");
    printf("║  ──────────────────┼──────────────┼────────────── ║\n");

    // 用统一的格式输出每一行，使界面非常整洁
    print_stat_row_int("图书种数", total_books, "种");
    print_stat_row_int("馆藏总册数", total_copies, "册");
    print_stat_row_int("当前外借册数", total_borrowed, "册");
    print_stat_row_int("在馆可借册数", total_copies - total_borrowed, "册");
    // 增加借阅率
    print_stat_row_double("图书借阅率", (total_copies > 0) ? ((double)total_borrowed / total_copies * 100.0) : 0.0, "%", 1);
    printf("║  ──────────────────┼──────────────┼────────────── ║\n");

    print_stat_row_int("注册账户总数", account_count, "个");
    print_stat_row_int("普通读者人数", total_readers, "人");
    printf("║  ──────────────────┼──────────────┼────────────── ║\n");

    print_stat_row_int("历史借阅记录", total_records, "条");
    print_stat_row_int("当前在借本数", current_borrowed, "本");
    print_stat_row_int("当前逾期未还", overdue_count, "本");
    // 增加逾期率
    print_stat_row_double("当前逾期率", (current_borrowed > 0) ? ((double)overdue_count / current_borrowed * 100.0) : 0.0, "%", 1);
    printf("║  ──────────────────┼──────────────┼────────────── ║\n");

    print_stat_row_double("累计罚款总额", total_fines, "元", 2);
    if (total_readers > 0) {
        print_stat_row_double("人均在借数量", (double)current_borrowed / total_readers, "本", 2);
    }
    // 增加平均逾期天数
    if (overdue_count > 0) {
        print_stat_row_double("平均逾期天数", total_overdue_days / overdue_count, "天", 1);
    }
    printf("║                                                    ║\n");

    // 数据一致性检查
    if (total_borrowed != current_borrowed) {
        printf("║  *提示：图书外借数与读者在借数不一致，请核对数据     ║\n");
    }
    printf("╚════════════════════════════════════════════════════╝\n");

    return ERR_OK;
}
static void borrow_admin_handle_choice(int choice)
{
    char isbn[30];
    char username[30];
    switch (choice) {
    case 1:
        admin_borrow_stats();
        common_wait_for_continue(NULL);
        break;
    case 2:
        list_overdue_records();
        common_wait_for_continue(NULL);
        break;
    case 3:
        list_all_borrow_records();
        common_wait_for_continue(NULL);
        break;
    case 4:
        if (input_string_ex("请输入你要查看的图书的ISBN（直接回车可取消）：", isbn, sizeof(isbn), 1, "读取输入失败。") <= 0
            || isbn[0] == '\0') {
            printf("已取消按图书查看借阅记录。\n");
            common_wait_for_continue(NULL);
            break;
        }
        list_borrow_records_by_book(isbn);
        common_wait_for_continue(NULL);
        break;
    case 5:
        if (input_string_ex("请输入你要查看的用户的用户名（直接回车可取消）：", username, sizeof(username), 1, "读取输入失败。") <= 0
            || username[0] == '\0') {
            printf("已取消按用户查看借阅记录。\n");
            common_wait_for_continue(NULL);
            break;
        }
        list_borrow_records_by_reader(username);
        common_wait_for_continue(NULL);
        break;
    case 6:
        list_all_payment_orders();
        common_wait_for_continue(NULL);
        break;
    default:
        printf("输入错误，请重新输入。\n");
        common_wait_for_continue(NULL);
        break;
    }
}

int admin_borrow_menu(void)
{
    Account *user = account_get_current_user();
    if (check_account_status(user, 1) != ERR_OK) {
        common_print_error("需要管理员权限，请先以管理员登录后再使用借阅管理。");
        common_wait_for_continue(NULL);
        return ERR_PERMISSION;
    }

    while (1) {
        common_print_title("管理员借阅管理");
        common_print_menu_item(1, "查看借阅统计报表");
        common_print_menu_item(2, "查看逾期未还排行");
        common_print_menu_item(3, "查看所有借阅记录");
        common_print_menu_item(4, "查看借阅记录按图书");
        common_print_menu_item(5, "查看借阅记录按用户");
        common_print_menu_item(6, "查看全部支付订单");
        common_print_menu_exit("退出管理员借阅管理");
        common_print_menu_end();
        common_print_menu_tip("面向管理员的统计与全量记录；按书/按用户查询时请准备 ISBN 或用户名。[0]=退出");
        int c = input_int("请选择你要进行的操作（0-6）：", 0, 6, "输入错误，请输入0-6。");
        if (c == 0) {
            printf("退出管理员借阅管理系统\n");
            return ERR_OK;
        }
        borrow_admin_handle_choice(c);
    }
}
//借阅管理系统菜单
void borrow_menu(void){
    while(1){
        char isbn[30];
        char keyword[100];
        common_print_title("基础借阅功能");
        common_print_menu_item(1, "借阅图书");
        common_print_menu_item(2, "归还图书");
        common_print_menu_item(3, "查看我的借阅记录");
        common_print_menu_item(4, "按关键字搜索图书");
        common_print_menu_item(5, "浏览全部图书目录");
        common_print_menu_item(6, "缴纳罚款");
        common_print_menu_item(7, "查看支付订单");
        common_print_menu_exit("退出借阅功能");
        common_print_menu_end();
        common_print_menu_tip("借/还书、罚款、订单需登录；搜索与书目浏览为读者视图（绿=可借，红=暂无）。[0]=返回主菜单");
        switch(input_int("请选择你要进行的操作（0-7）：", 0, 7, "输入错误，请输入0-7。")){
            case 1:
                if (input_string_ex("请输入你要借阅的图书的ISBN（直接回车可取消）：", isbn, sizeof(isbn), 1, "读取输入失败。") <= 0
                    || isbn[0] == '\0') {
                    printf("已取消借阅。\n");
                    common_wait_for_continue(NULL);
                    break;
                }
                borrow_book(isbn);
                common_wait_for_continue(NULL);
                break;
            case 2:
                if (input_string_ex("请输入你要归还的图书的ISBN（直接回车可取消）：", isbn, sizeof(isbn), 1, "读取输入失败。") <= 0
                    || isbn[0] == '\0') {
                    printf("已取消归还。\n");
                    common_wait_for_continue(NULL);
                    break;
                }
                return_book(isbn);
                common_wait_for_continue(NULL);
                break;
            case 3:
                list_my_borrow_records();
                common_wait_for_continue(NULL);
                break;
            case 4: {
                printf("请输入搜索关键字（可多个词、空格分隔，匹配书名/作者/出版社/分类/ISBN，不区分大小写；直接回车取消）：\n");
                if (input_string_ex("关键字: ", keyword, sizeof(keyword), 1, "读取输入失败，请重试。") <= 0
                    || keyword[0] == '\0') {
                    printf("已取消搜索。\n");
                    common_wait_for_continue(NULL);
                    break;
                }
                (void)search_book_by_keyword(keyword, 0);
                common_wait_for_continue(NULL);
                break;
            }
            case 5:
                list_books(0);
                common_wait_for_continue(NULL);
                break;
            case 6:
                payment_menu();
                common_wait_for_continue(NULL);
                break;
            case 7:
                list_my_payment_orders();
                common_wait_for_continue(NULL);
                break;
            case 0:
                printf("退出借阅管理系统\n");
                return;
            default:
                break;
        }
    }
}
