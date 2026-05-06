#include "payment.h"
#include "account.h"
#include "common.h"
#include "errcodes.h"
#include "globals.h"
#include "list_utils.h"
#include "record.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double normalize_amount(double value)
{
    return fabs(value) < 0.005 ? 0.0 : value;
}

void payment_set_next_id(int next_id)
{
    payment_next_id = next_id < 0 ? 0 : next_id;
}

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

static const char *payment_scope_text(const char *record_id)
{
    return (record_id != NULL && strcmp(record_id, "ALL") == 0) ? "全部欠款" : "单条记录";
}

void payment_refresh_order_status(PaymentOrder *order)
{
    if (order == NULL || order->status != PAYMENT_PENDING) {
        return;
    }
    if (time(NULL) > order->expire_time) {
        order->status = PAYMENT_EXPIRED;
    }
}

static long payment_remaining_seconds(PaymentOrder *order)
{
    long remaining = 0;
    if (order == NULL || order->status != PAYMENT_PENDING) {
        return 0;
    }
    remaining = (long)difftime(order->expire_time, time(NULL));
    return remaining > 0 ? remaining : 0;
}

static void print_order_detail(PaymentOrder *order)
{
    char create_text[32];
    char expire_text[32];
    char paid_text[32];
    if (order == NULL) {
        return;
    }
    payment_refresh_order_status(order);
    printf("\n========== 支付订单信息 ==========\n");
    printf("订单号：%s\n", order->order_id);
    printf("账户：%s（ID: %s）\n", order->username, order->account_id);
    printf("支付范围：%s\n", payment_scope_text(order->record_id));
    printf("关联记录：%s\n", order->record_id);
    printf("支付金额：%.2f 元\n", order->amount);
    printf("支付方式：%s\n", order->method);
    printf("订单状态：%s\n", payment_status_text(order->status));
    printf("创建时间：%s\n", format_time_safe(order->create_time, create_text, sizeof(create_text)));
    printf("过期时间：%s\n", format_time_safe(order->expire_time, expire_text, sizeof(expire_text)));
    printf("支付时间：%s\n", format_time_safe(order->paid_time, paid_text, sizeof(paid_text)));
    if (order->status == PAYMENT_PENDING) {
        printf("剩余支付时间：%ld 秒\n", payment_remaining_seconds(order));
    }
    printf("==================================\n");
}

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

static int choose_payment_method(char *method, size_t method_size)
{
    int choice = 0;
    if (method == NULL || method_size == 0) {
        return 0;
    }
    printf("请选择模拟支付方式：\n");
    printf("1. 支付宝\n");
    printf("2. 微信支付\n");
    printf("3. 银行卡\n");
    printf("0. 取消\n");
    choice = input_int("请选择（0-3）：", 0, 3, "输入错误，请输入0-3。");
    switch (choice) {
    case 1:
        snprintf(method, method_size, "%s", "Alipay");
        return 1;
    case 2:
        snprintf(method, method_size, "%s", "WeChat");
        return 1;
    case 3:
        snprintf(method, method_size, "%s", "BankCard");
        return 1;
    default:
        return 0;
    }
}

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
    snprintf(order->username, sizeof(order->username), "%s", account->use_name);
    snprintf(order->record_id, sizeof(order->record_id), "%s", record_id);
    snprintf(order->method, sizeof(order->method), "%s", method);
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
    return order;
}

static BorrowRecord *find_record_by_id_for_account(Account *account, const char *record_id)
{
    BorrowRecord *record = NULL;
    if (account == NULL || record_id == NULL) {
        return NULL;
    }
    record = account->borrow_list;
    while (record != NULL) {
        if (strcmp(record->id, record_id) == 0) {
            return record;
        }
        record = record->next_account;
    }
    return NULL;
}

static void apply_record_payment(Account *account, BorrowRecord *record)
{
    if (account == NULL || record == NULL || record->fine <= 0.0) {
        return;
    }
    account->fine = normalize_amount(account->fine - record->fine);
    record->fine = 0.0;
}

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

static int finish_payment_order(PaymentOrder *order, Account *account)
{
    BorrowRecord *record = NULL;
    if (order == NULL || account == NULL) {
        return ERR_PARAM;
    }
    payment_refresh_order_status(order);
    if (order->status == PAYMENT_EXPIRED) {
        printf("订单已超时，无法支付。\n");
        return ERR_INVALID_ACCOUNT;
    }
    if (strcmp(order->record_id, "ALL") == 0) {
        apply_all_payment(account);
    } else {
        record = find_record_by_id_for_account(account, order->record_id);
        if (record == NULL || record->fine <= 0.0) {
            printf("关联罚款记录不存在或已缴清。\n");
            return ERR_NOT_FOUND;
        }
        apply_record_payment(account, record);
    }
    order->status = PAYMENT_PAID;
    order->paid_time = time(NULL);
    printf("支付成功，罚款已更新。\n");
    return ERR_OK;
}

static int handle_order_interaction(PaymentOrder *order, Account *account)
{
    int choice = 0;
    if (order == NULL || account == NULL) {
        return ERR_PARAM;
    }
    while (1) {
        print_order_detail(order);
        if (order->status != PAYMENT_PENDING) {
            return ERR_OK;
        }
        printf("1. 确认支付\n");
        printf("2. 取消支付\n");
        printf("3. 刷新剩余时间\n");
        printf("0. 返回\n");
        choice = input_int("请选择（0-3）：", 0, 3, "输入错误，请输入0-3。");
        payment_refresh_order_status(order);
        if (order->status == PAYMENT_EXPIRED) {
            print_order_detail(order);
            return ERR_OK;
        }
        switch (choice) {
        case 1:
            return finish_payment_order(order, account);
        case 2:
            order->status = PAYMENT_CANCELLED;
            printf("订单已取消，罚款未改变。\n");
            return ERR_OK;
        case 3:
            break;
        case 0:
            return ERR_OK;
        default:
            break;
        }
    }
}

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

static int print_payable_records(Account *account)
{
    int count = 0;
    BorrowRecord *record = NULL;
    char return_time_text[32];
    if (account == NULL) {
        return 0;
    }
    record = account->borrow_list;
    printf("\n========== 可缴纳罚款记录 ==========\n");
    {
        const int widths[] = {4, 10, 14, 24, 19, 8};
        common_table_border(widths, 6, "┌", "┬", "┐");
        printf("│");
        common_table_cell("序号", widths[0]);
        common_table_cell("记录ID", widths[1]);
        common_table_cell("ISBN", widths[2]);
        common_table_cell("书名", widths[3]);
        common_table_cell("归还时间", widths[4]);
        common_table_cell("罚款", widths[5]);
        printf("\n");
        common_table_border(widths, 6, "├", "┼", "┤");
        while (record != NULL) {
            if (record->is_returned == 1 && record->fine > 0.0) {
                count++;
                printf("│");
                common_table_cell_int(count, widths[0]);
                common_table_cell(record->id, widths[1]);
                common_table_cell(record->book ? record->book->isbn : "未知", widths[2]);
                common_table_cell(record->book ? record->book->title : "未知", widths[3]);
                common_table_cell(
                    format_time_safe(record->return_time, return_time_text, sizeof(return_time_text)),
                    widths[4]);
                common_table_cell_double(record->fine, widths[5]);
                printf("\n");
            }
            record = record->next_account;
        }
        common_table_border(widths, 6, "└", "┴", "┘");
    }
    if (count == 0) {
        printf("暂无需要缴纳的已归还罚款。\n");
    }
    printf("====================================\n");
    return count;
}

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

static int pay_one_record(Account *account)
{
    char method[20] = {0};
    BorrowRecord *record = select_payable_record(account);
    PaymentOrder *order = NULL;
    if (record == NULL) {
        printf("已取消单条罚款支付。\n");
        return ERR_OK;
    }
    if (!choose_payment_method(method, sizeof(method))) {
        printf("已取消支付。\n");
        return ERR_OK;
    }
    order = create_payment_order(account, record->id, record->fine, method);
    if (order == NULL) {
        printf("创建支付订单失败。\n");
        return ERR_MEMORY;
    }
    return handle_order_interaction(order, account);
}

static int pay_all_fines(Account *account)
{
    char method[20] = {0};
    double total = account_payable_fine(account);
    PaymentOrder *order = NULL;
    if (total <= 0.0) {
        printf("当前没有可缴纳罚款。\n");
        return ERR_OK;
    }
    printf("当前账户可缴纳罚款合计：%.2f 元\n", total);
    if (common_confirm_yes_no("确认生成全额支付订单吗？(y/n): ") != 1) {
        printf("已取消全额支付。\n");
        return ERR_OK;
    }
    if (!choose_payment_method(method, sizeof(method))) {
        printf("已取消支付。\n");
        return ERR_OK;
    }
    order = create_payment_order(account, "ALL", total, method);
    if (order == NULL) {
        printf("创建支付订单失败。\n");
        return ERR_MEMORY;
    }
    return handle_order_interaction(order, account);
}

int list_my_payment_orders(void)
{
    Account *account = account_get_current_user();
    PaymentOrder *order = payment_order_head;
    int count = 0;
    if (account == NULL) {
        printf("请先登录。\n");
        return ERR_NOT_LOGIN;
    }
    while (order != NULL) {
        payment_refresh_order_status(order);
        if (strcmp(order->account_id, account->id) == 0) {
            count++;
            print_order_detail(order);
        }
        order = order->next;
    }
    if (count == 0) {
        printf("暂无支付订单。\n");
    } else {
        printf("共 %d 条支付订单。\n", count);
    }
    return ERR_OK;
}

int list_all_payment_orders(void)
{
    PaymentOrder *order = payment_order_head;
    int count = 0;
    while (order != NULL) {
        count++;
        print_order_detail(order);
        order = order->next;
    }
    if (count == 0) {
        printf("暂无支付订单。\n");
    } else {
        printf("共 %d 条支付订单。\n", count);
    }
    return ERR_OK;
}

int payment_menu(void)
{
    Account *account = account_get_current_user();
    if (account == NULL) {
        printf("请先登录。\n");
        return ERR_NOT_LOGIN;
    }
    while (1) {
        common_print_title("罚款支付");
        printf("%s║%s  当前账户：%-12s ID：%-10s 欠款：%8.2f 元  %s║%s\n",
               common_color_title(), common_color_reset(),
               account->use_name, account->id, account_payable_fine(account),
               common_color_title(), common_color_reset());
        printf("%s╠════════════════════════════════════════════════╣%s\n", common_color_title(), common_color_reset());
        common_print_menu_item(1, "查看可缴纳罚款记录");
        common_print_menu_item(2, "按单条记录支付");
        common_print_menu_item(3, "缴清全部欠款");
        common_print_menu_item(4, "查看我的支付订单");
        common_print_menu_exit("返回借阅功能");
        common_print_menu_end();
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
