#include "system_maintenance.h"
#include "data.h"
#include "globals.h"
#include "account.h"
#include "record.h"
#include "common.h"
#include "errcodes.h"
#include "file_io.h"
#include "list_utils.h"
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
    printf("\n========== 系统健康检查 ==========\n");
    printf("账户数量：%d\n", account_count);
    printf("图书种类：%d\n", book_count);
    printf("借阅记录总数：%d\n", borrow_record_count);
    int borrowed_now = 0;//当前在借的册数
    BorrowRecord *current_record = borrow_record_head;
    while (current_record != NULL) {
        if (current_record->is_returned == 0) {
            borrowed_now++;
        }
        current_record = current_record->next;
    }
    printf("当前在借册数：%d\n", borrowed_now);
    int overdue_now = 0;//当前逾期的册数
    time_t now_time = time(NULL);
    current_record = borrow_record_head;
    while (current_record != NULL) {
        if (current_record->is_returned == 0 &&
            difftime(now_time, current_record->borrow_time) > FREE_DAYS * 86400) {
            overdue_now++;
        }
        current_record = current_record->next;
    }
    printf("当前逾期册数：%d\n", overdue_now);
    int book_borrowed = 0;//图书外借数
    int reader_borrowed = 0;//读者在借数
    Book *current_book = book_head;
    while (current_book != NULL) {
        book_borrowed += current_book->borrowed;
        current_book = current_book->next;
    }
    Account *current_account = account_head;
    while (current_account != NULL) {
        /* current_borrow_count 表示账户侧统计的在借数量。 */
        reader_borrowed += current_account->current_borrow_count;
        current_account = current_account->next;
    }
    if (book_borrowed == reader_borrowed) {
        printf("数据一致性：正常（图书外借数 = 读者在借数 = %d）\n", book_borrowed);
    } else {
        printf("数据一致性：异常！图书外借 %d != 读者在借 %d\n",
               book_borrowed, reader_borrowed);
    }
    int list_issues = 0;
    list_issues += check_account_list_integrity();
    list_issues += check_book_list_integrity();
    list_issues += check_record_list_integrity();
    if (list_issues == 0) {
        printf("链表状态：正常（完整性检查通过）\n");
    } else {
        printf("链表状态：异常（发现 %d 处不一致）\n", list_issues);
    }
        int hash_issues = check_hash_integrity();
        if (hash_issues == 0) {
            printf("哈希表状态：正常（索引完整性检查通过）\n");
        } else {
            printf("哈希表状态：异常（发现 %d 条哈希悬挂索引）\n", hash_issues);
        }
    printf("===================================\n");
}
/* 按二进制方式复制文件：成功返回 1，失败返回 0。 */
static int copy_file_binary(const char *src_path, const char *dst_path)
{
    FILE *src = fopen(src_path, "rb");
    if (src == NULL) {
        return 0;
    }
    FILE *dst = fopen(dst_path, "wb");
    if (dst == NULL) {
        fclose(src);
        return 0;
    }
    unsigned char buffer[4096]; // 分块复制缓冲区
    size_t nread;               // 本轮读取字节数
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
        printf("获取系统时间失败，无法执行备份。\n");
        return;
    }
    if (common_confirm_yes_no("确认现在创建数据备份文件吗？(y/n): ") != 1) {
        printf("已取消备份。\n");
        return;
    }
    save_all_data(); // 先落盘，避免复制到旧数据
    snprintf(backup_dir, sizeof(backup_dir), // 生成时间戳目录名
             "backup_%04d%02d%02d_%02d——%02d——%02d",
             tm_buf->tm_year + 1900,
             tm_buf->tm_mon + 1,
             tm_buf->tm_mday,
             tm_buf->tm_hour,
             tm_buf->tm_min,
             tm_buf->tm_sec);

    if (_mkdir(backup_dir) != 0 && errno != EEXIST) {
        printf("创建备份目录失败：%s\n", backup_dir);
        return;
    }
    /* 拼接每个备份文件的目标路径。 */
    snprintf(account_path, sizeof(account_path), "%s/account.txt", backup_dir);
    snprintf(book_path, sizeof(book_path), "%s/book.txt", backup_dir);
    snprintf(record_path, sizeof(record_path), "%s/records.txt", backup_dir);
    snprintf(payment_path, sizeof(payment_path), "%s/payments.txt", backup_dir);

    if (!copy_file_binary("account.txt", account_path) ||
        !copy_file_binary("book.txt", book_path) ||
        !copy_file_binary("records.txt", record_path) ||
        !copy_file_binary("payments.txt", payment_path)) {
        printf("备份失败：复制数据文件时出错。\n");
        return;
    }
    printf("备份成功。\n");
    if (_getcwd(current_dir, sizeof(current_dir)) != NULL) {
        printf("备份目录位置：%s\\%s\n", current_dir, backup_dir);
    } else {
        printf("备份目录位置：当前程序运行目录下的 %s\n", backup_dir);
    }
    printf("已生成备份文件：\n");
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
        printf("已取消清理操作。\n");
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
    printf("已清理 %d 条已归还记录。\n", removed);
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
        printf("输入错误，请重新输入。\n");
        common_wait_for_continue(NULL);
        break;
    }
}

/* ==================== 主菜单 ==================== */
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
