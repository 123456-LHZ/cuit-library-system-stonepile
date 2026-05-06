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
static Account default_admin_user = {
    .borrow_limit = 10,
    .borrow_count = 0,
    .use_name = "admin",
    .password = "admin",
    .id = "0",
    .fine = 0.0,
    .role = 1,
    .borrow_num = 0,
    .prev = NULL,
    .next = NULL,
    .next_hash = NULL,
    .prev_hash = NULL,
    .borrow_list = NULL
};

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
        return;
    }
    (void)common_dlist_push_front((void **)&account_head, &default_admin_user, offsetof(Account, prev), offsetof(Account, next));
    (void)common_hash_push_front((void **)account_buckets, HASH_BUCKET_COUNT, default_admin_user.use_name, &default_admin_user,
        offsetof(Account, prev_hash), offsetof(Account, next_hash));
    account_count = 1;
    account_next_id = 0;
    if (current_user == NULL) {
        current_user = &default_admin_user;
    }
    account_initialized = 1;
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
        snprintf(account->use_name, sizeof(account->use_name), "%s", buffer);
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
    return strcmp(a->use_name, username) == 0;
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
    ensure_account_initialized();
    if (username == NULL)
        return NULL;
    return (Account *)common_hash_find_node(
        (void **)account_buckets,
        HASH_BUCKET_COUNT,
        username,
        offsetof(Account, next_hash),
        account_username_match);
}

/* 按编号查找账户 */
Account *find_account_by_id(const char *id)
{
    ensure_account_initialized();
    if (id == NULL)
        return NULL;
    Account *current = account_head;
    while (current != NULL) {
        if (strcmp(current->id, id) == 0) {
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
    if (find_account_by_username(acc->use_name) != NULL) {
        printf("用户名已存在。\n");
        free(acc);
        return ERR_DUPLICATE;
    }
    account_next_id++;
    snprintf(acc->id, sizeof(acc->id), "%d", account_next_id);
    acc->borrow_limit = 10;
    acc->borrow_count = 0;
    acc->fine = 0.0;
    acc->role = 0;
    acc->borrow_num = 0;
    if (!common_dlist_push_front((void **)&account_head, acc, offsetof(Account, prev), offsetof(Account, next))) {
        free(acc);
        return ERR_MEMORY;
    }
    if (!common_hash_push_front((void **)account_buckets, HASH_BUCKET_COUNT, acc->use_name, acc,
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
        found = find_account_by_username(new_account->use_name);
        if (found == NULL) {
            printf("未找到用户，请重新输入用户名或注册新用户\n");
            continue;
        }
        if (strcmp(new_account->password, found->password) != 0) {
            printf("密码错误，请重新输入密码\n");
            continue;
        }
        printf("登录成功,欢迎用户%s\n", new_account->use_name);
        current_user = found;
        free(new_account);
        return ERR_OK;
    }
}

/* 退出登录 */
void logout_account(void)
{
    ensure_account_initialized();
    current_user = NULL;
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
           account->use_name, account->password, account->role, account->borrow_count,
           account->borrow_num, account->borrow_limit, account->fine);
    while (1) {
        printf("请输入要修改的信息：1.用户名 2.密码 3.角色 4.借书总次数 5.当前在借数量 6.借阅上限 7.罚款金额 0.确定并退出\n");
        int choice = input_int("请输入要修改的信息：", 0, 7, "输入错误，请输入0-7。");
        switch (choice) {
        case 1: {
            char new_username[sizeof(account->use_name)];
            if (input_string_ex("请输入新的用户名（直接回车可取消）：", new_username, sizeof(new_username), 1, "读取输入失败。") <= 0
                || new_username[0] == '\0') {
                printf("取消修改用户名。\n");
                break;
            }
            snprintf(account->use_name, sizeof(account->use_name), "%s", new_username);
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
            account->borrow_num = value;
            break;
        }
        case 5: {
            int value;
            if (input_int_cancelable("请输入当前在借数量（直接回车可取消）：", 0, 1000000000, &value) <= 0) {
                printf("取消修改当前在借数量。\n");
                break;
            }
            account->borrow_count = value;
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
            printf("修改成功，新的账户信息为：%s %s role=%d borrow_count=%d borrow_num=%d borrow_limit=%d fine=%f\n",
                   account->use_name, account->password, account->role, account->borrow_count,
                   account->borrow_num, account->borrow_limit, account->fine);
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

    printf("此账户的用户名为：%s，密码为：%s，角色为：%d，借书总次数为：%d，当前在借数量为：%d，借阅上限为：%d，罚款金额为：%f\n",
           account->use_name, account->password, account->role,
           account->borrow_count, account->borrow_num, account->borrow_limit, account->fine);

    int choice = input_int("是否删除此账户？(输入1删除，输入0取消)", 0, 1,
                           "输入错误，请输入0-1。");
    if (choice == 1) {
        if (common_remove_node_with_hash(
                (void **)&account_head,
                (void **)account_buckets,
                HASH_BUCKET_COUNT,
                account->use_name,
                account,
                offsetof(Account, prev),
                offsetof(Account, next),
                offsetof(Account, prev_hash),
                offsetof(Account, next_hash))) {
            if (account == current_user) {
                current_user = NULL;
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

static void print_account_table_border(const int *widths, int count, const char *left, const char *middle, const char *right)
{
    printf("%s", left);
    for (int i = 0; i < count; i++) {
        for (int j = 0; j < widths[i] + 2; j++) {
            printf("─");
        }
        printf("%s", (i == count - 1) ? right : middle);
    }
    printf("\n");
}

static void print_account_table_cell(const char *text, int width)
{
    printf(" ");
    common_print_field(text, width);
    printf(" │");
}

static void print_account_table_int_cell(int value, int width)
{
    char text[32];
    snprintf(text, sizeof(text), "%d", value);
    printf(" ");
    common_print_field(text, width);
    printf(" │");
}

static void print_account_table_double_cell(double value, int width)
{
    char text[32];
    snprintf(text, sizeof(text), "%.2f", value);
    printf(" ");
    common_print_field(text, width);
    printf(" │");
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
    const int widths[] = {4, 10, 12, 8, 6, 6, 8, 8, 8};
    printf("================== 账户列表 ==================\n");
    print_account_table_border(widths, 9, "┌", "┬", "┐");
    printf("│");
    print_account_table_cell("序号", widths[0]);
    print_account_table_cell("用户名", widths[1]);
    print_account_table_cell("密码", widths[2]);
    print_account_table_cell("ID", widths[3]);
    print_account_table_cell("角色", widths[4]);
    print_account_table_cell("总借阅", widths[5]);
    print_account_table_cell("当前在借", widths[6]);
    print_account_table_cell("借阅上限", widths[7]);
    print_account_table_cell("罚款金额", widths[8]);
    printf("\n");
    print_account_table_border(widths, 9, "├", "┼", "┤");
    while (current != NULL) {
        count++;
        printf("│");
        print_account_table_int_cell(count, widths[0]);
        print_account_table_cell(current->use_name, widths[1]);
        print_account_table_cell(current->password, widths[2]);
        print_account_table_cell(current->id, widths[3]);
        print_account_table_cell(role_to_string(current->role), widths[4]);
        print_account_table_int_cell(current->borrow_count, widths[5]);
        print_account_table_int_cell(current->borrow_num, widths[6]);
        print_account_table_int_cell(current->borrow_limit, widths[7]);
        print_account_table_double_cell(current->fine, widths[8]);
        printf("\n");
        current = current->next;
    }
    print_account_table_border(widths, 9, "└", "┴", "┘");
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

/* 管理员账户子菜单 */
static int account_admin_menu(void)
{
    ensure_account_initialized();
    if (check_account_status(current_user, 1) != ERR_OK) {
        printf("您没有权限访问此功能,请使用管理员账户登录\n");
        common_wait_for_continue(NULL);
        return ERR_PERMISSION;
    }
    while (1) {
        printf("===========管理者操作系统===========\n");
        printf("1. 查找账户\n");
        printf("2. 修改账户信息\n");
        printf("3. 删除账户\n");
        printf("4. 列出所有账户\n");
        printf("0. 退出系统\n");
        int choice = input_int("请选择你要进行的操作（0-4）：", 0, 4, "输入错误，请输入0-4。");
        switch (choice) {
        case 1: {
            Account *account = select_find_account_type();
            if (account == NULL)
                continue;
            printf("================== 账户详情 ==================\n");
            printf("┌──────────────────────────────┬────────────────────────────────────────────┐\n");
            printf("│ 项目                         │ 值                                         │\n");
            printf("├──────────────────────────────┼────────────────────────────────────────────┤\n");
            printf("│ ");
            common_print_field("用户名", 28);
            printf(" │ ");
            common_print_field(account->use_name, 42);
            printf(" │\n");
            printf("│ ");
            common_print_field("密码", 28);
            printf(" │ ");
            common_print_field(account->password, 42);
            printf(" │\n");
            printf("│ ");
            common_print_field("ID", 28);
            printf(" │ ");
            common_print_field(account->id, 42);
            printf(" │\n");
            printf("│ ");
            common_print_field("角色", 28);
            printf(" │ ");
            common_print_field(role_to_string(account->role), 42);
            printf(" │\n");
            printf("│ ");
            common_print_field("借书总次数", 28);
            printf(" │ %-42d │\n", account->borrow_count);
            printf("│ ");
            common_print_field("当前在借数量", 28);
            printf(" │ %-42d │\n", account->borrow_num);
            printf("│ ");
            common_print_field("借阅上限", 28);
            printf(" │ %-42d │\n", account->borrow_limit);
            printf("│ ");
            common_print_field("罚款金额", 28);
            printf(" │ %-42.2f │\n", account->fine);
            printf("└──────────────────────────────┴────────────────────────────────────────────┘\n");
            common_wait_for_continue(NULL);
            break;
        }
        case 2: {
            Account *account = select_find_account_type();
            if (account == NULL)
                continue;
            update_account_info(account);
            common_wait_for_continue(NULL);
            break;
        }
        case 3: {
            Account *account = select_find_account_type();
            if (account == NULL)
                continue;
            delete_account(account);
            common_wait_for_continue(NULL);
            break;
        }
        case 4:
            list_accounts();
            common_wait_for_continue(NULL);
            break;
        case 0:
            return ERR_OK;
        default:
            printf("输入错误，请重新输入。\n");
            break;
        }
    }
}

/* 账户管理主菜单 */
void account_menu(void)
{
    ensure_account_initialized();
    while (1) {
        printf("===========账户管理系统===========\n");
        printf("1. 注册账户\n");
        printf("2. 登录账户\n");
        printf("3. 退出登录\n");
        printf("4. 修改密码\n");
        printf("5. 进入管理员操作系统\n");
        printf("0. 退出系统\n");
        int choice = input_int("请选择你要进行的操作（0-5）：", 0, 5, "输入错误，请输入0-5。");
        switch (choice) {
        case 1:
            register_account();
            common_wait_for_continue(NULL);
            break;
        case 2:
            login_account();
            common_wait_for_continue(NULL);
            break;
        case 3:
            logout_account();
            common_wait_for_continue(NULL);
            break;
        case 4:
            update_account_password();
            common_wait_for_continue(NULL);
            break;
        case 5:
            account_admin_menu();
            break;
        case 0:
            printf("退出系统\n");
            return;
        default:
            printf("输入错误，请重新输入。\n");
            continue;
        }
    }
}
