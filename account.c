/*
 * 模块：账户与权限
 * 说明：注册登录、会话、管理员对账户的维护；内置 ID 与哈希/主链表一致更新。
 */
#include "account.h"
#include "data.h"
#include "common.h"
#include "globals.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stddef.h>
#include <limits.h>
#include <errno.h>
static int account_next_id = 0;//账户自增ID
static int account_initialized = 0;//账户模块是否初始化
/* 菜单会话行是否展示当前账户（1：有会话；退出登录后置 0。模块首次就绪时若有默认 current_user 则置 1）。 */
static int account_banner_session_ok = 0;
/* 无数据文件时堆上创建的默认 admin；仅从磁盘加载账户时保持为 NULL。 */
static Account *g_builtin_default_account = NULL;//默认管理员账户
/*将角色转换为字符串*/
static const char *role_to_string(int role);
/*打印账户信息表格*/
static void account_print_profile_table(const Account *account, const char *title_banner);
/*判断账户是否为默认管理员账户*/
int account_is_builtin_default(const Account *account)
{
    return account != NULL && account == g_builtin_default_account;
}
/*释放账户堆上的内存*/
void account_notify_accounts_heap_freed(void)
{
    g_builtin_default_account = NULL;
}
/*账户模块的输入整数的函数，用于输入整数并取消*/
static int input_int_cancelable(const char *prompt,//提示信息
    int min,//最小值
    int max,//最大值
    int *out_value)//输出值，如果输入值为空，则返回错误
{
    char line[128];//输入字符串
    char *endptr = NULL;//指向输入字符串的结束位置
    long value;//输入的整数值
    //如果输出值为空，则返回错误
    if (out_value == NULL) {
        return ERR_PARAM;
    }
    while (1) {
        if (input_string_ex(prompt, line, sizeof(line), 1, "读取输入失败。") <= 0) {
            return ERR_PARAM;
        }
        if (line[0] == '\0') {
            return 0;//排除空的字符串（直接回车可取消）
        }
        errno = 0;//清空错误标志
        value = strtol(line, &endptr, 10);
        while (endptr != NULL && *endptr == ' ') {
            endptr++;//跳过空格
        }
        if (errno == ERANGE //输入值超出范围（ERANGE为溢出错误）
            || endptr == line ||//字符串里无数字或只有一个数字
             (endptr != NULL && *endptr != '\0') ||//字符串里有其他非数字的字符
              value < min || value > max//输入值不在范围内（min和max为输入值的限制）
            ) {
            common_style_println(COMMON_STYLE_WARNING, "输入错误，请输入%d-%d之间的整数；直接回车可取消。", min, max);
            continue;
        }
        *out_value = (int)value;//将输入值转换为整数并赋值给输出值
        return 1;//输入成功
    }
}
/*账户模块的输入浮点数的函数，用于输入浮点数并取消*/
static int input_float_cancelable(const char *prompt, double min, double max, double *out_value)
{
    char line[128];//输入字符串
    char *endptr = NULL;//指向输入字符串的结束位置
    double value;//输入的浮点数值

    if (out_value == NULL) {//如果输出值为空，则返回错误
        return ERR_PARAM;
    }
    while (1) {
        if (input_string_ex(prompt, line, sizeof(line), 1, "读取输入失败。") <= 0) {
            return ERR_PARAM;
        }
        if (line[0] == '\0') {
            return 0;//排除空的字符串（直接回车可取消）
        }
        errno = 0;//清空错误标志
        value = strtod(line, &endptr);
        while (endptr != NULL && *endptr == ' ') {
            endptr++;//跳过空格
        }
        if (errno == ERANGE //输入值超出范围（ERANGE为溢出错误）
            || endptr == line ||//字符串里无数字或只有一个数字
             (endptr != NULL && *endptr != '\0') ||//字符串里有其他非数字的字符
              value < min || value > max//输入值不在范围内（min和max为输入值的限制）
            ) {
            common_style_println(COMMON_STYLE_WARNING, "输入错误，请输入有效数字；直接回车可取消。");
            continue;
        }
        *out_value = value;
        return 1;
    }
}

/* 与空库时相同的建账方式：malloc、填字段、入双链与用户名哈希；成功则 account_count++。
 * is_builtin 为真时记入 g_builtin_default_account（仅用于无磁盘账户数据时的内置账户）。
 * 失败则打印错误并 exit，与原先 bootstrap 一致。 */
static Account *account_install_admin_with_template(const char *username, const char *password, const char *id_str, int is_builtin)
{
    Account *acc = (Account *)malloc(sizeof(Account));
    if (acc == NULL) {
        common_print_error("无法创建默认管理员账户（内存不足），程序无法继续。");
        exit(EXIT_FAILURE);
    }
    memset(acc, 0, sizeof(Account));
    acc->borrow_limit = 10;
    acc->total_borrow_count = 0;
    snprintf(acc->username, sizeof(acc->username), "%s", username);
    snprintf(acc->password, sizeof(acc->password), "%s", password);
    snprintf(acc->id, sizeof(acc->id), "%s", id_str);
    acc->fine = 0.0;
    acc->role = 1;
    acc->current_borrow_count = 0;
    if (is_builtin) {
        g_builtin_default_account = acc;
    }
    if (!common_dlist_push_front((void **)&account_head, acc, offsetof(Account, prev), offsetof(Account, next)) ||
        !common_hash_push_front((void **)account_buckets, HASH_BUCKET_COUNT, acc->username, acc,
            offsetof(Account, prev_hash), offsetof(Account, next_hash))) {
        common_slist_remove_node((void **)&account_head, acc, offsetof(Account, prev), offsetof(Account, next));
        free(acc);
        if (is_builtin) {
            g_builtin_default_account = NULL;
        }
        common_print_error("无法注册默认管理员账户到索引（内存不足），程序无法继续。");
        exit(EXIT_FAILURE);
    }
    account_count++;
    return acc;
}

/* 初始化账户模块与默认管理员 */
static void ensure_account_initialized(void)
{
    if (account_initialized) {
        return;//如果账户模块已经初始化，则返回
    }
    if (account_count > 0) {
        int max_id = 0;
        Account *first_admin = NULL;
        /* 遍历所有账户，找出最大 ID 并找到是否有管理员账户*/
        for (Account *cur = account_head; cur != NULL; cur = cur->next) {
            char *end = NULL;
            long id_value = strtol(cur->id, &end, 10);
            if (end != cur->id && id_value >= 0 && id_value <= INT_MAX && (int)id_value > max_id) {
                max_id = (int)id_value;
            }
            if (first_admin == NULL && cur->role == 1) {
                first_admin = cur;
            }
        }
        account_next_id = max_id;
        if (first_admin != NULL) {
            if (current_user == NULL) {
                current_user = first_admin;
            }
        } else {
            char idbuf[sizeof(((Account *)0)->id)];
            account_next_id++;
            snprintf(idbuf, sizeof(idbuf), "%d", account_next_id);
            current_user = account_install_admin_with_template("admin", "admin", idbuf, 0);
            common_print_warning(
                "未发现管理员（role=1）：已按默认模板补充管理员 admin（初始密码 admin），请登录后尽快修改密码。");
        }
    } else {
        account_install_admin_with_template("admin", "admin", "0", 1);
        account_next_id = 0;
        if (current_user == NULL) {
            current_user = g_builtin_default_account;//如果当前用户为空，则设置为默认管理员账户
        }
    }
    account_banner_session_ok = (current_user != NULL);
    if (current_user != NULL) {
        account_initialized = 1;
    }
}
/* 设置账户的下一个 ID */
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
/* 获取当前登录用户 （封装了全局变量current_user）*/
Account* account_get_current_user(void)
{
    ensure_account_initialized();
    /*在当前用户为空且账户头不为空时，找到第一个管理员账户*/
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
        return ERR_NOT_LOGIN;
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
        common_style_println(COMMON_STYLE_WARNING, "用户名已存在。");
        free(acc);
        return ERR_DUPLICATE;
    }
    account_next_id++;
    snprintf(acc->id, sizeof(acc->id), "%d", account_next_id);
    /*初始化账户信息*/
    acc->borrow_limit = 10;
    acc->total_borrow_count = 0;
    acc->fine = 0.0;
    acc->role = 0;
    acc->current_borrow_count = 0;
    /*插入链表和哈希表*/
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
    account_print_profile_table(acc, "========== 注册成功 ==========");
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
    memset(new_account, 0, sizeof(*new_account));//将内存清零
    /*循环输入用户名和密码*/
    while (1) {
        printf("=================登录=================\n");
        if (!input_account_data(new_account)) {
            common_style_println(COMMON_STYLE_HINT, "取消登录");
            free(new_account);
            return ERR_INVALID_ACCOUNT;
        }
        found = find_account_by_username(new_account->username);
        if (found == NULL) {
            common_style_println(COMMON_STYLE_WARNING, "未找到用户，请重新输入用户名或注册新用户");
            continue;
        }
        if (strcmp(new_account->password, found->password) != 0) {
            common_style_println(COMMON_STYLE_WARNING, "密码错误，请重新输入密码");
            continue;
        }
        {
            Account *prev_session = current_user;
            if (prev_session != NULL && prev_session != found) {
                common_style_println(COMMON_STYLE_HINT, "原账户「%s」已退出登录。", prev_session->username);
            }
        }
        common_style_println(COMMON_STYLE_SUCCESS, "登录成功，欢迎用户 %s", found->username);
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
        int bytes = common_utf8_char_bytes((unsigned char)*p);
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
/* 将账户名显示在指定宽度内，不足时用空格补齐 */
static void account_session_pad_to_width(int displayed_width, int target)
{
    while (displayed_width < target) {
        putchar(' ');
        displayed_width++;
    }
}
/* 打印当前用户信息 */
void account_print_menu_session_row(void)
{
    const int width = 70;
    char user_show[48];

    ensure_account_initialized();
    common_style_begin(COMMON_STYLE_TITLE);
    printf("║");
    common_style_end();
    printf("  ");
    if (!account_banner_session_ok || current_user == NULL) {
        const char *msg = "尚未登录，请从主菜单「登录 / 账户」进入并完成登录。";
        common_style_begin(COMMON_STYLE_HINT);
        common_print_field(msg, width);
        common_style_end();
    } else {
        const char *role_txt = current_user->role == 1 ? "管理员" : "读者";
        int u = 0;
        account_username_display_short(current_user->username, 7, user_show, sizeof(user_show));
        printf("账户名：");
        u += common_display_width("账户名：");
        printf("%s", user_show);
        u += common_display_width(user_show);
        printf("    权限：");
        u += common_display_width("    权限：");
        common_style_begin(current_user->role == 1 ? COMMON_STYLE_WARNING : COMMON_STYLE_SUCCESS);
        printf("%s", role_txt);
        common_style_end();
        u += common_display_width(role_txt);
        account_session_pad_to_width(u, width);
    }
    printf("  ");
    common_style_begin(COMMON_STYLE_TITLE);
    printf("║\n");
    common_style_end();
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
        common_style_println(COMMON_STYLE_WARNING, "请先登录。");
        return ERR_PERMISSION;
    }
    /*循环输入旧密码*/
    while (1) {
        if (phase == 0) {
            if (input_string_ex("请输入旧密码（直接回车可取消）: ", old_pwd, sizeof(old_pwd), 1, "读取输入失败。") <= 0) {
                common_style_println(COMMON_STYLE_HINT, "输入取消或失败。");
                return ERR_INVALID_ACCOUNT;
            }
            if (old_pwd[0] == '\0') {
                common_style_println(COMMON_STYLE_HINT, "取消修改密码。");
                return ERR_OK;
            }
            if (strcmp(current_user->password, old_pwd) != 0) {
                common_style_println(COMMON_STYLE_WARNING, "旧密码错误。请重新输入旧密码");
                continue;
            }
            phase = 1;
            continue;
        }
        break;
    }
    /*循环输入新密码*/
    while (1) {
        if (input_string_ex("请输入新密码（直接回车可取消）: ", new_pwd, sizeof(new_pwd), 1, "读取输入失败。") <= 0) {
            common_style_println(COMMON_STYLE_HINT, "输入取消。");
            return ERR_INVALID_ACCOUNT;
        }
        if (new_pwd[0] == '\0') {
            common_style_println(COMMON_STYLE_HINT, "取消修改密码。");
            return ERR_OK;
        }
        if (strcmp(new_pwd, current_user->password) == 0) {
            common_style_println(COMMON_STYLE_WARNING, "新密码不能与旧密码相同。");
            continue;
        }
        if (input_string_ex("请再次输入新密码（直接回车可取消）: ", confirm_pwd, sizeof(confirm_pwd), 1, "读取输入失败。") <= 0) {
            common_style_println(COMMON_STYLE_HINT, "输入取消。");
            return ERR_INVALID_ACCOUNT;
        }
        if (confirm_pwd[0] == '\0') {
            common_style_println(COMMON_STYLE_HINT, "取消修改密码。");
            return ERR_OK;
        }
        if (strcmp(new_pwd, confirm_pwd) != 0) {
            common_style_println(COMMON_STYLE_WARNING, "两次输入的密码不一致。");
            continue;
        }
        break;
    }
    snprintf(current_user->password, sizeof(current_user->password), "%s", new_pwd);
    common_style_println(COMMON_STYLE_SUCCESS, "密码修改成功。");
    return ERR_OK;
}


/* 与「查找账户」一致的双列表格：说明 | 当前信息。
 * 仅用于管理员维护他人账户时的展示；读者「登录 / 账户」主菜单的注册/登录/改密等流程不使用本函数。 */
static void account_print_profile_table(const Account *account, const char *title_banner)
{
    /*准备表格所需的宽度和文本*/
    int widths[] = {12, 4};
    char total_borrow_count_text[32];
    char current_borrow_count_text[32];
    char borrow_limit_text[32];
    char fine_text[48];
    const char *hdr[] = { "说明", "当前信息" };

    if (account == NULL) {
        return;
    }
    /*将账户信息转换为文本*/
    snprintf(total_borrow_count_text, sizeof(total_borrow_count_text), "%d", account->total_borrow_count);
    snprintf(current_borrow_count_text, sizeof(current_borrow_count_text), "%d", account->current_borrow_count);
    snprintf(borrow_limit_text, sizeof(borrow_limit_text), "%d", account->borrow_limit);
    snprintf(fine_text, sizeof(fine_text), "%.2f", account->fine);
    /*更新表格宽度*/
    common_update_table_width(&widths[0], hdr[0]);
    common_update_table_width(&widths[1], hdr[1]);
    common_update_table_width(&widths[0], "用户名");
    common_update_table_width(&widths[0], "密码");
    common_update_table_width(&widths[0], "账户编号");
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
    /*打印标题*/
    if (title_banner != NULL && title_banner[0] != '\0') {
        printf("\n%s\n", title_banner);
    }
    /*打印表格边框*/
    common_table_border(widths, 2, "┌", "┬", "┐");
    /*打印表格行*/
    common_table_row_wrapped(2, hdr, widths);
    common_table_border(widths, 2, "├", "┼", "┤");
    {
        const char *r1[] = { "用户名", account->username };
        const char *r2[] = { "密码", account->password };
        const char *r3[] = { "账户编号", account->id };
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

/*比较两个账户的所有信息是否全部相等*/
static int account_mutable_fields_equal(const Account *a, const Account *b)
{
    if (a == NULL || b == NULL) {
        return 0;
    }
    return strcmp(a->username, b->username) == 0 &&
           strcmp(a->password, b->password) == 0 &&
           a->role == b->role &&
           a->total_borrow_count == b->total_borrow_count &&
           a->current_borrow_count == b->current_borrow_count &&
           a->borrow_limit == b->borrow_limit &&
           a->fine == b->fine;
}
/* 放弃修改：仅恢复快照中的业务字段；绝不整体 memcpy(Account)，以免覆盖仍有效的 prev/next、borrow_list，
 * 或使用已过期的哈希链指针。用户名若已改则须先按「当前索引键」从哈希摘除，再写字段并重新入桶。 */
static void account_restore_from_snapshot(Account *account, const Account *snapshot)
{
    char cur_key[sizeof(account->username)];
    char snap_key[sizeof(snapshot->username)];

    if (account == NULL || snapshot == NULL) {
        return;
    }
    snprintf(cur_key, sizeof(cur_key), "%s", account->username);
    common_trim_inplace(cur_key);
    snprintf(snap_key, sizeof(snap_key), "%s", snapshot->username);
    common_trim_inplace(snap_key);
    /* 用户名若已改：先按当前索引键摘链；写字段后再按恢复后的用户名入桶（不可在恢复前 push 后 return）。 */
    if (strcmp(cur_key, snap_key) != 0) {
        int hidx = hash_bucket_index(cur_key, HASH_BUCKET_COUNT);
        if (!common_slist_remove_node((void **)&account_buckets[hidx], account,
                offsetof(Account, prev_hash), offsetof(Account, next_hash))) {
            common_print_error("放弃修改失败：无法从用户名索引移除当前项（避免数据不一致），已中止恢复。请重启程序后再试。");
            return;
        }
    }
    snprintf(account->username, sizeof(account->username), "%s", snapshot->username);
    snprintf(account->password, sizeof(account->password), "%s", snapshot->password);
    snprintf(account->id, sizeof(account->id), "%s", snapshot->id);
    account->role = snapshot->role;
    account->borrow_limit = snapshot->borrow_limit;
    account->total_borrow_count = snapshot->total_borrow_count;
    account->current_borrow_count = snapshot->current_borrow_count;
    account->fine = snapshot->fine;
    if (strcmp(cur_key, snap_key) != 0) {
        if (!common_hash_push_front((void **)account_buckets, HASH_BUCKET_COUNT, account->username, account,
                offsetof(Account, prev_hash), offsetof(Account, next_hash))) {
            common_print_error("放弃修改后无法将账户写回用户名索引，索引与内存可能不一致，请重启程序。");
        }
    }
}

/* 三列表格：与图书「修改前后对照」风格一致。 */
static void account_print_old_new_compare_table(const Account *before, const Account *after)
{
    int widths[3] = {12, 22, 22};
    char tb[32], ta[32], cb[32], ca[32], lb[32], la[32];
    char fb[48], fa[48];
    const char *hdr[] = { "项目", "修改前", "修改后" };
    int i;
    if (before == NULL || after == NULL) {
        return;
    }
    snprintf(tb, sizeof(tb), "%d", before->total_borrow_count);
    snprintf(ta, sizeof(ta), "%d", after->total_borrow_count);
    snprintf(cb, sizeof(cb), "%d", before->current_borrow_count);
    snprintf(ca, sizeof(ca), "%d", after->current_borrow_count);
    snprintf(lb, sizeof(lb), "%d", before->borrow_limit);
    snprintf(la, sizeof(la), "%d", after->borrow_limit);
    snprintf(fb, sizeof(fb), "%.2f", before->fine);
    snprintf(fa, sizeof(fa), "%.2f", after->fine);
    for (i = 0; i < 3; i++) {
        common_update_table_width(&widths[i], hdr[i]);
    }
    common_update_table_width(&widths[0], "用户名");
    common_update_table_width(&widths[1], before->username);
    common_update_table_width(&widths[2], after->username);
    common_update_table_width(&widths[0], "密码");
    common_update_table_width(&widths[1], before->password);
    common_update_table_width(&widths[2], after->password);
    common_update_table_width(&widths[0], "账户编号");
    common_update_table_width(&widths[1], before->id);
    common_update_table_width(&widths[2], after->id);
    common_update_table_width(&widths[0], "角色");
    common_update_table_width(&widths[1], role_to_string(before->role));
    common_update_table_width(&widths[2], role_to_string(after->role));
    common_update_table_width(&widths[0], "借书总次数");
    common_update_table_width(&widths[1], tb);
    common_update_table_width(&widths[2], ta);
    common_update_table_width(&widths[0], "当前在借数量");
    common_update_table_width(&widths[1], cb);
    common_update_table_width(&widths[2], ca);
    common_update_table_width(&widths[0], "借阅上限");
    common_update_table_width(&widths[1], lb);
    common_update_table_width(&widths[2], la);
    common_update_table_width(&widths[0], "罚款金额");
    common_update_table_width(&widths[1], fb);
    common_update_table_width(&widths[2], fa);

    printf("\n========== 修改前后对照 ==========\n");
    common_table_border(widths, 3, "┌", "┬", "┐");
    common_table_row_wrapped(3, hdr, widths);
    common_table_border(widths, 3, "├", "┼", "┤");
    {
        const char *r1[] = { "用户名", before->username, after->username };
        const char *r2[] = { "密码", before->password, after->password };
        const char *r3[] = { "账户编号", before->id, after->id };
        const char *r4[] = { "角色", role_to_string(before->role), role_to_string(after->role) };
        const char *r5[] = { "借书总次数", tb, ta };
        const char *r6[] = { "当前在借数量", cb, ca };
        const char *r7[] = { "借阅上限", lb, la };
        const char *r8[] = { "罚款金额", fb, fa };
        common_table_row_wrapped(3, r1, widths);
        common_table_row_wrapped(3, r2, widths);
        common_table_row_wrapped(3, r3, widths);
        common_table_row_wrapped(3, r4, widths);
        common_table_row_wrapped(3, r5, widths);
        common_table_row_wrapped(3, r6, widths);
        common_table_row_wrapped(3, r7, widths);
        common_table_row_wrapped(3, r8, widths);
    }
    common_table_border(widths, 3, "└", "┴", "┘");
}

/* 修改账户资料 */
int update_account_info(Account *account)
{
    ensure_account_initialized();
    Account snapshot;
    if (account == NULL)
        return ERR_PARAM;
    memcpy(&snapshot, account, sizeof(Account));//将账户信息复制到快照中
    /* 进入修改时展示一次资料表；编辑循环内保持原有多选菜单节奏，不在每一步重复整表。 */
    account_print_profile_table(account, "========== 当前账户资料 ==========");
    printf("说明：修改会直接体现在下方编辑结果中；选 0 结束时将对照修改前后，并可选择放弃修改。\n");
    while (1) {
        printf("请输入要修改的信息：1.用户名 2.密码 3.角色 4.借书总次数 5.当前在借数量 6.借阅上限 7.罚款金额 0.结束编辑并核对\n");
        int choice = input_int("请输入要修改的信息：", 0, 7, "输入错误，请输入0-7。");
        switch (choice) {
        case 1: {
            char new_username[sizeof(account->username)];
            char old_username_key[sizeof(account->username)];
            if (input_string_ex("请输入新的用户名（直接回车可取消）：", new_username, sizeof(new_username), 1, "读取输入失败。") <= 0
                || new_username[0] == '\0') {
                common_style_println(COMMON_STYLE_HINT, "取消修改用户名。");
                break;
            }
            common_trim_inplace(new_username);
            if (new_username[0] == '\0') {
                common_style_println(COMMON_STYLE_ERROR, "用户名不能为空。");
                break;
            }
            snprintf(old_username_key, sizeof(old_username_key), "%s", account->username);
            common_trim_inplace(old_username_key);
            if (strcmp(old_username_key, new_username) == 0) {
                common_style_println(COMMON_STYLE_HINT, "用户名未改变。");
                break;
            }
            if (find_account_by_username(new_username) != NULL) {
                common_style_println(COMMON_STYLE_WARNING, "用户名已存在。");
                break;
            }
            {
                int hidx = hash_bucket_index(old_username_key, HASH_BUCKET_COUNT);
                if (common_slist_remove_node((void **)&account_buckets[hidx], account,
                        offsetof(Account, prev_hash), offsetof(Account, next_hash)) == 0) {
                    common_style_println(COMMON_STYLE_ERROR, "内部错误：无法从用户名索引中移除旧项。");
                    break;
                }
            }
            snprintf(account->username, sizeof(account->username), "%s", new_username);
            /*如果无法将账户写回用户名索引，则恢复原名*/
            if (!common_hash_push_front((void **)account_buckets, HASH_BUCKET_COUNT, account->username, account,
                    offsetof(Account, prev_hash), offsetof(Account, next_hash))) {
                snprintf(account->username, sizeof(account->username), "%s", old_username_key);
                (void)common_hash_push_front((void **)account_buckets, HASH_BUCKET_COUNT, account->username, account,
                        offsetof(Account, prev_hash), offsetof(Account, next_hash));
                common_style_println(COMMON_STYLE_ERROR, "用户名索引更新失败（内存不足），已恢复原名。");
                break;
            }
            common_style_println(COMMON_STYLE_SUCCESS, "用户名已更新（查找索引已同步）。");
            break;
        }
        case 2: {
            char new_password[sizeof(account->password)];
            if (input_string_ex("请输入新的密码（直接回车可取消）：", new_password, sizeof(new_password), 1, "读取输入失败。") <= 0
                || new_password[0] == '\0') {
                common_style_println(COMMON_STYLE_HINT, "取消修改密码。");
                break;
            }
            snprintf(account->password, sizeof(account->password), "%s", new_password);
            break;
        }
        case 3: {
            int value;
            if (input_int_cancelable("请输入权限（0-1）（0表示普通读者，1表示管理员；直接回车可取消）：", 0, 1, &value) <= 0) {
                common_style_println(COMMON_STYLE_HINT, "取消修改角色。");
                break;
            }
            account->role = value;
            break;
        }
        case 4: {
            int value;
            if (input_int_cancelable("请输入新的借书总次数（直接回车可取消）：", 0, 1000000000, &value) <= 0) {
                common_style_println(COMMON_STYLE_HINT, "取消修改借书总次数。");
                break;
            }
            account->total_borrow_count = value;
            break;
        }
        case 5: {
            int value;
            if (input_int_cancelable("请输入当前在借数量（直接回车可取消）：", 0, 1000000000, &value) <= 0) {
                common_style_println(COMMON_STYLE_HINT, "取消修改当前在借数量。");
                break;
            }
            account->current_borrow_count = value;
            break;
        }
        case 6: {
            int value;
            if (input_int_cancelable("请输入借阅上限（直接回车可取消）：", 1, 1000000000, &value) <= 0) {
                common_style_println(COMMON_STYLE_HINT, "取消修改借阅上限。");
                break;
            }
            account->borrow_limit = value;
            break;
        }
        case 7: {
            double value;
            if (input_float_cancelable("请输入新的罚款金额（直接回车可取消）：", 0.0, 1000000000.0, &value) <= 0) {
                common_style_println(COMMON_STYLE_HINT, "取消修改罚款金额。");
                break;
            }
            account->fine = value;
            break;
        }
        case 0:
            if (account_mutable_fields_equal(&snapshot, account)) {
                common_print_hint("资料相对进入本界面时未改动，无需保存或放弃。");
                return ERR_OK;
            }
            account_print_old_new_compare_table(&snapshot, account);
            while (1) {
                int decision;
                printf("1. 确认保存并退出\n");
                printf("2. 放弃修改并退出（恢复为进入编辑前的资料）\n");
                printf("3. 返回继续编辑\n");
                decision = input_int("请选择（1-3）：", 1, 3, "输入错误，请输入 1-3。");
                if (decision == 1) {
                    common_print_success("已确认保留本次修改。");
                    return ERR_OK;
                }
                if (decision == 2) {
                    account_restore_from_snapshot(account, &snapshot);
                    common_print_hint("已放弃修改，账户资料已恢复为进入编辑前的状态。");
                    return ERR_OK;
                }
                printf("\n（返回继续编辑，仍使用下方菜单逐项操作。）\n");
                break;
            }
            break;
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
    /*取消默认账户的删除*/
    if (account_is_builtin_default(account)) {
        common_print_error("系统内置默认管理员账户（admin）不可删除。");
        common_print_hint("如需修改请直接编辑 account.txt（保持固定宽度与行格式），保存后重新启动程序。");
        return ERR_PERMISSION;
    }
    /*取消有借阅记录的账户的删除*/
    if (account->borrow_list != NULL) {
        common_print_warning("该账户仍有关联借阅记录，无法删除。");
        return ERR_BORROWED;
    }
    /*打印待删除账户资料*/
    account_print_profile_table(account, "========== 待删除账户资料 ==========");
    int choice = input_int("是否删除此账户？(输入1删除，输入0取消)", 0, 1,
                           "输入错误，请输入0-1。");
    if (choice == 1) {
        /*把账户的数据从链表和哈希表中移除*/
        if (common_confirm_yes_no("再次确认：将永久从系统移除该账户，是否继续？(y/n) ") != 1) {
            common_print_hint("已取消删除。");
            return ERR_OK;
        }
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
            common_print_success("删除成功。");
            return ERR_OK;
        } else {
            common_print_error("删除失败（节点不存在）。");
            return ERR_NOT_FOUND;
        }
    } else if (choice == 0) {
        common_print_hint("已取消删除。");
        return ERR_OK;
    } else {
        common_print_warning("输入错误。");
        return ERR_PARAM;
    }
}

/* 辅助：角色转字符串 */
static const char *role_to_string(int role)
{
    return role == 1 ? "管理员" : "读者";
}

/* 列出所有账户 */
int list_accounts(void)
{
    ensure_account_initialized();
    if (account_head == NULL) {
        common_style_println(COMMON_STYLE_HINT, "（暂无账户）");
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
    common_style_println(COMMON_STYLE_HINT, "共 %d 个账户", count);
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
                common_style_println(COMMON_STYLE_HINT, "取消查找账户。");
                return NULL;
            }
            Account *account = find_account_by_username(username);
            if (account == NULL) {
                common_style_println(COMMON_STYLE_WARNING, "未找到账户，请重新输入。");
                continue;
            }
            return account;
        }
        case 2: {
            char id[30];
            if (input_string_ex("请输入要查找的账户的id（直接回车可取消）：", id, sizeof(id), 1, "读取输入失败。") <= 0
                || id[0] == '\0') {
                common_style_println(COMMON_STYLE_HINT, "取消查找账户。");
                return NULL;
            }
            Account *account = find_account_by_id(id);
            if (account == NULL) {
                common_style_println(COMMON_STYLE_WARNING, "未找到账户，请重新输入。");
                continue;
            }
            return account;
        }
        case 0:
            common_style_println(COMMON_STYLE_HINT, "退出查找账户。");
            return NULL;
        default:
            common_style_println(COMMON_STYLE_WARNING, "输入错误，请重新输入。");
            continue;
        }
    }
}
/* 管理员账户子菜单的操作 */
static void account_admin_handle_choice(int choice)
{
    ensure_account_initialized();
    switch (choice) {
    case 1: {
        Account *account = select_find_account_type();
        if (account == NULL)
            break;
        account_print_profile_table(account, "========== 账户资料 ==========");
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
        common_style_println(COMMON_STYLE_WARNING, "输入错误，请重新输入。");
        common_wait_for_continue(NULL);
        break;
    }
}

/*************************************************
  Function:       account_admin_menu（内部）
  Description:   登录且为管理员时进入：查找/改/删账户、列全部；选 0 返回上一级。
  Called By:     account_admin_operation_menu
  Return:        ERR_OK 或 ERR_PERMISSION
*************************************************/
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

/*************************************************
  Function:       account_admin_operation_menu
  Description:   暴露给主程序的「账户管理员操作」入口，内部转调 account_admin_menu。
  Return:        同 account_admin_menu
*************************************************/
int account_admin_operation_menu(void)
{
    return account_admin_menu();
}

/*************************************************
  Function:       account_menu
  Description:   读者侧账户菜单：注册、登录、登出、改密；与管理员子菜单分离。
  Calls:         register_account, login_account, logout_account, update_account_password 等
*************************************************/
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
            common_style_println(COMMON_STYLE_WARNING, "输入错误，请重新输入。");
            continue;
        }
    }
}
