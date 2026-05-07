#include "account.h"
#include "data.h"
#include "common.h"
#include "input_steps.h"
#include "errcodes.h"
#include "globals.h"
#include "list_utils.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stddef.h>
#include <limits.h>
#include <errno.h>
static int account_next_id = 0;
static int account_initialized = 0;
/* 菜单会话行是否展示当前账户（1：有会话；退出登录后置 0。模块首次就绪时若有默认 current_user 则置 1）。 */
static int account_banner_session_ok = 0;
static Account default_admin_user = {
    .borrow_limit = 10,
    .total_borrow_count = 0,
    .username = "admin",
    .password = "admin",
    .id = "0",
    .fine = 0.0,
    .role = 1,
    .current_borrow_count = 0,
    .prev = NULL,
    .next = NULL,
    .next_hash = NULL,
    .prev_hash = NULL,
    .borrow_list = NULL
};

int account_is_builtin_default(const Account *account)
{
    return account != NULL && account == &default_admin_user;
}

static int input_int_cancelable(const char *prompt, int min, int max, int *out_value)
{
    char line[128];
    char *endptr = NULL;
    long value;

    if (out_value == NULL) {
        return -1;
    }
    while (1) {
        if (input_string_ex(prompt, line, sizeof(line), 1, "读取输入失败。") <= 0) {
            return -1;
        }
        if (line[0] == '\0') {
            return 0;
        }
        errno = 0;
        value = strtol(line, &endptr, 10);
        while (endptr != NULL && *endptr == ' ') {
            endptr++;
        }
        if (errno == ERANGE || endptr == line || (endptr != NULL && *endptr != '\0') || value < min || value > max) {
            printf("输入错误，请输入%d-%d之间的整数；直接回车可取消。\n", min, max);
            continue;
        }
        *out_value = (int)value;
        return 1;
    }
}

static int input_float_cancelable(const char *prompt, double min, double max, double *out_value)
{
    char line[128];
    char *endptr = NULL;
    double value;

    if (out_value == NULL) {
        return -1;
    }
    while (1) {
        if (input_string_ex(prompt, line, sizeof(line), 1, "读取输入失败。") <= 0) {
            return -1;
        }
        if (line[0] == '\0') {
            return 0;
        }
        errno = 0;
        value = strtod(line, &endptr);
        while (endptr != NULL && *endptr == ' ') {
            endptr++;
        }
        if (errno == ERANGE || endptr == line || (endptr != NULL && *endptr != '\0') || value < min || value > max) {
            printf("输入错误，请输入有效数字；直接回车可取消。\n");
            continue;
        }
        *out_value = value;
        return 1;
    }
}

/* 初始化账户模块与默认管理员 */
static void ensure_account_initialized(void)
{
    if (account_initialized) {
        return;
    }
    if (account_count > 0) {
        int max_id = 0;
        Account *first_admin = NULL;
        Account *cur = account_head;
        while (cur != NULL) {
            char *end = NULL;
            long id_value = strtol(cur->id, &end, 10);
            if (end != cur->id && id_value >= 0 && id_value <= INT_MAX && (int)id_value > max_id) {
                max_id = (int)id_value;
            }
            if (first_admin == NULL && cur->role == 1) {
                first_admin = cur;
            }
            cur = cur->next;
        }
        account_next_id = max_id;
        if (current_user == NULL) {
            current_user = first_admin;
        }
        account_initialized = 1;
        account_banner_session_ok = (current_user != NULL);
        return;
    }
    (void)common_dlist_push_front((void **)&account_head, &default_admin_user, offsetof(Account, prev), offsetof(Account, next));
    (void)common_hash_push_front((void **)account_buckets, HASH_BUCKET_COUNT, default_admin_user.username, &default_admin_user,
        offsetof(Account, prev_hash), offsetof(Account, next_hash));
    account_count = 1;
    account_next_id = 0;
    if (current_user == NULL) {
        current_user = &default_admin_user;
    }
    account_initialized = 1;
    account_banner_session_ok = (current_user != NULL);
}

void account_set_next_id(int next_id)
{
    if (next_id < 0) {
        next_id = 0;
    }
    account_next_id = next_id;
}
/* 录入账户时每步的提示文字 */
static const char *account_prompt_step(int step)
{
    switch (step) {
    case 0:
        return "请输入用户名: ";
    case 1:
        return "请输入密码: ";
    default:
        return NULL;
    }
}
/* 处理录入账户时每步的输入 */
static int account_apply_step(int step, const char *buffer, void *userdata)
{
    Account *account = (Account *)userdata;

    switch (step) {
    case 0:
        snprintf(account->username, sizeof(account->username), "%s", buffer);
        common_trim_inplace(account->username);
        break;
    case 1:
        snprintf(account->password, sizeof(account->password), "%s", buffer);
        break;
    default:
        break;
    }
    return 1;
}
/* 判断用户名是否匹配 */
static int account_username_match(const void *node, const void *key)//比较用户名是否相同
{
    const Account *a = (const Account *)node;
    const char *username = (const char *)key;
    return common_str_equal_trimmed(a->username, username);
}
/* 获取当前登录用户 */
Account* account_get_current_user(void)
{
    ensure_account_initialized();
    if (current_user == NULL && account_head != NULL) {
        Account *first_admin = NULL;
        Account *first_account = account_head;
        Account *current = account_head;
        while (current != NULL) {
            if (current->role == 1) {
                first_admin = current;
                break;
            }
            current = current->next;
        }
        current_user = (first_admin != NULL) ? first_admin : first_account;
    }
    return current_user;
}

/* 检查当前用户权限 */
int account_check_permission(Account *account, int required_role)
{
    ensure_account_initialized();
    if (account == NULL) {
        return ERR_NOT_FOUND;
    }
    switch (required_role) {
    case 0:
        return ERR_OK;
    case 1:
        if (account->role != 1) {
            return ERR_PERMISSION;
        }
        return ERR_OK;
    default:
        return ERR_PARAM;
    }
}

/* 检查账户状态 */
int check_account_status(Account *account, int role)
{
    return account_check_permission(account, role);
}

/* 按用户名查找账户 */
Account *find_account_by_username(const char *username)
{
    char key[sizeof(((Account *)0)->username)];
    ensure_account_initialized();
    if (username == NULL)
        return NULL;
    snprintf(key, sizeof(key), "%s", username);
    common_trim_inplace(key);
    if (key[0] == '\0')
        return NULL;
    return (Account *)common_hash_find_node(
        (void **)account_buckets,
        HASH_BUCKET_COUNT,
        key,
        offsetof(Account, next_hash),
        account_username_match);
}

/* 按编号查找账户 */
Account *find_account_by_id(const char *id)
{
    char key[sizeof(((Account *)0)->id)];
    ensure_account_initialized();
    if (id == NULL)
        return NULL;
    snprintf(key, sizeof(key), "%s", id);
    common_trim_inplace(key);
    if (key[0] == '\0')
        return NULL;
    Account *current = account_head;
    while (current != NULL) {
        if (common_str_equal_trimmed(current->id, key)) {
            return current;
        }
        current = current->next;
    }
    return NULL;
}

/* 交互式录入登录用用户名和密码 */
int input_account_data(Account *account)
{
    if (account == NULL)
        return 0;
    return common_input_multi_string_steps(
        "操作提示：输入 /b 可返回上一项；在用户名处直接回车可取消。\n",
        2,
        "输入不能为空，请重新输入。",
        account_prompt_step,
        account_apply_step,
        account);
}

/* 注册新账户 */
int register_account(void)
{
    ensure_account_initialized();
    Account *acc = (Account *)malloc(sizeof(Account));
    if (acc == NULL)
        return ERR_MEMORY;
    memset(acc, 0, sizeof(Account));
    if (!input_account_data(acc)) {
        free(acc);
        return ERR_INVALID_ACCOUNT;
    }
    if (find_account_by_username(acc->username) != NULL) {
        printf("用户名已存在。\n");
        free(acc);
        return ERR_DUPLICATE;
    }
    account_next_id++;
    snprintf(acc->id, sizeof(acc->id), "%d", account_next_id);
    acc->borrow_limit = 10;
    acc->total_borrow_count = 0;
    acc->fine = 0.0;
    acc->role = 0;
    acc->current_borrow_count = 0;
    if (!common_dlist_push_front((void **)&account_head, acc, offsetof(Account, prev), offsetof(Account, next))) {
        free(acc);
        return ERR_MEMORY;
    }
    if (!common_hash_push_front((void **)account_buckets, HASH_BUCKET_COUNT, acc->username, acc,
        offsetof(Account, prev_hash), offsetof(Account, next_hash))) {
        (void)common_slist_remove_node((void **)&account_head, acc, offsetof(Account, prev), offsetof(Account, next));
        free(acc);
        return ERR_MEMORY;
    }
    account_count++;
    printf("注册成功，您的账号编号为：%010d\n", account_next_id);
    return ERR_OK;
}

/* 用户登录 */
int login_account(void)
{
    ensure_account_initialized();
    Account *new_account;
    Account *found;

    new_account = (Account *)malloc(sizeof(Account));
    if (new_account == NULL)
        return ERR_MEMORY;
    memset(new_account, 0, sizeof(*new_account));

    while (1) {
        printf("=================登录=================\n");
        if (!input_account_data(new_account)) {
            printf("取消登录\n");
            free(new_account);
            return ERR_INVALID_ACCOUNT;
        }
        found = find_account_by_username(new_account->username);
        if (found == NULL) {
            printf("未找到用户，请重新输入用户名或注册新用户\n");
            continue;
        }
        if (strcmp(new_account->password, found->password) != 0) {
            printf("密码错误，请重新输入密码\n");
            continue;
        }
        printf("登录成功,欢迎用户%s\n", new_account->username);
        current_user = found;
        account_banner_session_ok = 1;
        free(new_account);
        return ERR_OK;
    }
}

/* 退出登录 */
void logout_account(void)
{
    ensure_account_initialized();
    current_user = NULL;
    account_banner_session_ok = 0;
}

static int account_utf8_char_bytes(unsigned char c)
{
    if (c < 0x80)
        return 1;
    if ((c & 0xE0) == 0xC0)
        return 2;
    if ((c & 0xF0) == 0xE0)
        return 3;
    if ((c & 0xF8) == 0xF0)
        return 4;
    return 1;
}

/* 菜单展示：最多保留前 keep_chars 个 UTF-8 字符，后续省略为「…」（与 common 表格逻辑一致，按码点截断） */
static void account_username_display_short(const char *username, int keep_chars, char *out, size_t outsz)
{
    const char *p;
    const char *start;
    int n;

    if (out == NULL || outsz == 0)
        return;
    out[0] = '\0';
    if (username == NULL || username[0] == '\0')
        return;
    start = username;
    p = username;
    n = 0;
    while (*p != '\0' && n < keep_chars) {
        int bytes = account_utf8_char_bytes((unsigned char)*p);
        int k;
        for (k = 0; k < bytes; k++) {
            if (p[k] == '\0') {
                bytes = k;
                break;
            }
        }
        if (bytes <= 0)
            break;
        p += bytes;
        n++;
    }
    if (*p == '\0')
        snprintf(out, outsz, "%.*s", (int)(p - start), start);
    else
        snprintf(out, outsz, "%.*s…", (int)(p - start), start);
}

static void account_session_pad_to_width(int displayed_width, int target)
{
    while (displayed_width < target) {
        putchar(' ');
        displayed_width++;
    }
}

void account_print_menu_session_row(void)
{
    const int width = 70;
    char user_show[48];
    const char *RST = common_color_reset();

    ensure_account_initialized();
    printf("%s║%s  ", common_color_title(), RST);
    if (!account_banner_session_ok || current_user == NULL) {
        int u = 0;
        printf("账户名：");
        u += common_display_width("账户名：");
        printf("%s没登录%s", common_color_warning(), RST);
        u += common_display_width("没登录");
        printf("    权限：");
        u += common_display_width("    权限：");
        printf("-");
        u += common_display_width("-");
        account_session_pad_to_width(u, width);
    } else {
        const char *role_txt = current_user->role == 1 ? "管理员" : "读者";
        const char *role_col = current_user->role == 1 ? common_color_warning() : common_color_success();
        int u = 0;
        account_username_display_short(current_user->username, 7, user_show, sizeof(user_show));
        printf("账户名：");
        u += common_display_width("账户名：");
        printf("%s", user_show);
        u += common_display_width(user_show);
        printf("    权限：");
        u += common_display_width("    权限：");
        printf("%s%s%s", role_col, role_txt, RST);
        u += common_display_width(role_txt);
        account_session_pad_to_width(u, width);
    }
    printf("  %s║%s\n", common_color_title(), RST);
}

/* 修改当前用户密码 */
int update_account_password(void)
{
    ensure_account_initialized();
    char old_pwd[50];
    char new_pwd[50];
    char confirm_pwd[50];
    int phase = 0;
    if (current_user == NULL) {
        printf("请先登录。\n");
        return ERR_PERMISSION;
    }

    while (1) {
        if (phase == 0) {
            if (input_string_ex("请输入旧密码（直接回车可取消）: ", old_pwd, sizeof(old_pwd), 1, "读取输入失败。") <= 0) {
                printf("输入取消或失败。\n");
                return ERR_INVALID_ACCOUNT;
            }
            if (old_pwd[0] == '\0') {
                printf("取消修改密码。\n");
                return ERR_OK;
            }
            if (strcmp(current_user->password, old_pwd) != 0) {
                printf("旧密码错误。请重新输入旧密码\n");
                continue;
            }
            phase = 1;
            continue;
        }
        break;
    }

    while (1) {
        if (input_string_ex("请输入新密码（直接回车可取消）: ", new_pwd, sizeof(new_pwd), 1, "读取输入失败。") <= 0) {
            printf("输入取消。\n");
            return ERR_INVALID_ACCOUNT;
        }
        if (new_pwd[0] == '\0') {
            printf("取消修改密码。\n");
            return ERR_OK;
        }
        if (strcmp(new_pwd, current_user->password) == 0) {
            printf("新密码不能与旧密码相同。\n");
            continue;
        }
        if (input_string_ex("请再次输入新密码（直接回车可取消）: ", confirm_pwd, sizeof(confirm_pwd), 1, "读取输入失败。") <= 0) {
            printf("输入取消。\n");
            return ERR_INVALID_ACCOUNT;
        }
        if (confirm_pwd[0] == '\0') {
            printf("取消修改密码。\n");
            return ERR_OK;
        }
        if (strcmp(new_pwd, confirm_pwd) != 0) {
            printf("两次输入的密码不一致。\n");
            continue;
        }
        break;
    }

    snprintf(current_user->password, sizeof(current_user->password), "%s", new_pwd);
    printf("密码修改成功。\n");
    return ERR_OK;
}


/* 修改账户资料 */
int update_account_info(Account *account)
{
    ensure_account_initialized();
    if (account == NULL)
        return ERR_PARAM;
    printf("此账户的用户名为：%s，密码为：%s，角色为：%d，借书总次数为：%d，当前在借数量为：%d，借阅上限为：%d，罚款金额为：%f\n",
           account->username, account->password, account->role, account->total_borrow_count,
           account->current_borrow_count, account->borrow_limit, account->fine);
    while (1) {
        printf("请输入要修改的信息：1.用户名 2.密码 3.角色 4.借书总次数 5.当前在借数量 6.借阅上限 7.罚款金额 0.确定并退出\n");
        int choice = input_int("请输入要修改的信息：", 0, 7, "输入错误，请输入0-7。");
        switch (choice) {
        case 1: {
            char new_username[sizeof(account->username)];
            if (input_string_ex("请输入新的用户名（直接回车可取消）：", new_username, sizeof(new_username), 1, "读取输入失败。") <= 0
                || new_username[0] == '\0') {
                printf("取消修改用户名。\n");
                break;
            }
            snprintf(account->username, sizeof(account->username), "%s", new_username);
            break;
        }
        case 2: {
            char new_password[sizeof(account->password)];
            if (input_string_ex("请输入新的密码（直接回车可取消）：", new_password, sizeof(new_password), 1, "读取输入失败。") <= 0
                || new_password[0] == '\0') {
                printf("取消修改密码。\n");
                break;
            }
            snprintf(account->password, sizeof(account->password), "%s", new_password);
            break;
        }
        case 3: {
            int value;
            if (input_int_cancelable("请输入权限（0-1）（0表示普通读者，1表示管理员；直接回车可取消）：", 0, 1, &value) <= 0) {
                printf("取消修改角色。\n");
                break;
            }
            account->role = value;
            break;
        }
        case 4: {
            int value;
            if (input_int_cancelable("请输入新的借书次数（直接回车可取消）：", 0, 1000000000, &value) <= 0) {
                printf("取消修改借书次数。\n");
                break;
            }
            account->current_borrow_count = value;
            break;
        }
        case 5: {
            int value;
            if (input_int_cancelable("请输入当前在借数量（直接回车可取消）：", 0, 1000000000, &value) <= 0) {
                printf("取消修改当前在借数量。\n");
                break;
            }
            account->total_borrow_count = value;
            break;
        }
        case 6: {
            int value;
            if (input_int_cancelable("请输入借阅上限（直接回车可取消）：", 1, 1000000000, &value) <= 0) {
                printf("取消修改借阅上限。\n");
                break;
            }
            account->borrow_limit = value;
            break;
        }
        case 7: {
            double value;
            if (input_float_cancelable("请输入新的罚款金额（直接回车可取消）：", 0.0, 1000000000.0, &value) <= 0) {
                printf("取消修改罚款金额。\n");
                break;
            }
            account->fine = value;
            break;
        }
        case 0:
            printf("修改成功，新的账户信息为：%s %s role=%d total_borrow_count=%d current_borrow_count=%d borrow_limit=%d fine=%f\n",
                   account->username, account->password, account->role, account->total_borrow_count,
                   account->current_borrow_count, account->borrow_limit, account->fine);
            printf("是否继续修改？(输入1继续修改，输入0确定并退出)\n");
            if (input_int("请输入要继续修改的信息：", 0, 1, "输入错误，请输入0-1。") == 0) {
                return ERR_OK;
            } else {
                continue;
            }
        default:
            break;
        }
    }
    return ERR_OK;
}

/* 删除账户 */
int delete_account(Account *account)
{
    ensure_account_initialized();
    if (account == NULL)
        return ERR_PARAM;
    if (account->borrow_list != NULL) {
        common_print_warning("该账户仍有关联借阅记录，无法删除。");
        return ERR_BORROWED;
    }

    printf("此账户的用户名为：%s，密码为：%s，角色为：%d，借书总次数为：%d，当前在借数量为：%d，借阅上限为：%d，罚款金额为：%f\n",
           account->username, account->password, account->role,
           account->total_borrow_count, account->current_borrow_count, account->borrow_limit, account->fine);

    int choice = input_int("是否删除此账户？(输入1删除，输入0取消)", 0, 1,
                           "输入错误，请输入0-1。");
    if (choice == 1) {
        if (common_remove_node_with_hash(
                (void **)&account_head,
                (void **)account_buckets,
                HASH_BUCKET_COUNT,
                account->username,
                account,
                offsetof(Account, prev),
                offsetof(Account, next),
                offsetof(Account, prev_hash),
                offsetof(Account, next_hash))) {
            if (account == current_user) {
                current_user = NULL;
                account_banner_session_ok = 0;
            }
            account_count--;
            free(account);
            printf("删除成功。\n");
            return ERR_OK;
        } else {
            printf("删除失败（节点不存在）。\n");
            return ERR_NOT_FOUND;
        }
    } else if (choice == 0) {
        printf("取消删除。\n");
        return ERR_OK;
    } else {
        printf("输入错误。\n");
        return ERR_PARAM;
    }
}

/* 辅助：角色转字符串 */
static const char *role_to_string(int role)
{
    return role == 1 ? "管理员" : "读者";
}

/* 列出所有账户（严格对齐表格） */
int list_accounts(void)
{
    ensure_account_initialized();
    if (account_head == NULL) {
        printf("（暂无账户）\n");
        return ERR_NOT_FOUND;
    }
    Account *current = account_head;
    int count = 0;
    int widths[] = {4, 6, 4, 2, 4, 6, 8, 8, 8};
    printf("================== 账户列表 ==================\n");
    common_update_table_width(&widths[0], "序号");
    common_update_table_width(&widths[1], "用户名");
    common_update_table_width(&widths[2], "密码");
    common_update_table_width(&widths[3], "ID");
    common_update_table_width(&widths[4], "角色");
    common_update_table_width(&widths[5], "总借阅");
    common_update_table_width(&widths[6], "当前在借");
    common_update_table_width(&widths[7], "借阅上限");
    common_update_table_width(&widths[8], "罚款金额");
    while (current != NULL) {
        count++;
        common_update_table_width_int(&widths[0], count);
        common_update_table_width(&widths[1], current->username);
        common_update_table_width(&widths[2], current->password);
        common_update_table_width(&widths[3], current->id);
        common_update_table_width(&widths[4], role_to_string(current->role));
        common_update_table_width_int(&widths[5], current->total_borrow_count);
        common_update_table_width_int(&widths[6], current->current_borrow_count);
        common_update_table_width_int(&widths[7], current->borrow_limit);
        common_update_table_width_double(&widths[8], current->fine);
        current = current->next;
    }
    current = account_head;
    count = 0;
    common_table_border(widths, 9, "┌", "┬", "┐");
    printf("│");
    common_table_cell("序号", widths[0]);
    common_table_cell("用户名", widths[1]);
    common_table_cell("密码", widths[2]);
    common_table_cell("ID", widths[3]);
    common_table_cell("角色", widths[4]);
    common_table_cell("总借阅", widths[5]);
    common_table_cell("当前在借", widths[6]);
    common_table_cell("借阅上限", widths[7]);
    common_table_cell("罚款金额", widths[8]);
    printf("\n");
    common_table_border(widths, 9, "├", "┼", "┤");
    while (current != NULL) {
        char w0[16], w5[16], w6[16], w7[16], w8[48];
        const char *row[9];
        count++;
        snprintf(w0, sizeof(w0), "%d", count);
        snprintf(w5, sizeof(w5), "%d", current->total_borrow_count);
        snprintf(w6, sizeof(w6), "%d", current->current_borrow_count);
        snprintf(w7, sizeof(w7), "%d", current->borrow_limit);
        snprintf(w8, sizeof(w8), "%.2f", current->fine);
        row[0] = w0;
        row[1] = current->username;
        row[2] = current->password;
        row[3] = current->id;
        row[4] = role_to_string(current->role);
        row[5] = w5;
        row[6] = w6;
        row[7] = w7;
        row[8] = w8;
        common_table_row_wrapped(9, row, widths);
        current = current->next;
    }
    common_table_border(widths, 9, "└", "┴", "┘");
    printf("共 %d 个账户\n", count);
    return ERR_OK;
}


/* 选择按用户名或编号查找账户 */
static Account *select_find_account_type(void)
{
    while (1) {
        printf("请选择要查找的账户的方式：1.用户名 2.id 0.退出\n");
        int choice = input_int("请选择你要进行的操作（0-2）：", 0, 2, "输入错误，请输入0-2。");
        switch (choice) {
        case 1: {
            char username[30];
            if (input_string_ex("请输入要查找的账户的用户名（直接回车可取消）：", username, sizeof(username), 1, "读取输入失败。") <= 0
                || username[0] == '\0') {
                printf("取消查找账户。\n");
                return NULL;
            }
            Account *account = find_account_by_username(username);
            if (account == NULL) {
                printf("未找到账户，请重新输入。\n");
                continue;
            }
            return account;
        }
        case 2: {
            char id[30];
            if (input_string_ex("请输入要查找的账户的id（直接回车可取消）：", id, sizeof(id), 1, "读取输入失败。") <= 0
                || id[0] == '\0') {
                printf("取消查找账户。\n");
                return NULL;
            }
            Account *account = find_account_by_id(id);
            if (account == NULL) {
                printf("未找到账户，请重新输入。\n");
                continue;
            }
            return account;
        }
        case 0:
            printf("退出查找账户。\n");
            return NULL;
        default:
            printf("输入错误，请重新输入。\n");
            continue;
        }
    }
}

static void account_admin_handle_choice(int choice)
{
    ensure_account_initialized();
    switch (choice) {
    case 1: {
        Account *account = select_find_account_type();
        if (account == NULL)
            break;
        {
            int widths[] = {12, 4};
            char total_borrow_count_text[32];
            char current_borrow_count_text[32];
            char borrow_limit_text[32];
            char fine_text[48];
            snprintf(total_borrow_count_text, sizeof(total_borrow_count_text), "%d", account->total_borrow_count);
            snprintf(current_borrow_count_text, sizeof(current_borrow_count_text), "%d", account->current_borrow_count);
            snprintf(borrow_limit_text, sizeof(borrow_limit_text), "%d", account->borrow_limit);
            snprintf(fine_text, sizeof(fine_text), "%.2f", account->fine);
            common_update_table_width(&widths[0], "项目");
            common_update_table_width(&widths[0], "用户名");
            common_update_table_width(&widths[0], "密码");
            common_update_table_width(&widths[0], "ID");
            common_update_table_width(&widths[0], "角色");
            common_update_table_width(&widths[0], "借书总次数");
            common_update_table_width(&widths[0], "当前在借数量");
            common_update_table_width(&widths[0], "借阅上限");
            common_update_table_width(&widths[0], "罚款金额");
            common_update_table_width(&widths[1], account->username);
            common_update_table_width(&widths[1], account->password);
            common_update_table_width(&widths[1], account->id);
            common_update_table_width(&widths[1], role_to_string(account->role));
            common_update_table_width(&widths[1], total_borrow_count_text);
            common_update_table_width(&widths[1], current_borrow_count_text);
            common_update_table_width(&widths[1], borrow_limit_text);
            common_update_table_width(&widths[1], fine_text);
            printf("================== 账户详情 ==================\n");
            common_table_border(widths, 2, "┌", "┬", "┐");
            {
                const char *hdr[] = { "项目", "值" };
                common_table_row_wrapped(2, hdr, widths);
            }
            common_table_border(widths, 2, "├", "┼", "┤");
            {
                const char *r1[] = { "用户名", account->username };
                const char *r2[] = { "密码", account->password };
                const char *r3[] = { "ID", account->id };
                const char *r4[] = { "角色", role_to_string(account->role) };
                const char *r5[] = { "借书总次数", total_borrow_count_text };
                const char *r6[] = { "当前在借数量", current_borrow_count_text };
                const char *r7[] = { "借阅上限", borrow_limit_text };
                const char *r8[] = { "罚款金额", fine_text };
                common_table_row_wrapped(2, r1, widths);
                common_table_row_wrapped(2, r2, widths);
                common_table_row_wrapped(2, r3, widths);
                common_table_row_wrapped(2, r4, widths);
                common_table_row_wrapped(2, r5, widths);
                common_table_row_wrapped(2, r6, widths);
                common_table_row_wrapped(2, r7, widths);
                common_table_row_wrapped(2, r8, widths);
            }
            common_table_border(widths, 2, "└", "┴", "┘");
        }
        common_wait_for_continue(NULL);
        break;
    }
    case 2: {
        Account *account = select_find_account_type();
        if (account == NULL)
            break;
        update_account_info(account);
        common_wait_for_continue(NULL);
        break;
    }
    case 3: {
        Account *account = select_find_account_type();
        if (account == NULL)
            break;
        delete_account(account);
        common_wait_for_continue(NULL);
        break;
    }
    case 4:
        list_accounts();
        common_wait_for_continue(NULL);
        break;
    default:
        printf("输入错误，请重新输入。\n");
        common_wait_for_continue(NULL);
        break;
    }
}

/* 管理员账户子菜单 */
static int account_admin_menu(void)
{
    ensure_account_initialized();
    if (check_account_status(current_user, 1) != ERR_OK) {
        common_print_warning("您没有权限访问此功能,请使用管理员账户登录");
        common_wait_for_continue(NULL);
        return ERR_PERMISSION;
    }
    while (1) {
        int choice;
        common_print_title("账户管理员操作");
        common_print_menu_item(1, "查找账户");
        common_print_menu_item(2, "修改账户信息");
        common_print_menu_item(3, "删除账户");
        common_print_menu_item(4, "列出所有账户");
        common_print_menu_exit("返回账户菜单");
        common_print_menu_end();
        common_print_menu_tip("涉及读者与管理员资料；查找后请核对再修改或删除，避免误伤账户。[0]=返回上一级");
        choice = input_int("请选择你要进行的操作（0-4）：", 0, 4, "输入错误，请输入0-4。");
        if (choice == 0)
            return ERR_OK;
        account_admin_handle_choice(choice);
    }
}

int account_admin_operation_menu(void)
{
    return account_admin_menu();
}

/* 账户管理主菜单 */
void account_menu(void)
{
    ensure_account_initialized();
    while (1) {
        int choice;
        common_print_title("登录 / 账户");
        common_print_menu_item(1, "注册账户");
        common_print_menu_item(2, "登录账户");
        common_print_menu_item(3, "退出登录");
        common_print_menu_item(4, "修改密码");
        common_print_menu_exit("返回主菜单");
        common_print_menu_end();
        common_print_menu_tip("[1]注册 [2]登录 [3]退出登录 [4]修改本人密码。维护他人账户请从主菜单「管理员操作」进入。[0]=回主菜单");
        choice = input_int("请选择你要进行的操作（0-4）：", 0, 4, "输入错误，请输入0-4。");
        switch (choice) {
        case 1:
            register_account();
            common_wait_for_continue(NULL);
            break;
        case 2:
            login_account();
            common_wait_for_continue(NULL);
            break;
        case 3: {
            Account *logged = account_get_current_user();
            if (logged == NULL) {
                common_print_hint("当前无登录会话，无需退出。");
                common_wait_for_continue(NULL);
                break;
            }
            if (common_confirm_yes_no("确定要退出当前账户吗？(y/n) ") != 1) {
                common_print_hint("已取消退出登录。");
                common_wait_for_continue(NULL);
                break;
            }
            logout_account();
            common_print_success("您已成功退出登录。");
            common_wait_for_continue(NULL);
            break;
        }
        case 4:
            update_account_password();
            common_wait_for_continue(NULL);
            break;
        case 0:
            return;
        default:
            printf("输入错误，请重新输入。\n");
            continue;
        }
    }
}
