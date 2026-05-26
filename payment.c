/*
 * 模块：模拟支付
 * 说明：待缴罚金下单、订单列表、过期状态刷新；与 payment_order_head 及文件 payments.txt 对应。
 */
#include "payment.h"
#include "account.h"
#include "common.h"
#include "file_io.h"
#include "globals.h"
#include "record.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <conio.h>
#include <windows.h>

/*
 * 罚款支付：维护支付订单双向链表，提供控制台菜单（模拟支付、单条/全额缴罚款、订单列表）。
 * 订单落盘与其它数据一并由 save_all_data 统一保存；超时订单在展示或刷新时改为已过期。
 */

/* 模拟支付方式：存储 id 与菜单展示名集中维护，避免散落字符串 */
typedef struct {
    const char *stored_id;//存储 id(内部数据使用)
    const char *menu_label;//菜单展示名(用户界面显示)
} PaymentMethodSpec;

static const PaymentMethodSpec g_payment_methods[] = {
    { PAYMENT_STORE_ID_ALIPAY, "支付宝" },
    { PAYMENT_STORE_ID_WECHAT, "微信支付" },
    { PAYMENT_STORE_ID_BANK, "银行卡" },
};
#define PAYMENT_METHOD_CHOICE_COUNT ((int)(sizeof(g_payment_methods) / sizeof(g_payment_methods[0])))
/*返回支付方式的标签(用户界面显示)*/
const char *payment_method_label_for_stored(const char *stored_id)
{
    int i;
    if (stored_id == NULL || stored_id[0] == '\0') {
        return "-";//如果存储 id 为空，则返回"-"
    }
    /*找到对应的支付方式(用户界面显示)*/
    for (i = 0; i < PAYMENT_METHOD_CHOICE_COUNT; i++) {
        if (strcmp(stored_id, g_payment_methods[i].stored_id) == 0) {
            return g_payment_methods[i].menu_label;
        }
    }
    /* 历史数据或未知标识：无对应中文名则原样显示 stored_id */
    return stored_id;
}
/* 将金额中的微小浮点误差抹平：小于半分钱视为 0，便于罚款加减后与展示一致 */
static double normalize_amount(double value)
{
    return fabs(value) < 0.005 ? 0.0 : value;
}
/*设置支付订单的下一个ID（保证不为负数）*/
void payment_set_next_id(int next_id)
{
    payment_next_id = next_id < 0 ? 0 : next_id;
}
/*返回支付订单的状态文本(使用枚举类型)*/
const char *payment_status_text(int status)
{
    switch (status) {
    case PAYMENT_PENDING:
        return "待支付";
    case PAYMENT_PAID:
        return "已支付";
    case PAYMENT_CANCELLED:
        return "已取消";
    case PAYMENT_EXPIRED:
        return "已过期";
    default:
        return "未知";
    }
}
/* record_id 为 "ALL"（去空白后）表示全额订单，否则为单条记录；NULL 视为单条 */
static const char *payment_scope_text(const char *record_id)
{
    char buf[sizeof(((PaymentOrder *)0)->record_id) + 1];
    if (record_id == NULL) {
        return "单条记录";
    }
    snprintf(buf, sizeof(buf), "%s", record_id);
    common_trim_inplace(buf);
    return (strcmp(buf, "ALL") == 0) ? "全部欠款" : "单条记录";
}
/* 前向声明：供 format_remaining_time_text 调用，定义在 persist_payment_changes 之后 */
static long payment_remaining_seconds(PaymentOrder *order);
/* 按终端显示宽度累加列宽，供 common_table_* 对齐 */
static void update_table_width(int *width, const char *text)
{
    int display_width;
    if (width == NULL) {
        return;
    }
    display_width = common_display_width(text);
    if (display_width > *width) {
        *width = display_width;
    }
}
/* 写入两位小数字符串到 buffer，禁止越界 */
static void format_payment_amount(double amount, char *buffer, size_t buffer_size)
{
    if (buffer == NULL || buffer_size == 0) {
        return;
    }
    snprintf(buffer, buffer_size, "%.2f", amount);
}
/*格式化剩余时间（只在支付订单状态为待支付时显示）*/
static void format_remaining_time_text(PaymentOrder *order, char *buffer, size_t buffer_size)
{
    /*设置接受剩余时间的变量*/
    long remaining;
    long minutes;
    long seconds;
    if (buffer == NULL || buffer_size == 0) {
        return;
    }
    if (order == NULL || order->status != PAYMENT_PENDING) {
        snprintf(buffer, buffer_size, "-");
        return;
    }
    remaining = payment_remaining_seconds(order);//计算剩余时间
    minutes = remaining / 60;
    seconds = remaining % 60;
    snprintf(buffer, buffer_size, "%ld分%02ld秒", minutes, seconds);
}
/* 根据当前时间刷新待支付订单状态。 */
void payment_refresh_order_status(PaymentOrder *order)
{
    if (order == NULL || order->status != PAYMENT_PENDING) {
        return;
    }
    if (time(NULL) > order->expire_time) {
        order->status = PAYMENT_EXPIRED;
    }
}

/* 订单或账户罚款变更后统一落盘 */
static void persist_payment_changes(void)
{
    save_all_data();
}
/* 待支付：返回距 expire_time 的剩余秒数；非待支付或已到期则返回 0 */
static long payment_remaining_seconds(PaymentOrder *order)
{
    long remaining = 0;
    if (order == NULL || order->status != PAYMENT_PENDING) {
        return 0;
    }
    remaining = (long)difftime(order->expire_time, time(NULL));
    return remaining > 0 ? remaining : 0;//如果剩余时间大于0，则返回剩余时间，否则返回0
}
/*打印支付订单详情*/
static void print_order_detail(PaymentOrder *order)
{
    char create_text[32];//创建时间
    char expire_text[32];//过期时间
    char paid_text[32];//支付时间
    char amount_text[48];//支付金额
    char remaining_text[32];//剩余时间
    int widths[] = {8, 24};
    if (order == NULL) {
        return;
    }
    payment_refresh_order_status(order);
    format_payment_amount(order->amount, amount_text, sizeof(amount_text));
    format_remaining_time_text(order, remaining_text, sizeof(remaining_text));
    format_time_safe(order->create_time, create_text, sizeof(create_text));
    format_time_safe(order->expire_time, expire_text, sizeof(expire_text));
    format_time_safe(order->paid_time, paid_text, sizeof(paid_text));

    update_table_width(&widths[1], order->order_id);
    update_table_width(&widths[1], order->username);
    update_table_width(&widths[1], order->account_id);
    update_table_width(&widths[1], payment_scope_text(order->record_id));
    update_table_width(&widths[1], order->record_id);
    update_table_width(&widths[1], amount_text);
    update_table_width(&widths[1], payment_method_label_for_stored(order->method));
    update_table_width(&widths[1], payment_status_text(order->status));
    update_table_width(&widths[1], create_text);
    update_table_width(&widths[1], expire_text);
    update_table_width(&widths[1], paid_text);
    update_table_width(&widths[0], "剩余时间");
    update_table_width(&widths[1], remaining_text);

    printf("\n========== 支付订单信息 ==========\n");
    common_table_border(widths, 2, "┌", "┬", "┐");
    {
        const char *hrow[] = { "说明", "当前信息" };
        common_table_row_wrapped(2, hrow, widths);
    }
    common_table_border(widths, 2, "├", "┼", "┤");
    {
        const char *r1[] = { "订单号", order->order_id };
        const char *r2[] = { "用户名", order->username };
        const char *r3[] = { "账户编号", order->account_id };
        const char *r4[] = { "支付范围", payment_scope_text(order->record_id) };
        const char *r5[] = { "关联记录", order->record_id };
        const char *r6[] = { "支付金额", amount_text };
        const char *r7[] = { "支付方式", payment_method_label_for_stored(order->method) };
        const char *r8[] = { "订单状态", payment_status_text(order->status) };
        const char *r9[] = { "创建时间", create_text };
        const char *r10[] = { "过期时间", expire_text };
        const char *r11[] = { "支付时间", paid_text };
        const char *r12[] = { "剩余时间", remaining_text };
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
        common_table_row_wrapped(2, r11, widths);
        common_table_row_wrapped(2, r12, widths);
    }
    common_table_border(widths, 2, "└", "┴", "┘");
}
/* 头插双向链表 payment_order_head，并递增 payment_order_count */
static int insert_payment_order(PaymentOrder *order)
{
    if (order == NULL) {
        return ERR_PARAM;
    }
    if (!common_dlist_push_front((void **)&payment_order_head, order,
                                 offsetof(PaymentOrder, prev), offsetof(PaymentOrder, next))) {
        return ERR_MEMORY;
    }
    payment_order_count++;
    return ERR_OK;
}
/*选择支付方式（输出支付方式菜单）*/
static int choose_payment_method(char *method, size_t method_size)
{
    int choice = 0;
    int i;
    if (method == NULL || method_size == 0) {
        return 0;
    }
    printf("请选择模拟支付方式：\n");
    for (i = 0; i < PAYMENT_METHOD_CHOICE_COUNT; i++) {
        printf("%d. %s\n", i + 1, g_payment_methods[i].menu_label);
    }
    printf("0. 取消\n");
    {
        char hint[48];
        snprintf(hint, sizeof(hint), "请选择（0-%d）：", PAYMENT_METHOD_CHOICE_COUNT);
        choice = input_int(hint, 0, PAYMENT_METHOD_CHOICE_COUNT, "输入错误，请输入合法选项。");
    }
    if (choice >= 1 && choice <= PAYMENT_METHOD_CHOICE_COUNT) {
        snprintf(method, method_size, "%s", g_payment_methods[choice - 1].stored_id);
        return 1;
    }
    return 0;
}
/* 分配订单、生成 P****** 订单号、写基本信息并插入链表；失败则回滚 payment_next_id 与内存 */
static PaymentOrder *create_payment_order(Account *account, const char *record_id, double amount, const char *method)
{
    PaymentOrder *order = NULL;
    time_t now = time(NULL);
    if (account == NULL || record_id == NULL || method == NULL || amount <= 0.0) {
        return NULL;
    }
    order = (PaymentOrder *)malloc(sizeof(PaymentOrder));
    if (order == NULL) {
        return NULL;
    }
    memset(order, 0, sizeof(PaymentOrder));
    payment_next_id++;
    snprintf(order->order_id, sizeof(order->order_id), "P%06d", payment_next_id);
    snprintf(order->account_id, sizeof(order->account_id), "%s", account->id);
    snprintf(order->username, sizeof(order->username), "%s", account->username);
    snprintf(order->record_id, sizeof(order->record_id), "%s", record_id);
    common_trim_inplace(order->record_id);
    snprintf(order->method, sizeof(order->method), "%s", method);
    common_trim_inplace(order->method);
    order->amount = amount;
    order->status = PAYMENT_PENDING;
    order->create_time = now;
    order->expire_time = now + PAYMENT_EXPIRE_SECONDS;
    order->paid_time = 0;
    if (insert_payment_order(order) != ERR_OK) {
        free(order);
        payment_next_id--;
        return NULL;
    }
    persist_payment_changes();
    return order;
}
/* trim record_id 后按 id 查找，且必须属于 account，防止串用他人记录 */
static BorrowRecord *find_record_by_id_for_account(Account *account, const char *record_id)
{
    char key[sizeof(((BorrowRecord *)0)->id)];
    BorrowRecord *record = NULL;
    if (account == NULL || record_id == NULL) {
        return NULL;
    }
    snprintf(key, sizeof(key), "%s", record_id);
    common_trim_inplace(key);
    if (key[0] == '\0') {
        return NULL;
    }
    record = find_borrow_record_by_id(key);
    if (record == NULL || record->account != account) {
        return NULL;
    }
    return record;
}
/* 单条支付完成：账户总罚款减去本条，该记录罚款清零 */
static void apply_record_payment(Account *account, BorrowRecord *record)
{
    if (account == NULL || record == NULL || record->fine <= 0.0) {
        return;
    }
    account->fine = normalize_amount(account->fine - record->fine);
    record->fine = 0.0;
}
/* 全额订单：将所有已归还且仍欠罚款的记录清零，并清空账户汇总罚款 */
static void apply_all_payment(Account *account)
{
    BorrowRecord *record = NULL;
    if (account == NULL) {
        return;
    }
    record = account->borrow_list;
    while (record != NULL) {
        if (record->is_returned == 1 && record->fine > 0.0) {
            record->fine = 0.0;
        }
        record = record->next_account;
    }
    account->fine = 0.0;
}

/* 校验订单未过期；按 record_id 为 ALL 或单条应用罚款，置已支付并持久化 */
static int finish_payment_order(PaymentOrder *order, Account *account)
{
    BorrowRecord *record = NULL;
    if (order == NULL || account == NULL) {
        return ERR_PARAM;
    }
    payment_refresh_order_status(order);
    if (order->status == PAYMENT_EXPIRED) {
        common_style_println(COMMON_STYLE_WARNING, "订单已超时，无法支付。");
        return ERR_INVALID_ACCOUNT;
    }
    {
        char scope_id[sizeof(order->record_id)];
        snprintf(scope_id, sizeof(scope_id), "%s", order->record_id);
        common_trim_inplace(scope_id);
        if (strcmp(scope_id, "ALL") == 0) {
            apply_all_payment(account);
        } else {
            record = find_record_by_id_for_account(account, order->record_id);
            if (record == NULL || record->fine <= 0.0) {
                common_style_println(COMMON_STYLE_WARNING, "关联罚款记录不存在或已缴清。");
                return ERR_NOT_FOUND;
            }
            apply_record_payment(account, record);
        }
    }
    order->status = PAYMENT_PAID;
    order->paid_time = time(NULL);
    persist_payment_changes();
    common_style_println(COMMON_STYLE_SUCCESS, "支付成功，罚款已更新。");
    return ERR_OK;
}

/*
 * 待支付订单交互：重复打印详情直至过期或非待支付。
 * Windows 下每秒刷新剩余时间并支持键盘即时选择。
 */
static int handle_order_interaction(PaymentOrder *order, Account *account)
{
    if (order == NULL || account == NULL) {
        return ERR_PARAM;
    }
    while (1) {
        int previous_status = order->status;
        print_order_detail(order);
        if (previous_status == PAYMENT_PENDING && order->status == PAYMENT_EXPIRED) {
            persist_payment_changes();
        }
        if (order->status != PAYMENT_PENDING) {
            return ERR_OK;
        }
        printf("1. 确认支付\n");
        printf("2. 取消支付\n");
        printf("0. 返回（待支付订单将自动取消）\n");
        printf("等待输入时会实时刷新剩余时间。\n");
        while (order->status == PAYMENT_PENDING) {
            char remaining_text[32];
            format_remaining_time_text(order, remaining_text, sizeof(remaining_text));
            printf("\r剩余支付时间：%-12s  请选择（1确认 / 2取消 / 0返回）：", remaining_text);
            fflush(stdout);
            if (_kbhit()) {
                int key = _getch();
                printf("%c\n", key);
                if (key == '1') {
                    return finish_payment_order(order, account);
                }
                if (key == '2') {
                    order->status = PAYMENT_CANCELLED;
                    persist_payment_changes();
                    common_style_println(COMMON_STYLE_HINT, "订单已取消，罚款未改变。");
                    return ERR_OK;
                }
                if (key == '0') {
                    if (order->status == PAYMENT_PENDING) {
                        order->status = PAYMENT_CANCELLED;
                        persist_payment_changes();
                        common_style_println(COMMON_STYLE_HINT, "已退出支付流程，订单已自动取消，罚款未改变。");
                    }
                    return ERR_OK;
                }
                common_style_println(COMMON_STYLE_WARNING, "输入错误，请输入 1、2 或 0。");
            }
            Sleep(1000);
            payment_refresh_order_status(order);
        }
        persist_payment_changes();
        common_style_println(COMMON_STYLE_WARNING, "订单已过期。");
        print_order_detail(order);
        return ERR_OK;
    }
}

/* 汇总该账户所有「已归还且罚款>0」的待缴金额，用于菜单展示与全额订单 */
static double account_payable_fine(Account *account)
{
    double total = 0.0;
    BorrowRecord *record = NULL;
    if (account == NULL) {
        return 0.0;
    }
    record = account->borrow_list;
    while (record != NULL) {
        if (record->is_returned == 1 && record->fine > 0.0) {
            total += record->fine;
        }
        record = record->next_account;
    }
    return total;
}

/* 打印可缴罚款表格，返回符合条件的记录条数（无则表体为空） */
static int print_payable_records(Account *account)
{
    int count = 0;
    BorrowRecord *record = NULL;
    int widths[] = {4, 10, 14, 8, 19, 19, 6, 8};
    char return_time_text[32];
    char borrow_time_text[32];
    char fine_text[48];
    if (account == NULL) {
        return 0;
    }
    record = account->borrow_list;
    update_table_width(&widths[0], "序号");
    update_table_width(&widths[1], "记录ID");
    update_table_width(&widths[2], "ISBN");
    update_table_width(&widths[3], "书名");
    update_table_width(&widths[4], "借阅时间");
    update_table_width(&widths[5], "归还时间");
    update_table_width(&widths[6], "罚款状态");
    update_table_width(&widths[7], "罚款");
    while (record != NULL) {
        if (record->is_returned == 1 && record->fine > 0.0) {
            count++;
            format_payment_amount(record->fine, fine_text, sizeof(fine_text));
            update_table_width(&widths[1], record->id);
            common_update_table_width_trimmed(&widths[2], record->book ? record->book->isbn : "未知");
            common_update_table_width_trimmed(&widths[3], record->book ? record->book->title : "未知");
            update_table_width(&widths[4], format_time_safe(record->borrow_time, borrow_time_text, sizeof(borrow_time_text)));
            update_table_width(&widths[5], format_time_safe(record->return_time, return_time_text, sizeof(return_time_text)));
            update_table_width(&widths[6], "待缴纳");
            update_table_width(&widths[7], fine_text);
        }
        record = record->next_account;
    }
    record = account->borrow_list;
    printf("\n========== 可缴纳罚款记录 ==========\n");
    {
        common_table_border(widths, 8, "┌", "┬", "┐");
        printf("│");
        common_table_cell("序号", widths[0]);
        common_table_cell("记录ID", widths[1]);
        common_table_cell("ISBN", widths[2]);
        common_table_cell("书名", widths[3]);
        common_table_cell("借阅时间", widths[4]);
        common_table_cell("归还时间", widths[5]);
        common_table_cell("罚款状态", widths[6]);
        common_table_cell("罚款", widths[7]);
        printf("\n");
        common_table_border(widths, 8, "├", "┼", "┤");
        count = 0;
        while (record != NULL) {
            if (record->is_returned == 1 && record->fine > 0.0) {
                char cnt[16];
                const char *row[8];
                count++;
                format_payment_amount(record->fine, fine_text, sizeof(fine_text));
                snprintf(cnt, sizeof(cnt), "%d", count);
                row[0] = cnt;
                row[1] = record->id;
                char dis_isbn[40];
                char dis_title[120];
                common_trimmed_copy(dis_isbn, sizeof(dis_isbn), record->book ? record->book->isbn : "未知");
                common_trimmed_copy(dis_title, sizeof(dis_title), record->book ? record->book->title : "未知");
                row[2] = dis_isbn;
                row[3] = dis_title;
                row[4] = format_time_safe(record->borrow_time, borrow_time_text, sizeof(borrow_time_text));
                row[5] = format_time_safe(record->return_time, return_time_text, sizeof(return_time_text));
                row[6] = "待缴纳";
                row[7] = fine_text;
                common_table_row_wrapped(8, row, widths);
            }
            record = record->next_account;
        }
        common_table_border(widths, 8, "└", "┴", "┘");
    }
    if (count == 0) {
        common_style_println(COMMON_STYLE_HINT, "暂无需要缴纳的已归还罚款。");
    }
    printf("====================================\n");
    return count;
}

/* 全额缴纳等场景：与系统内其它「说明 | 当前信息」风格一致 */
static void payment_print_payable_summary_table(Account *account, double total)
{
    int widths[] = {16, 36};
    char total_buf[64];
    char lim[32], cur[32];
    const char *hdr[] = { "说明", "当前信息" };
    if (account == NULL) {
        return;
    }
    snprintf(total_buf, sizeof(total_buf), "%.2f 元", total);
    snprintf(lim, sizeof(lim), "%d", account->borrow_limit);
    snprintf(cur, sizeof(cur), "%d", account->current_borrow_count);

    update_table_width(&widths[0], hdr[0]);
    update_table_width(&widths[1], hdr[1]);
    update_table_width(&widths[0], "用户名");
    update_table_width(&widths[0], "账户编号");
    update_table_width(&widths[0], "借阅上限");
    update_table_width(&widths[0], "当前在借数量");
    update_table_width(&widths[0], "可缴纳罚款合计");
    update_table_width(&widths[1], account->username);
    update_table_width(&widths[1], account->id);
    update_table_width(&widths[1], lim);
    update_table_width(&widths[1], cur);
    update_table_width(&widths[1], total_buf);

    printf("\n========== 罚款缴纳概要 ==========\n");
    common_table_border(widths, 2, "┌", "┬", "┐");
    common_table_row_wrapped(2, hdr, widths);
    common_table_border(widths, 2, "├", "┼", "┤");
    {
        const char *r1[] = { "用户名", account->username };
        const char *r2[] = { "账户编号", account->id };
        const char *r3[] = { "借阅上限", lim };
        const char *r4[] = { "当前在借数量", cur };
        const char *r5[] = { "可缴纳罚款合计", total_buf };
        common_table_row_wrapped(2, r1, widths);
        common_table_row_wrapped(2, r2, widths);
        common_table_row_wrapped(2, r3, widths);
        common_table_row_wrapped(2, r4, widths);
        common_table_row_wrapped(2, r5, widths);
    }
    common_table_border(widths, 2, "└", "┴", "┘");
}

/* 在可缴列表中按序号选择一条记录；0 取消，无记录返回 NULL */
static BorrowRecord *select_payable_record(Account *account)
{
    int choice = 0;
    int index = 0;
    BorrowRecord *record = NULL;
    int count = print_payable_records(account);
    if (count <= 0) {
        return NULL;
    }
    choice = input_int("请选择要支付的记录序号（0取消）：", 0, count, "输入错误。");
    if (choice == 0) {
        return NULL;
    }
    record = account->borrow_list;
    while (record != NULL) {
        if (record->is_returned == 1 && record->fine > 0.0) {
            index++;
            if (index == choice) {
                return record;
            }
        }
        record = record->next_account;
    }
    return NULL;
}

/* 菜单入口：选一条待缴记录 → 选支付方式 → 创建订单并进入支付交互 */
static int pay_one_record(Account *account)
{
    char method[20] = {0};
    BorrowRecord *record = select_payable_record(account);
    PaymentOrder *order = NULL;
    if (record == NULL) {
        common_style_println(COMMON_STYLE_HINT, "已取消单条罚款支付。");
        return ERR_OK;
    }
    if (!choose_payment_method(method, sizeof(method))) {
        common_style_println(COMMON_STYLE_HINT, "已取消支付。");
        return ERR_OK;
    }
    order = create_payment_order(account, record->id, record->fine, method);
    if (order == NULL) {
        common_style_println(COMMON_STYLE_ERROR, "创建支付订单失败。");
        return ERR_MEMORY;
    }
    return handle_order_interaction(order, account);
}

/* 订单 record_id 固定为 "ALL"，支付成功后 apply_all_payment 一次清账 */
static int pay_all_fines(Account *account)
{
    char method[20] = {0};
    double total = account_payable_fine(account);
    PaymentOrder *order = NULL;
    if (total <= 0.0) {
        common_style_println(COMMON_STYLE_HINT, "当前没有可缴纳罚款。");
        return ERR_OK;
    }
    payment_print_payable_summary_table(account, total);
    if (common_confirm_yes_no("确认生成全额支付订单吗？(y/n): ") != 1) {
        common_style_println(COMMON_STYLE_HINT, "已取消全额支付。");
        return ERR_OK;
    }
    if (!choose_payment_method(method, sizeof(method))) {
        common_style_println(COMMON_STYLE_HINT, "已取消支付。");
        return ERR_OK;
    }
    order = create_payment_order(account, "ALL", total, method);
    if (order == NULL) {
        common_style_println(COMMON_STYLE_ERROR, "创建支付订单失败。");
        return ERR_MEMORY;
    }
    return handle_order_interaction(order, account);
}

/* 双向链表尾结点（最早插入的订单，订单号通常最小） */
static PaymentOrder *payment_order_list_tail(PaymentOrder *head)
{
    PaymentOrder *p = head;
    if (p == NULL) {
        return NULL;
    }
    while (p->next != NULL) {
        p = p->next;
    }
    return p;
}

/*
 * 从链表尾向头打印订单表（与插入顺序相反展示时序一致）。
 * filter_account 非 NULL 时只显示该账户；若某单由待支付变为过期则置 *status_changed。
 */
static int print_payment_order_table(Account *filter_account, int *status_changed)
{
    PaymentOrder *order;
    int count = 0;
    int widths[] = {4, 8, 6, 6, 8, 8, 6, 8, 8, 19, 19, 19, 8};
    const char *headers[] = {
        "序号", "订单号", "用户名", "账户编号", "支付范围", "关联记录", "金额",
        "支付方式", "状态", "创建时间", "过期时间", "支付时间", "剩余时间"
    };
    int i;
    for (i = 0; i < 13; i++) {
        update_table_width(&widths[i], headers[i]);
    }
    order = payment_order_list_tail(payment_order_head);
    while (order != NULL) {
        int previous_status = order->status;
        int matched = (filter_account == NULL || common_str_equal_trimmed(order->account_id, filter_account->id));
        payment_refresh_order_status(order);
        if (previous_status == PAYMENT_PENDING && order->status == PAYMENT_EXPIRED) {
            if (status_changed != NULL) {
                *status_changed = 1;
            }
        }
        if (matched) {
            char index_text[32];
            char amount_text[48];
            char create_text[32];
            char expire_text[32];
            char paid_text[32];
            char remaining_text[32];
            count++;
            snprintf(index_text, sizeof(index_text), "%d", count);
            format_payment_amount(order->amount, amount_text, sizeof(amount_text));
            format_time_safe(order->create_time, create_text, sizeof(create_text));
            format_time_safe(order->expire_time, expire_text, sizeof(expire_text));
            format_time_safe(order->paid_time, paid_text, sizeof(paid_text));
            format_remaining_time_text(order, remaining_text, sizeof(remaining_text));
            update_table_width(&widths[0], index_text);
            update_table_width(&widths[1], order->order_id);
            update_table_width(&widths[2], order->username);
            update_table_width(&widths[3], order->account_id);
            update_table_width(&widths[4], payment_scope_text(order->record_id));
            update_table_width(&widths[5], order->record_id);
            update_table_width(&widths[6], amount_text);
            update_table_width(&widths[7], payment_method_label_for_stored(order->method));
            update_table_width(&widths[8], payment_status_text(order->status));
            update_table_width(&widths[9], create_text);
            update_table_width(&widths[10], expire_text);
            update_table_width(&widths[11], paid_text);
            update_table_width(&widths[12], remaining_text);
        }
        order = order->prev;
    }
    if (count <= 0) {
        return 0;
    }
    printf("\n========== 支付订单列表 ==========\n");
    common_table_border(widths, 13, "┌", "┬", "┐");
    common_table_row_wrapped(13, headers, widths);
    common_table_border(widths, 13, "├", "┼", "┤");
    order = payment_order_list_tail(payment_order_head);
    count = 0;
    while (order != NULL) {
        int matched = (filter_account == NULL || common_str_equal_trimmed(order->account_id, filter_account->id));
        payment_refresh_order_status(order);
        if (matched) {
            char amount_text[48];
            char create_text[32];
            char expire_text[32];
            char paid_text[32];
            char remaining_text[32];
            char index_text[32];
            const char *row[13];
            count++;
            format_payment_amount(order->amount, amount_text, sizeof(amount_text));
            format_time_safe(order->create_time, create_text, sizeof(create_text));
            format_time_safe(order->expire_time, expire_text, sizeof(expire_text));
            format_time_safe(order->paid_time, paid_text, sizeof(paid_text));
            format_remaining_time_text(order, remaining_text, sizeof(remaining_text));
            snprintf(index_text, sizeof(index_text), "%d", count);
            row[0] = index_text;
            row[1] = order->order_id;
            row[2] = order->username;
            row[3] = order->account_id;
            row[4] = payment_scope_text(order->record_id);
            row[5] = order->record_id;
            row[6] = amount_text;
            row[7] = payment_method_label_for_stored(order->method);
            row[8] = payment_status_text(order->status);
            row[9] = create_text;
            row[10] = expire_text;
            row[11] = paid_text;
            row[12] = remaining_text;
            common_table_row_wrapped(13, row, widths);
        }
        order = order->prev;
    }
    common_table_border(widths, 13, "└", "┴", "┘");
    return count;
}

/* 当前登录用户查看自己的订单列表，若有订单刚过期则保存 */
int list_my_payment_orders(void)
{
    Account *account = account_get_current_user();
    int status_changed = 0;
    int count;
    if (account == NULL) {
        common_print_warning("请先登录后再查看支付订单。");
        return ERR_NOT_LOGIN;
    }
    count = print_payment_order_table(account, &status_changed);
    if (count == 0) {
        common_style_println(COMMON_STYLE_HINT, "暂无支付订单。");
    } else {
        common_style_println(COMMON_STYLE_HINT, "共 %d 条支付订单。", count);
    }
    if (status_changed) {
        persist_payment_changes();
    }
    return ERR_OK;
}

/* 管理员或全局视角：不传账户过滤，列出全部订单 */
int list_all_payment_orders(void)
{
    int status_changed = 0;
    int count = print_payment_order_table(NULL, &status_changed);
    if (count == 0) {
        common_style_println(COMMON_STYLE_HINT, "暂无支付订单。");
    } else {
        common_style_println(COMMON_STYLE_HINT, "共 %d 条支付订单。", count);
    }
    if (status_changed) {
        persist_payment_changes();
    }
    return ERR_OK;
}

/*************************************************
  Function:       payment_menu
  Description:   当前登录用户缴纳罚金相关订单的交互循环；未登录返回 ERR_NOT_LOGIN。
  Return:        循环退出一般为 ERR_OK；未登录 ERR_NOT_LOGIN
*************************************************/
int payment_menu(void)
{
    Account *account = account_get_current_user();
    if (account == NULL) {
        common_print_error("请先登录账户后再处理罚款支付。");
        return ERR_NOT_LOGIN;
    }
    while (1) {
        char account_summary[128];
        common_print_title("罚款支付");
        snprintf(account_summary, sizeof(account_summary),
                 "当前账户：%s  ID：%s  欠款：%.2f 元",
                 account->username, account->id, account_payable_fine(account));
        common_style_begin(COMMON_STYLE_TITLE);
        printf("║");
        common_style_end();
        printf("  ");
        common_print_field(account_summary, 70);
        printf("  ");
        common_style_begin(COMMON_STYLE_TITLE);
        printf("║\n");
        common_style_end();
        common_print_menu_separator();
        common_print_menu_item(1, "查看可缴纳罚款记录");
        common_print_menu_item(2, "按单条记录支付");
        common_print_menu_item(3, "缴清全部欠款");
        common_print_menu_item(4, "查看我的支付订单");
        common_print_menu_exit("返回借阅功能");
        common_print_menu_end();
        common_print_menu_tip("欠款以黄条上方汇总为准；大单支付前请再次确认金额与记录。[0]=返回借阅菜单");
        switch (input_int("请选择（0-4）：", 0, 4, "输入错误，请输入0-4。")) {
        case 1:
            print_payable_records(account);
            common_wait_for_continue(NULL);
            break;
        case 2:
            pay_one_record(account);
            common_wait_for_continue(NULL);
            break;
        case 3:
            pay_all_fines(account);
            common_wait_for_continue(NULL);
            break;
        case 4:
            list_my_payment_orders();
            common_wait_for_continue(NULL);
            break;
        case 0:
            return ERR_OK;
        default:
            break;
        }
    }
}
