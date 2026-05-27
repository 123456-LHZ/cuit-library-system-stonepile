/*
 * 模块：借阅流程
 * 说明：读者借还、个人记录与图书数据统计四项；管理员全量/条件查询、逾期、统计子菜单。
 */
#include "borrow.h"
#include "data.h"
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

/* 管理员借阅统计：分块双列表；列宽由调用方统一计算，保证各表竖线对齐 */
static void borrow_stats_metric_table(const char *section_title, const char **labels, const char **values, int nrows,
    const int colw[2])
{
    int widths[2];
    const char *hdr[] = { "说明", "当前信息" };
    int j;

    widths[0] = colw[0];
    widths[1] = colw[1];

    if (section_title != NULL && section_title[0] != '\0') {
        printf("\n%s\n", section_title);
    }
    common_table_border(widths, 2, "┌", "┬", "┐");
    common_table_row_wrapped(2, hdr, widths);
    common_table_border(widths, 2, "├", "┼", "┤");
    for (j = 0; j < nrows; j++) {
        const char *row2[] = { labels[j], values[j] };
        common_table_row_wrapped(2, row2, widths);
    }
    common_table_border(widths, 2, "└", "┴", "┘");
}

static void borrow_stats_measure_columns(int *w0, int *w1, const char **labels, const char **values, int nrows)
{
    int i;
    for (i = 0; i < nrows; i++) {
        common_update_table_width(w0, labels[i]);
        common_update_table_width(w1, values[i]);
    }
}

/* 读者侧概要：列名与账户「说明 | 当前信息」一致（借还确认用） */
static void borrow_print_reader_context_table(const Account *user, const char *title_banner)
{
    int widths[] = {12, 4};
    char lim[32], cur[32];
    const char *hdr[] = { "说明", "当前信息" };
    if (user == NULL) {
        return;
    }
    snprintf(lim, sizeof(lim), "%d", user->borrow_limit);
    snprintf(cur, sizeof(cur), "%d", user->current_borrow_count);

    common_update_table_width(&widths[0], hdr[0]);
    common_update_table_width(&widths[1], hdr[1]);
    common_update_table_width(&widths[0], "用户名");
    common_update_table_width(&widths[0], "账户编号");
    common_update_table_width(&widths[0], "借阅上限");
    common_update_table_width(&widths[0], "当前在借数量");
    common_update_table_width(&widths[1], user->username);
    common_update_table_width(&widths[1], user->id);
    common_update_table_width(&widths[1], lim);
    common_update_table_width(&widths[1], cur);

    if (title_banner != NULL && title_banner[0] != '\0') {
        printf("\n%s\n", title_banner);
    }
    common_table_border(widths, 2, "┌", "┬", "┐");
    common_table_row_wrapped(2, hdr, widths);
    common_table_border(widths, 2, "├", "┼", "┤");
    {
        const char *r1[] = { "用户名", user->username };
        const char *r2[] = { "账户编号", user->id };
        const char *r3[] = { "借阅上限", lim };
        const char *r4[] = { "当前在借数量", cur };
        common_table_row_wrapped(2, r1, widths);
        common_table_row_wrapped(2, r2, widths);
        common_table_row_wrapped(2, r3, widths);
        common_table_row_wrapped(2, r4, widths);
    }
    common_table_border(widths, 2, "└", "┴", "┘");
}

/* 三列：关键数量在借/还前后的对照（与图书修改「修改前/后」同类展示） */
static void borrow_print_impact_table(const Book *book, const Account *user, int is_return,
    const char *title_banner)
{
    int widths[3] = {14, 12, 14};
    char b_cur[32], b_after[32], u_cur[32], u_after[32];
    int avail;
    const char *hdr[3];
    if (book == NULL || user == NULL) {
        return;
    }
    hdr[0] = "项目";
    hdr[1] = "当前";
    hdr[2] = is_return ? "归还成功后" : "借阅成功后";

    avail = book->total - book->borrowed;
    if (!is_return) {
        snprintf(b_cur, sizeof(b_cur), "%d", avail);
        snprintf(b_after, sizeof(b_after), "%d", avail - 1);
        snprintf(u_cur, sizeof(u_cur), "%d", user->current_borrow_count);
        snprintf(u_after, sizeof(u_after), "%d", user->current_borrow_count + 1);
    } else {
        snprintf(b_cur, sizeof(b_cur), "%d", avail);
        snprintf(b_after, sizeof(b_after), "%d", avail + 1);
        snprintf(u_cur, sizeof(u_cur), "%d", user->current_borrow_count);
        snprintf(u_after, sizeof(u_after), "%d", user->current_borrow_count - 1);
    }

    common_update_table_width(&widths[0], hdr[0]);
    common_update_table_width(&widths[1], hdr[1]);
    common_update_table_width(&widths[2], hdr[2]);
    common_update_table_width(&widths[0], "图书可借册数");
    common_update_table_width(&widths[1], b_cur);
    common_update_table_width(&widths[2], b_after);
    common_update_table_width(&widths[0], "您的在借册数");
    common_update_table_width(&widths[1], u_cur);
    common_update_table_width(&widths[2], u_after);

    if (title_banner != NULL && title_banner[0] != '\0') {
        printf("\n%s\n", title_banner);
    }
    common_table_border(widths, 3, "┌", "┬", "┐");
    common_table_row_wrapped(3, hdr, widths);
    common_table_border(widths, 3, "├", "┼", "┤");
    {
        const char *r1[] = { "图书可借册数", b_cur, b_after };
        const char *r2[] = { "您的在借册数", u_cur, u_after };
        common_table_row_wrapped(3, r1, widths);
        common_table_row_wrapped(3, r2, widths);
    }
    common_table_border(widths, 3, "└", "┴", "┘");
}

static void borrow_print_return_charge_table(const BorrowRecord *record, double overdue_sec, double fine)
{
    int widths[] = {14, 24};
    char borrow_buf[32];
    char free_days_buf[32];
    char held_days_buf[32];
    char overdue_days_buf[32];
    char rate_buf[32];
    char fine_buf[32];
    const char *hdr[] = { "说明", "当前信息" };
    int held_days;
    int overdue_days;
    time_t now;

    if (record == NULL) {
        return;
    }
    now = time(NULL);
    held_days = (int)(difftime(now, record->borrow_time) / 86400.0);
    if (held_days < 0) {
        held_days = 0;
    }
    overdue_days = overdue_sec > 0 ? (int)ceil(overdue_sec / 86400.0) : 0;
    snprintf(free_days_buf, sizeof(free_days_buf), "%d 天", FREE_DAYS);
    snprintf(held_days_buf, sizeof(held_days_buf), "%d 天", held_days);
    snprintf(overdue_days_buf, sizeof(overdue_days_buf), "%d 天", overdue_days);
    snprintf(rate_buf, sizeof(rate_buf), "%.2f 元/天", (double)FINE_PER_DAY);
    snprintf(fine_buf, sizeof(fine_buf), "%.2f 元", fine);

    common_update_table_width(&widths[0], hdr[0]);
    common_update_table_width(&widths[1], hdr[1]);
    common_update_table_width(&widths[0], "借阅时间");
    common_update_table_width(&widths[0], "免费借阅期");
    common_update_table_width(&widths[0], "已借出天数");
    common_update_table_width(&widths[0], "逾期天数");
    common_update_table_width(&widths[0], "滞纳金标准");
    common_update_table_width(&widths[0], "本次归还预计罚款");
    common_update_table_width(&widths[1], format_time_safe(record->borrow_time, borrow_buf, sizeof(borrow_buf)));
    common_update_table_width(&widths[1], free_days_buf);
    common_update_table_width(&widths[1], held_days_buf);
    common_update_table_width(&widths[1], overdue_days_buf);
    common_update_table_width(&widths[1], rate_buf);
    common_update_table_width(&widths[1], fine_buf);

    printf("\n========== 归还计费说明 ==========\n");
    common_table_border(widths, 2, "┌", "┬", "┐");
    common_table_row_wrapped(2, hdr, widths);
    common_table_border(widths, 2, "├", "┼", "┤");
    {
        const char *r1[] = { "借阅时间", format_time_safe(record->borrow_time, borrow_buf, sizeof(borrow_buf)) };
        const char *r2[] = { "免费借阅期", free_days_buf };
        const char *r3[] = { "已借出天数", held_days_buf };
        const char *r4[] = { "逾期天数", overdue_days_buf };
        const char *r5[] = { "滞纳金标准", rate_buf };
        const char *r6[] = { "本次归还预计罚款", fine_buf };
        common_table_row_wrapped(2, r1, widths);
        common_table_row_wrapped(2, r2, widths);
        common_table_row_wrapped(2, r3, widths);
        common_table_row_wrapped(2, r4, widths);
        common_table_row_wrapped(2, r5, widths);
        common_table_row_wrapped(2, r6, widths);
    }
    common_table_border(widths, 2, "└", "┴", "┘");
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
    if (current_user == NULL) {
        return ERR_NOT_LOGIN;
    }
    Book* book = find_book_by_isbn(isbn);
    if(book==NULL){
        common_style_println(COMMON_STYLE_ERROR, "图书不存在");
        return ERR_BOOK_NOT_FOUND;
    }
    if(book->total<=book->borrowed){
        common_style_println(COMMON_STYLE_ERROR, "图书库存不足");
        return ERR_BOOK_NOT_ENOUGH;
    }
    if(current_user->current_borrow_count>=current_user->borrow_limit){
        common_style_println(COMMON_STYLE_WARNING, "当前借阅数量达到限制");
        return ERR_BORROW_LIMIT_REACHED;
    }
    exist = find_borrow_record(book,current_user);
    if(exist!=NULL){
        common_style_println(COMMON_STYLE_WARNING, "该图书已借阅且未归还");
        return ERR_DUPLICATE;
    }
    book_print_profile_table(book, "准备借阅图书", 0);
    borrow_print_reader_context_table(current_user, "当前读者（借阅资格）");
    borrow_print_impact_table(book, current_user, 0, "借阅影响预览（数量对照）");
    if (common_confirm_yes_no("确认借阅这本书吗？(y/n): ") != 1) {
        common_style_println(COMMON_STYLE_HINT, "已取消借阅。");
        return ERR_OK;
    }
    BorrowRecord* record = (BorrowRecord*)malloc(sizeof(BorrowRecord));
    if(record==NULL){
        common_style_println(COMMON_STYLE_ERROR, "内存分配失败");
        return ERR_MEMORY;
    }
    record->book = book;
    record->account = current_user;
    ret = create_borrow_record(record);
    if(ret!=ERR_OK){
        free(record);
        return ret;
    }
    common_style_println(COMMON_STYLE_SUCCESS, "借阅成功");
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
        common_style_println(COMMON_STYLE_ERROR, "图书ISBN不能为空");
        return ERR_PARAM;
    }
    current_user = account_get_current_user();
    if (current_user == NULL) {
        return ERR_NOT_LOGIN;
    }
    Book* book = find_book_by_isbn(isbn);
    if(book==NULL){
        common_style_println(COMMON_STYLE_ERROR, "图书不存在");
        return ERR_BOOK_NOT_FOUND;
    }
    record = find_borrow_record(book,current_user);
    if(record==NULL){
        common_style_println(COMMON_STYLE_ERROR, "未找到该图书的在借记录");
        return ERR_NOT_FOUND;
    }
    now = time(NULL);
    overdue_sec = difftime(now, record->borrow_time) - FREE_DAYS * 86400.0;
    if(overdue_sec<0)overdue_sec=0;
    fine = ceil(overdue_sec / 86400.0) * FINE_PER_DAY;
    book_print_profile_table(book, "准备归还图书", 0);
    borrow_print_reader_context_table(current_user, "当前读者（在借概况）");
    borrow_print_impact_table(book, current_user, 1, "归还影响预览（数量对照）");
    borrow_print_return_charge_table(record, overdue_sec, fine);
    if (common_confirm_yes_no("确认归还这本书吗？(y/n): ") != 1) {
        common_style_println(COMMON_STYLE_HINT, "已取消归还。");
        return ERR_OK;
    }
    ret = finalize_return_record(record, now, fine);
    if(ret!=ERR_OK){
        return ret;
    }
    common_style_println(COMMON_STYLE_SUCCESS, "归还成功");
    return ERR_OK;
}
/* 查看当前读者的借阅记录（表格形式） */
int list_my_borrow_records(){
    Account *current_user = account_get_current_user();
    if (current_user == NULL) {
        return ERR_NOT_LOGIN;
    }
    int count=0;
    BorrowRecord* record = current_user->borrow_list;
    if(record==NULL){
        common_style_println(COMMON_STYLE_HINT, "暂无借阅记录");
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
        count++;
        common_update_table_width_int(&widths[0], count);
        common_update_table_width_trimmed(&widths[1], record->book ? record->book->isbn : "（未知）");
        common_update_table_width_trimmed(&widths[2], record->book ? record->book->title : "（未知）");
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
            double fine = borrow_record_display_fine(record);
            printf("│");
            common_table_cell_int(count, widths[0]);
            common_table_cell_trimmed(record->book ? record->book->isbn : "（未知）", widths[1]);
            common_table_cell_trimmed(record->book ? record->book->title : "（未知）", widths[2]);
            common_table_cell(format_time_safe(record->borrow_time, borrow_time_text, sizeof(borrow_time_text)), widths[3]);
            common_table_cell(record->is_returned ? format_time_safe(record->return_time, return_time_text, sizeof(return_time_text)) : "-", widths[4]);
            common_table_cell(status_to_string(record->is_returned), widths[5]);
            common_table_cell_double(fine, widths[6]);
            printf("\n");
            record = record->next_account;
        }
        common_table_border(widths, 7, "└", "┴", "┘");
    }
    common_style_println(COMMON_STYLE_HINT, "共 %d 条记录", count);
    return ERR_OK;
}

/* 按用户名列出该读者的借阅记录（表格形式） */
int list_borrow_records_by_reader(const char *username)
{
    if (username == NULL || username[0] == '\0') {
        common_style_println(COMMON_STYLE_ERROR, "用户名不能为空");
        return ERR_PARAM;
    }
    Account *account = find_account_by_username(username);
    if (account == NULL) {
        common_style_println(COMMON_STYLE_ERROR, "用户不存在");
        return ERR_NOT_FOUND;
    }
    int count = 0;
    BorrowRecord *record = account->borrow_list;
    if(record==NULL){
        common_style_println(COMMON_STYLE_HINT, "用户 %s 暂无借阅记录", username);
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
        count++;
        common_update_table_width_int(&widths[0], count);
        common_update_table_width_trimmed(&widths[1], record->book ? record->book->isbn : "（未知）");
        common_update_table_width_trimmed(&widths[2], record->book ? record->book->title : "（未知）");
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
            double fine = borrow_record_display_fine(record);
            printf("│");
            common_table_cell_int(count, widths[0]);
            common_table_cell_trimmed(record->book ? record->book->isbn : "（未知）", widths[1]);
            common_table_cell_trimmed(record->book ? record->book->title : "（未知）", widths[2]);
            common_table_cell(format_time_safe(record->borrow_time, borrow_time_text, sizeof(borrow_time_text)), widths[3]);
            common_table_cell(record->is_returned ? format_time_safe(record->return_time, return_time_text, sizeof(return_time_text)) : "-", widths[4]);
            common_table_cell(status_to_string(record->is_returned), widths[5]);
            common_table_cell_double(fine, widths[6]);
            printf("\n");
            record = record->next_account;
        }
        common_table_border(widths, 7, "└", "┴", "┘");
    }
    common_style_println(COMMON_STYLE_HINT, "共 %d 条记录", count);
    return ERR_OK;
}

/* 列出全部借阅记录（表格形式） */
int list_all_borrow_records(void){
    BorrowRecord* record = borrow_record_head;
    if(record==NULL){
        common_style_println(COMMON_STYLE_HINT, "暂无借阅记录");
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
        count++;
        common_update_table_width_int(&widths[0], count);
        common_update_table_width_trimmed(&widths[1], reader);
        common_update_table_width_trimmed(&widths[2], record->book ? record->book->isbn : "（未知）");
        common_update_table_width_trimmed(&widths[3], record->book ? record->book->title : "（未知）");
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
            double fine = borrow_record_display_fine(record);
            printf("│");
            common_table_cell_int(count, widths[0]);
            common_table_cell_trimmed(reader, widths[1]);
            common_table_cell_trimmed(record->book ? record->book->isbn : "（未知）", widths[2]);
            common_table_cell_trimmed(record->book ? record->book->title : "（未知）", widths[3]);
            common_table_cell(format_time_safe(record->borrow_time, borrow_time_text, sizeof(borrow_time_text)), widths[4]);
            common_table_cell(record->is_returned ? format_time_safe(record->return_time, return_time_text, sizeof(return_time_text)) : "-", widths[5]);
            common_table_cell(status_to_string(record->is_returned), widths[6]);
            common_table_cell_double(fine, widths[7]);
            printf("\n");
            record = record->next;
        }
        common_table_border(widths, 8, "└", "┴", "┘");
    }
    common_style_println(COMMON_STYLE_HINT, "共 %d 条记录", count);
    return ERR_OK;
}
/* 按图书列出借阅记录（表格形式） */
int list_borrow_records_by_book(const char *isbn){
    if(isbn==NULL||isbn[0]=='\0'){
        common_style_println(COMMON_STYLE_ERROR, "ISBN不能为空");
        return ERR_PARAM;
    }
    Book *book = find_book_by_isbn(isbn);
    if(book==NULL){
        common_style_println(COMMON_STYLE_ERROR, "图书不存在");
        return ERR_NOT_FOUND;
    }
    int count=0;
    BorrowRecord *record = book->borrow_list;
    if(record==NULL){
        common_style_println(COMMON_STYLE_HINT, "该图书暂无借阅记录");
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
        common_update_table_width_trimmed(&widths[1], reader);
        common_update_table_width(&widths[2], format_time_safe(record->borrow_time, borrow_time_text, sizeof(borrow_time_text)));
        common_update_table_width(&widths[3], record->is_returned ? format_time_safe(record->return_time, return_time_text, sizeof(return_time_text)) : "-");
        common_update_table_width(&widths[4], status_to_string(record->is_returned));
        common_update_table_width_double(&widths[5], borrow_record_display_fine(record));
        record = record->next_book;
    }
    record = book->borrow_list;
    count = 0;
    {
        char book_title_banner[sizeof(book->title) + 12];
        common_trimmed_copy(book_title_banner, sizeof(book_title_banner), book->title);
        printf("================== %s 的借阅记录 ==================\n", book_title_banner);
    }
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
            common_table_cell_trimmed(reader, widths[1]);
            common_table_cell(format_time_safe(record->borrow_time, borrow_time_text, sizeof(borrow_time_text)), widths[2]);
            common_table_cell(record->is_returned ? format_time_safe(record->return_time, return_time_text, sizeof(return_time_text)) : "-", widths[3]);
            common_table_cell(status_to_string(record->is_returned), widths[4]);
            common_table_cell_double(fine, widths[5]);
            printf("\n");
            record = record->next_book;
        }
        common_table_border(widths, 6, "└", "┴", "┘");
    }
    common_style_println(COMMON_STYLE_HINT, "共 %d 条记录", count);
    return ERR_OK;
}

/* 列出逾期未还排行（管理员功能，表格形式） */
int list_overdue_records(void)
{
    int ret = overdue_array_rebuild();
    if (ret != ERR_OK)
        return ret;
    if (g_overdue_count == 0) {
        common_style_println(COMMON_STYLE_HINT, "当前没有逾期未还的记录。");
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
            common_update_table_width_trimmed(&widths[1], r->account ? r->account->username : "(未知)");
            common_update_table_width_trimmed(&widths[2], r->book ? r->book->title : "(未知)");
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
            common_table_cell_trimmed(r->account ? r->account->username : "(未知)", widths[1]);
            common_table_cell_trimmed(r->book ? r->book->title : "(未知)", widths[2]);
            common_table_cell(days_text, widths[3]);
            common_table_cell_double(g_overdue_array[i].fine, widths[4]);
            printf("\n");
        }
        common_table_border(widths, 5, "└", "┴", "┘");
    }
    common_style_println(COMMON_STYLE_HINT, "共 %d 条逾期记录", g_overdue_count);
    return ERR_OK;
}
int admin_borrow_stats(void)
{
    int total_books = 0;
    int total_copies = 0;
    int total_borrowed = 0;
    int total_readers = 0;
    int total_records = 0;
    int current_borrowed = 0;
    double total_fines = 0.0;
    int overdue_count = 0;
    double total_overdue_days = 0.0;
    int active_records = 0;
    int admin_accounts;
    int available;
    time_t now;
    double borrow_rate_pct;
    double overdue_rate_pct;
    Book *b;
    Account *a;
    BorrowRecord *r;

    char val[22][128];
    const char *lab_a[5];
    const char *v_a[5];
    const char *lab_b[3];
    const char *v_b[3];
    const char *lab_c[7];
    const char *v_c[7];
    const char *lab_d[3];
    const char *v_d[3];
    int vi = 0;
    int colw[2];

    for (b = book_head; b != NULL; b = b->next) {
        total_books++;
        total_copies += b->total;
        total_borrowed += b->borrowed;
    }

    for (a = account_head; a != NULL; a = a->next) {
        current_borrowed += a->current_borrow_count;
        total_fines += a->fine;
        if (a->role == 0) {
            total_readers++;
        }
    }
    admin_accounts = account_count - total_readers;

    now = time(NULL);
    for (r = borrow_record_head; r != NULL; r = r->next) {
        total_records++;
        if (r->is_returned == 0) {
            double days = difftime(now, r->borrow_time) / 86400.0;
            active_records++;
            if (days > FREE_DAYS) {
                overdue_count++;
                total_overdue_days += (days - FREE_DAYS);
            }
        }
    }

    available = total_copies - total_borrowed;
    borrow_rate_pct = (total_copies > 0) ? ((double)total_borrowed / (double)total_copies * 100.0) : 0.0;
    overdue_rate_pct = (active_records > 0) ? ((double)overdue_count / (double)active_records * 100.0) : 0.0;

    printf("\n馆藏与借阅运行情况汇总表（管理员专用）\n");
    printf("说明：以下指标由书目、读者账户与借阅记录实时汇总，统计口径见左列。数据一致性请使用「系统维护」中的「系统健康检查」核对。\n");

    snprintf(val[vi++], sizeof(val[0]), "%d 种", total_books);
    snprintf(val[vi++], sizeof(val[0]), "%d 册", total_copies);
    snprintf(val[vi++], sizeof(val[0]), "%d 册", total_borrowed);
    snprintf(val[vi++], sizeof(val[0]), "%d 册", available);
    snprintf(val[vi++], sizeof(val[0]), "%.1f%%（外借册数 / 馆藏总册数）", borrow_rate_pct);
    lab_a[0] = "馆藏图书品种数";
    lab_a[1] = "入藏文献副本总数";
    lab_a[2] = "当前外借且未归还册数";
    lab_a[3] = "在架可借阅册数";
    lab_a[4] = "馆藏外借率";
    v_a[0] = val[0];
    v_a[1] = val[1];
    v_a[2] = val[2];
    v_a[3] = val[3];
    v_a[4] = val[4];

    snprintf(val[vi++], sizeof(val[0]), "%d 个", account_count);
    snprintf(val[vi++], sizeof(val[0]), "%d 人", total_readers);
    snprintf(val[vi++], sizeof(val[0]), "%d 个", admin_accounts);
    lab_b[0] = "系统注册账户总数";
    lab_b[1] = "其中普通读者账户数";
    lab_b[2] = "其中管理员账户数";
    v_b[0] = val[5];
    v_b[1] = val[6];
    v_b[2] = val[7];

    snprintf(val[vi++], sizeof(val[0]), "%d 笔", total_records);
    snprintf(val[vi++], sizeof(val[0]), "%d 笔", active_records);
    snprintf(val[vi++], sizeof(val[0]), "%d 册", total_borrowed);
    snprintf(val[vi++], sizeof(val[0]), "%d 册", current_borrowed);
    snprintf(val[vi++], sizeof(val[0]),
             "%d 天（自借阅日起算的免责期；期满后按日计滞纳金，详见借阅规则）",
             FREE_DAYS);
    snprintf(val[vi++], sizeof(val[0]), "%d 笔", overdue_count);
    snprintf(val[vi++], sizeof(val[0]), "%.1f%%（逾期未还笔数 / 未归还总笔数）", overdue_rate_pct);
    lab_c[0] = "历史借阅累计笔数（含已归还）";
    lab_c[1] = "当前未归还借阅笔数";
    lab_c[2] = "书目模块汇总外借册数";
    lab_c[3] = "读者账户汇总在借册数";
    lab_c[4] = "允许借阅期限（免责期）";
    lab_c[5] = "已超过允许期限仍未归还笔数";
    lab_c[6] = "逾期未还占未归还笔数比例";
    v_c[0] = val[8];
    v_c[1] = val[9];
    v_c[2] = val[10];
    v_c[3] = val[11];
    v_c[4] = val[12];
    v_c[5] = val[13];
    v_c[6] = val[14];

    snprintf(val[vi++], sizeof(val[0]), "%.2f 元（人民币，各账户余额之和）", total_fines);
    if (total_readers > 0) {
        snprintf(val[vi++], sizeof(val[0]), "%.2f 册（当前在借 / 普通读者人数）", (double)current_borrowed / (double)total_readers);
    } else {
        snprintf(val[vi++], sizeof(val[0]), "不适用（系统中无普通读者账户）");
    }
    if (overdue_count > 0) {
        snprintf(val[vi++], sizeof(val[0]), "%.1f 天（超出免责期后的日数之平均）", total_overdue_days / (double)overdue_count);
    } else {
        snprintf(val[vi++], sizeof(val[0]), "暂无（当前无逾期未还记录）");
    }
    lab_d[0] = "读者账户待缴罚款余额合计";
    lab_d[1] = "普通读者人均在借册数";
    lab_d[2] = "逾期未还笔均超期天数";
    v_d[0] = val[15];
    v_d[1] = val[16];
    v_d[2] = val[17];

    colw[0] = 0;
    colw[1] = 0;
    common_update_table_width(&colw[0], "说明");
    common_update_table_width(&colw[1], "当前信息");
    borrow_stats_measure_columns(&colw[0], &colw[1], lab_a, v_a, 5);
    borrow_stats_measure_columns(&colw[0], &colw[1], lab_b, v_b, 3);
    borrow_stats_measure_columns(&colw[0], &colw[1], lab_c, v_c, 7);
    borrow_stats_measure_columns(&colw[0], &colw[1], lab_d, v_d, 3);
    if (colw[0] < 34) {
        colw[0] = 34;
    }
    if (colw[1] < 46) {
        colw[1] = 46;
    }

    borrow_stats_metric_table("【一、馆藏与流通】", lab_a, v_a, 5, colw);
    borrow_stats_metric_table("【二、读者与账户】", lab_b, v_b, 3, colw);
    borrow_stats_metric_table("【三、借阅业务与逾期】", lab_c, v_c, 7, colw);
    borrow_stats_metric_table("【四、罚款与强度指标】", lab_d, v_d, 3, colw);

    if (total_borrowed != current_borrowed || active_records != total_borrowed) {
        printf("\n");
        common_print_warning(
            "提示：交叉校验未通过时，请以「系统维护 → 系统健康检查」的检测结果为准，并核对书目、读者与借阅记录数据。");
    }

    return ERR_OK;
}
/**/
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
            common_style_println(COMMON_STYLE_HINT, "已取消按图书查看借阅记录。");
            common_wait_for_continue(NULL);
            break;
        }
        list_borrow_records_by_book(isbn);
        common_wait_for_continue(NULL);
        break;
    case 5:
        if (input_string_ex("请输入你要查看的用户的用户名（直接回车可取消）：", username, sizeof(username), 1, "读取输入失败。") <= 0
            || username[0] == '\0') {
            common_style_println(COMMON_STYLE_HINT, "已取消按用户查看借阅记录。");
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
        common_style_println(COMMON_STYLE_WARNING, "输入错误，请重新输入。");
        common_wait_for_continue(NULL);
        break;
    }
}

/*************************************************
  Function:       admin_borrow_menu
  Description:   管理员借阅视图：馆藏概览、逾期、全量/按书/按用户记录、支付订单列表。
  Return:        ERR_OK 或 ERR_PERMISSION
*************************************************/
int admin_borrow_menu(void)
{
    {
        int need = account_require_admin();
        if (need != ERR_OK) {
            common_wait_for_continue(NULL);
            return need;
        }
    }

    while (1) {
        common_print_title("管理员借阅管理");
        common_print_menu_item(1, "借阅与馆藏数据一览");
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
            common_style_println(COMMON_STYLE_HINT, "退出管理员借阅管理系统");
            return ERR_OK;
        }
        borrow_admin_handle_choice(c);
    }
}

/* 未登录则打印统一提示并等待继续，返回 0；已登录返回 1 */
static int borrow_menu_require_login(void)
{
    if (account_require_login() != ERR_OK) {
        common_wait_for_continue(NULL);
        return 0;
    }
    return 1;
}

/*************************************************
  Function:       borrow_menu
  Description:   读者借还书、个人借阅记录、关键字搜书与书目浏览；图书数据统计四项；可进入支付子流程。
*************************************************/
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
        common_print_menu_item(6, "图书数据统计");
        common_print_menu_item(7, "缴纳罚款");
        common_print_menu_item(8, "查看支付订单");
        common_print_menu_exit("退出借阅功能");
        common_print_menu_end();
        common_print_menu_tip("借/还书、罚款、订单需登录；搜索、书目浏览与图书数据统计无需管理员。[0]=返回主菜单");
        switch(input_int("请选择你要进行的操作（0-8）：", 0, 8, "输入错误，请输入0-8。")){
            case 1:
                if (!borrow_menu_require_login()) {
                    break;
                }
                if (input_string_ex("请输入你要借阅的图书的ISBN（直接回车可取消）：", isbn, sizeof(isbn), 1, "读取输入失败。") <= 0
                    || isbn[0] == '\0') {
                    common_style_println(COMMON_STYLE_HINT, "已取消借阅。");
                    common_wait_for_continue(NULL);
                    break;
                }
                borrow_book(isbn);
                common_wait_for_continue(NULL);
                break;
            case 2:
                if (!borrow_menu_require_login()) {
                    break;
                }
                if (input_string_ex("请输入你要归还的图书的ISBN（直接回车可取消）：", isbn, sizeof(isbn), 1, "读取输入失败。") <= 0
                    || isbn[0] == '\0') {
                    common_style_println(COMMON_STYLE_HINT, "已取消归还。");
                    common_wait_for_continue(NULL);
                    break;
                }
                return_book(isbn);
                common_wait_for_continue(NULL);
                break;
            case 3:
                if (!borrow_menu_require_login()) {
                    break;
                }
                list_my_borrow_records();
                common_wait_for_continue(NULL);
                break;
            case 4: {
                printf("请输入搜索关键字（可多个词、空格分隔，匹配书名/作者/出版社/分类/ISBN，不区分大小写；直接回车取消）：\n");
                if (input_string_ex("关键字: ", keyword, sizeof(keyword), 1, "读取输入失败，请重试。") <= 0
                    || keyword[0] == '\0') {
                    common_style_println(COMMON_STYLE_HINT, "已取消搜索。");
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
                data_stats_reader_menu();
                break;
            case 7:
                if (!borrow_menu_require_login()) {
                    break;
                }
                payment_menu();
                common_wait_for_continue(NULL);
                break;
            case 8:
                if (!borrow_menu_require_login()) {
                    break;
                }
                list_my_payment_orders();
                common_wait_for_continue(NULL);
                break;
            case 0:
                common_style_println(COMMON_STYLE_HINT, "退出借阅管理系统");
                return;
            default:
                break;
        }
    }
}
