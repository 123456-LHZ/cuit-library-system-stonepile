/*
 * 模块：系统维护
 * 说明：链表完整性自检、（若有）备份恢复等面向管理员的运维菜单。
 */
#include "system_maintenance.h"
#include "data.h"
#include "globals.h"
#include "account.h"
#include "record.h"
#include "common.h"
#include "file_io.h"
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <stddef.h>
#include <direct.h>
#include <errno.h>
/* 检查账户主链表完整性，返回发现的问题数。 */
static int check_account_list_integrity(void)
{
    int issues = 0;       // 问题计数
    int actual_count = 0; // 实际遍历节点数
    Account *prev = NULL; // 期望的前驱节点
    Account *node = account_head;
    while (node != NULL) {
        actual_count++;
        if (node->prev != prev) { // prev 指针断链或错链
            issues++;
        }
        prev = node;
        node = node->next;
    }
    if (actual_count != account_count) { // 全局计数与链表实际数量不一致
        issues++;
    }
    return issues;
}
/* 检查图书主链表完整性，返回发现的问题数。 */
static int check_book_list_integrity(void)
{
    int issues = 0;       // 问题计数
    int actual_count = 0; // 实际遍历节点数
    Book *prev = NULL;
    Book *node = book_head;
    while (node != NULL) {
        actual_count++;
        if (node->prev != prev) {
            issues++;
        }
        prev = node;
        node = node->next;
    }
    if (actual_count != book_count) {
        issues++;
    }
    return issues;
}
/* 检查借阅记录主链表完整性，返回发现的问题数。 */
static int check_record_list_integrity(void)
{
    int issues = 0;       // 问题计数
    int actual_count = 0; // 实际遍历节点数
    BorrowRecord *prev = NULL;
    BorrowRecord *node = borrow_record_head;

    while (node != NULL) {
        actual_count++;
        if (node->prev != prev) {
            issues++;
        }
        prev = node;
        node = node->next;
    }
    if (actual_count != borrow_record_count) {
        issues++;
    }
    return issues;
}
/* 判断账户节点是否存在于账户主链表中：存在返回 1，否则返回 0。 */
static int account_exists_in_main_list(const Account *target)
{
    Account *p = account_head;
    while (p != NULL) {
        if (p == target) {
            return 1;
        }
        p = p->next;
    }
    return 0;
}
/* 判断图书节点是否存在于图书主链表中：存在返回 1，否则返回 0。 */
static int book_exists_in_main_list(const Book *target)
{
    Book *p = book_head;
    while (p != NULL) {
        if (p == target) {
            return 1;
        }
        p = p->next;
    }
    return 0;
}
/* 判断借阅记录节点是否存在于主链表中：存在返回 1，否则返回 0。 */
static int record_exists_in_main_list(const BorrowRecord *target)
{
    BorrowRecord *p = borrow_record_head;
    while (p != NULL) {
        if (p == target) {
            return 1;
        }
        p = p->next;
    }
    return 0;
}
/* 检查哈希桶中的节点是否都能在对应主链表中找到，返回问题总数。 */
static int check_hash_integrity(void)
{
    int issues = 0;
    /* 只做“哈希桶 -> 主链表”的单向校验：保证桶里没有悬挂节点。 */
    for (int i = 0; i < HASH_BUCKET_COUNT; i++) {
        Account *acc = account_buckets[i];
        while (acc != NULL) {
            if (!account_exists_in_main_list(acc)) {
                issues++;
            }
            acc = acc->next_hash;
        }
    }
    for (int i = 0; i < HASH_BUCKET_COUNT; i++) {
        Book *book = book_buckets[i];
        while (book != NULL) {
            if (!book_exists_in_main_list(book)) {
                issues++;
            }
            book = book->next_hash;
        }
    }
    for (int i = 0; i < HASH_BUCKET_COUNT; i++) {
        BorrowRecord *rec = borrow_buckets[i];
        while (rec != NULL) {
            if (!record_exists_in_main_list(rec)) {
                issues++;
            }
            rec = rec->next_hash;
        }
    }
    return issues;
}
/* ==================== 1. 系统健康检查 ==================== */
static void system_health_check(void)
{
    int borrowed_now = 0;
    int overdue_now = 0;
    int book_borrowed = 0;
    int reader_borrowed = 0;
    int list_issues;
    int hash_issues;
    time_t now_time;
    BorrowRecord *current_record;
    Book *current_book;
    Account *current_account;
    int widths[] = {22, 40};
    char n_acc[32], n_book[32], n_rec[32], n_bor[32], n_od[32];
    char n_bkb[32], n_rdr[32];
    char consistency[192];
    char list_st[96];
    char hash_st[96];
    const char *hdr[] = { "说明", "当前信息" };
/*通过简单的遍历借阅记录链表，统计当前的所有交叉的数据是否有问题*/
    for (current_record = borrow_record_head; current_record != NULL; current_record = current_record->next) {
        if (current_record->is_returned == 0) {
            borrowed_now++;
        }
    }
    now_time = time(NULL);
    for (current_record = borrow_record_head; current_record != NULL; current_record = current_record->next) {
        if (current_record->is_returned == 0 &&
            difftime(now_time, current_record->borrow_time) > FREE_DAYS * 86400) {
            overdue_now++;
        }
    }
    for (current_book = book_head; current_book != NULL; current_book = current_book->next) {
        book_borrowed += current_book->borrowed;
    }
    for (current_account = account_head; current_account != NULL; current_account = current_account->next) {
        reader_borrowed += current_account->current_borrow_count;
    }
    if (book_borrowed == reader_borrowed) {
        snprintf(consistency, sizeof(consistency),
                 "正常（图书外借合计 = 读者在借合计 = %d）", book_borrowed);
    } else {
        snprintf(consistency, sizeof(consistency),
                 "异常：图书外借 %d ≠ 读者在借 %d", book_borrowed, reader_borrowed);
    }
    list_issues = check_account_list_integrity() + check_book_list_integrity() + check_record_list_integrity();
    if (list_issues == 0) {
        snprintf(list_st, sizeof(list_st), "正常（完整性检查通过）");
    } else {
        snprintf(list_st, sizeof(list_st), "异常（%d 处不一致）", list_issues);
    }
    hash_issues = check_hash_integrity();
    if (hash_issues == 0) {
        snprintf(hash_st, sizeof(hash_st), "正常（索引完整性检查通过）");
    } else {
        snprintf(hash_st, sizeof(hash_st), "异常（%d 条悬挂索引）", hash_issues);
    }
/*打印当前的账户数量，图书种类，借阅记录总数，当前在借册数，当前逾期册数，图书外借合计，读者在借合计*/
    snprintf(n_acc, sizeof(n_acc), "%d", account_count);
    snprintf(n_book, sizeof(n_book), "%d", book_count);
    snprintf(n_rec, sizeof(n_rec), "%d", borrow_record_count);
    snprintf(n_bor, sizeof(n_bor), "%d", borrowed_now);
    snprintf(n_od, sizeof(n_od), "%d", overdue_now);
    snprintf(n_bkb, sizeof(n_bkb), "%d", book_borrowed);
    snprintf(n_rdr, sizeof(n_rdr), "%d", reader_borrowed);
/*更新表格的宽度*/
    common_update_table_width(&widths[0], hdr[0]);
    common_update_table_width(&widths[1], hdr[1]);
    common_update_table_width(&widths[0], "账户数量");
    common_update_table_width(&widths[0], "图书种类");
    common_update_table_width(&widths[0], "借阅记录总数");
    common_update_table_width(&widths[0], "当前在借册数");
    common_update_table_width(&widths[0], "当前逾期册数");
    common_update_table_width(&widths[0], "图书外借合计（册）");
    common_update_table_width(&widths[0], "读者在借合计（册）");
    common_update_table_width(&widths[0], "数据一致性");
    common_update_table_width(&widths[0], "主链表完整性");
    common_update_table_width(&widths[0], "哈希索引完整性");
    common_update_table_width(&widths[1], n_acc);
    common_update_table_width(&widths[1], n_book);
    common_update_table_width(&widths[1], n_rec);
    common_update_table_width(&widths[1], n_bor);
    common_update_table_width(&widths[1], n_od);
    common_update_table_width(&widths[1], n_bkb);
    common_update_table_width(&widths[1], n_rdr);
    common_update_table_width(&widths[1], consistency);
    common_update_table_width(&widths[1], list_st);
    common_update_table_width(&widths[1], hash_st);

    printf("\n========== 系统健康检查 ==========\n");
    common_table_border(widths, 2, "┌", "┬", "┐");
    common_table_row_wrapped(2, hdr, widths);
    common_table_border(widths, 2, "├", "┼", "┤");
    {
        const char *r1[] = { "账户数量", n_acc };
        const char *r2[] = { "图书种类", n_book };
        const char *r3[] = { "借阅记录总数", n_rec };
        const char *r4[] = { "当前在借册数", n_bor };
        const char *r5[] = { "当前逾期册数", n_od };
        const char *r6[] = { "图书外借合计（册）", n_bkb };
        const char *r7[] = { "读者在借合计（册）", n_rdr };
        const char *r8[] = { "数据一致性", consistency };
        const char *r9[] = { "主链表完整性", list_st };
        const char *r10[] = { "哈希索引完整性", hash_st };
        common_table_row_wrapped(2, r1, widths);
        common_table_row_wrapped(2, r2, widths);
        common_table_row_wrapped(2, r3, widths);
        common_table_row_wrapped(2, r4, widths);
        common_table_row_wrapped(2, r5, widths);
        common_table_row_wrapped(2, r6, widths);
        common_table_row_wrapped(2, r7, widths);
        common_table_row_wrapped(2, r8, widths);
        common_table_row_wrapped(2, r9, widths);
        common_table_row_wrapped(2, r10, widths);
    }
    common_table_border(widths, 2, "└", "┴", "┘");
}
/* 按二进制方式复制文件：成功返回 1，失败返回 0。 */
static int copy_file_binary(const char *src_path, const char *dst_path)
{
    FILE *src = fopen(src_path, "rb");
    if (src == NULL) {
        return 0;//如果源文件不存在，则返回0
    }
    FILE *dst = fopen(dst_path, "wb");
    if (dst == NULL) {
        fclose(src);
        return 0;
    }
    unsigned char buffer[4096]; // 隔离数据的缓冲区
    size_t nread;               // 本轮读取字节数
    /*多次读取源文件，并写入到目标文件*/
    while ((nread = fread(buffer, 1, sizeof(buffer), src)) > 0) {
        /* 写入字节数必须与读取字节数一致，否则视为复制失败。 */
        if (fwrite(buffer, 1, nread, dst) != nread) {
            fclose(src);
            fclose(dst);
            return 0;
        }
    }
    fclose(src);
    fclose(dst);
    return 1;
}
/* ==================== 2. 独立文件备份 ==================== */
static void backup_data_to_separate_files(void)
{
    char backup_dir[128];   // 备份目录名
    char account_path[256]; // account.txt 备份路径
    char book_path[256];    // book.txt 备份路径
    char record_path[256];  // records.txt 备份路径
    char payment_path[256]; // payments.txt 备份路径
    char current_dir[260];  // 当前工作目录
    time_t now = time(NULL);
    struct tm *tm_buf = localtime(&now);
    if (tm_buf == NULL) {
        common_style_println(COMMON_STYLE_ERROR, "获取系统时间失败，无法执行备份。");
        return;//如果获取系统时间失败，则直接返回
    }
    if (common_confirm_yes_no("确认现在创建数据备份文件吗？(y/n): ") != 1) {
        common_style_println(COMMON_STYLE_HINT, "已取消备份。");
        return;
    }
    save_all_data(); // 先保存数据，避免复制到旧数据
    snprintf(backup_dir, sizeof(backup_dir), // 生成时间戳目录名
             "backup_%04dY%02dM%02dD_%02dH%02dM%02dS",
             tm_buf->tm_year + 1900,
             tm_buf->tm_mon + 1,
             tm_buf->tm_mday,
             tm_buf->tm_hour,
             tm_buf->tm_min,
             tm_buf->tm_sec);
             /*创建备份目录*/
    if (_mkdir(backup_dir) != 0 && errno != EEXIST) {
        common_style_println(COMMON_STYLE_ERROR, "创建备份目录失败：%s", backup_dir);
        return;
    }
    /* 拼接每个备份文件的目标路径。 */
    snprintf(account_path, sizeof(account_path), "%s/account.txt", backup_dir);
    snprintf(book_path, sizeof(book_path), "%s/book.txt", backup_dir);
    snprintf(record_path, sizeof(record_path), "%s/records.txt", backup_dir);
    snprintf(payment_path, sizeof(payment_path), "%s/payments.txt", backup_dir);
    /*复制数据文件*/
    if (!copy_file_binary("account.txt", account_path) ||
        !copy_file_binary("book.txt", book_path) ||
        !copy_file_binary("records.txt", record_path) ||
        !copy_file_binary("payments.txt", payment_path)) {
        common_style_println(COMMON_STYLE_ERROR, "备份失败：复制数据文件时出错。");
        return;
    }
    common_style_println(COMMON_STYLE_SUCCESS, "备份成功。");
    /*打印备份目录位置*/
    if (_getcwd(current_dir, sizeof(current_dir)) != NULL) {
        common_style_println(COMMON_STYLE_HINT, "备份目录位置：%s\\%s", current_dir, backup_dir);
    } else {
        common_style_println(COMMON_STYLE_HINT, "备份目录位置：当前程序运行目录下的 %s", backup_dir);
    }
    common_style_println(COMMON_STYLE_HINT, "已生成备份文件：");
    printf("1. %s\n", account_path);
    printf("2. %s\n", book_path);
    printf("3. %s\n", record_path);
    printf("4. %s\n", payment_path);
}
/* ==================== 3. 清理已归还记录 ==================== */
static void cleanup_returned_records(void)
{
    int confirm = common_confirm_yes_no("确认清理所有已归还的借阅记录？此操作不可恢复！(y/n): ");
    if (confirm != 1) {
        common_style_println(COMMON_STYLE_HINT, "已取消清理操作。");
        return;
    }
    BorrowRecord *current_record = borrow_record_head; // 当前遍历节点
    int removed = 0;                                   // 已清理记录数
    while (current_record != NULL) {
        /* 先缓存 next，避免当前节点释放后链表断开导致无法继续遍历。 */
        BorrowRecord *next_record = current_record->next;
        if (current_record->is_returned == 1) {
            if (current_record->account != NULL) {
                common_slist_remove_node(
                    (void **)&current_record->account->borrow_list,
                    current_record,
                    offsetof(BorrowRecord, prev_account),
                    offsetof(BorrowRecord, next_account)
                );
            }
            if (current_record->book != NULL) {
                common_slist_remove_node(
                    (void **)&current_record->book->borrow_list,
                    current_record,
                    offsetof(BorrowRecord, prev_book),
                    offsetof(BorrowRecord, next_book)
                );
            }
            /* 同步从主链表和哈希桶中移除该记录。 */
            common_remove_node_with_hash(
                (void **)&borrow_record_head,
                (void **)borrow_buckets,
                HASH_BUCKET_COUNT,
                current_record->id,
                current_record,
                offsetof(BorrowRecord, prev),
                offsetof(BorrowRecord, next),
                offsetof(BorrowRecord, prev_hash),
                offsetof(BorrowRecord, next_hash)
            );
            free(current_record);
            removed++;
            if (borrow_record_count > 0) {
                /* 防御式处理，避免计数被减成负数。 */
                borrow_record_count--;
            }
        }
        current_record = next_record;
    }
    common_style_println(COMMON_STYLE_SUCCESS, "已清理 %d 条已归还记录。", removed);
}
/* ==================== 4. 修改管理员密码 ==================== */
static void change_admin_password(void)
{
    Account *user = account_get_current_user();
    if (user == NULL) {
        common_print_warning("请先登录管理员账户后再进入维护菜单。");
        return;
    }
    if (check_account_status(user, 1) != ERR_OK) {
        common_print_error("需要管理员权限方能执行维护操作。");
        return;
    }
    update_account_password(); // 更新当前管理员密码
}
/*根据用户的选择，执行相应的操作*/
static void system_maintenance_handle_choice(int choice)
{
    switch (choice) {
    case 1:
        system_health_check();
        common_wait_for_continue(NULL);
        break;
    case 2:
        backup_data_to_separate_files();
        common_wait_for_continue(NULL);
        break;
    case 3:
        cleanup_returned_records();
        common_wait_for_continue(NULL);
        break;
    case 4:
        change_admin_password();
        common_wait_for_continue(NULL);
        break;
    default:
        common_style_println(COMMON_STYLE_WARNING, "输入错误，请重新输入。");
        common_wait_for_continue(NULL);
        break;
    }
}

/*************************************************
  Function:       system_maintenance_menu
  Description:   系统维护：健康检查、备份、清理已归还记录、改管理员密码。
  Others:         需管理员登录；无权限时提示并返回。
*************************************************/
void system_maintenance_menu(void)
{
    Account *user = account_get_current_user();
    if (check_account_status(user, 1) != ERR_OK) {
        common_print_error("需要管理员权限，请先以管理员登录后再使用系统维护。");
        common_wait_for_continue(NULL);
        return;
    }

    while (1) {
        int choice;
        common_print_title("系统维护管理");
        common_print_menu_item(1, "系统健康检查");
        common_print_menu_item(2, "数据备份（独立备份目录）");
        common_print_menu_item(3, "清理已归还记录");
        common_print_menu_item(4, "修改管理员密码");
        common_print_menu_exit("返回主菜单");
        common_print_menu_end();
        common_print_menu_tip("备份会写入独立目录；清理已归还将不可恢复，操作前请谨慎。[0]=返回");
        choice = input_int("请选择（0-4）：", 0, 4, "输入错误。");
        if (choice == 0)
            return;
        system_maintenance_handle_choice(choice);
    }
}
