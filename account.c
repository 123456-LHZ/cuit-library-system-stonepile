#include "account.h"
#include "data.h"
#include "common.h"
#include "hash_utils.h"
#include "globals.h"
#include "list_utils.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stddef.h>

/* 注册 id 单调递增，仅本文件使用 */
static int account_next_id = 0;

/* 供 common_input_multi_string_steps 使用，签名与 common.h 中 typedef 一致 */
static const char *account_prompt_step(int step, void *userdata)
{
    (void)userdata;
    switch (step) {
    case 0:
        return "请输入用户名: ";
    case 1:
        return "请输入密码: ";
    default:
        return NULL;
    }
}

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
static int account_id_match(const void *node, const void *key)
{
    const Account *a = (const Account *)node;
    const char *id = (const char *)key;
    return strcmp(a->id, id) == 0;
}
static int account_username_match(const void *node, const void *key)
{
    const Account *a = (const Account *)node;
    const char *username = (const char *)key;
    return strcmp(a->use_name, username) == 0;
}
Account *find_account_by_username(const char *username)
{
    if (username == NULL)
        return NULL;
    return (Account *)common_hash_find_node(
        (void **)account_buckets,
        HASH_BUCKET_COUNT,
        username,
        offsetof(Account, next_hash),
        account_username_match);
}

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

int register_account(void)
{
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
    acc->fine = 0.0;
    acc->role = 0;
    acc->borrow_num = 0;
    acc->prev = NULL;
    acc->next = account_head;
    if (account_head != NULL)
        account_head->prev = acc;
    account_head = acc;
    int index = hash_bucket_index(acc->use_name, HASH_BUCKET_COUNT);
    acc->prev_hash = NULL;
    acc->next_hash = account_buckets[index];
    if (account_buckets[index] != NULL)
        account_buckets[index]->prev_hash = acc;
    account_buckets[index] = acc;
    account_count++;
    printf("注册成功，您的账号编号为：%010d\n", account_next_id);
    return ERR_OK;
}
int login_account(void)
{
    Account *new_account;
    Account *found;

    new_account = (Account *)malloc(sizeof(Account));
    if (new_account == NULL)
        return ERR_MEMORY;
    memset(new_account, 0, sizeof(*new_account));

    for (;;) {
        printf("================登录================\n");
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

void logout_account(void)
{
    current_user = NULL;
}
int update_account_password(void)
{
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
            if (input_string("请输入旧密码: ", old_pwd, sizeof(old_pwd), "密码不能为空。") <= 0) {
                printf("输入取消或失败。\n");
                return ERR_INVALID_ACCOUNT;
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
        if (input_string("请输入新密码: ", new_pwd, sizeof(new_pwd), "密码不能为空。") <= 0) {
            printf("输入取消。\n");
            return ERR_INVALID_ACCOUNT;
        }
        if (strcmp(new_pwd, current_user->password) == 0) {
            printf("新密码不能与旧密码相同。\n");
            continue;
        }
        if (input_string("请再次输入新密码: ", confirm_pwd, sizeof(confirm_pwd), "密码不能为空。") <= 0) {
            printf("输入取消。\n");
            return ERR_INVALID_ACCOUNT;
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
Account* find_account_by_id(const char *id){
    if (id == NULL)
        return NULL;
    return (Account *)common_hash_find_node(
        (void **)account_buckets,
        HASH_BUCKET_COUNT,
        id,
        offsetof(Account, next_hash),
        account_id_match);
}
int update_account_info(Account *account){
    if(account==NULL) return ERR_PARAM;
   printf("此账户的用户名为：%s，密码为：%s，角色为：%d，借书次数为：%d，罚款金额为：%f\n",account->use_name,account->password,account->role,account->borrow_num,account->fine);
   while(1){
    printf("请输入要修改的信息：1.用户名 2.密码 3.角色 4.借书次数 5.罚款金额 0.确定并退出\n");
    int choice = input_int("请输入要修改的信息：",0,5,"输入错误，请输入0-5。");
    switch(choice){
        case 1: 
            input_string("请输入新的用户名：",account->use_name,sizeof(account->use_name),"用户名不能为空。");
            break;
        case 2:
            input_string("请输入新的密码：",account->password,sizeof(account->password),"密码不能为空。");
            break;
        case 3:
            account->role = input_int("请输入权限（0-1）（0表示普通读者，1表示管理员）：", 0, 1, "输入错误，请输入0-1。");
            break;
        case 4:
            account->borrow_num = input_int("请输入新的借书次数：", 0, 1000000000, "输入错误，请输入0-1000000000。");
            break;
        case 5:
            account->fine = input_float("请输入新的罚款金额：", 0.0, 1000000000.0, "输入错误，请输入0.0-1000000000.0。");
            break;
        case 0:
        printf("修改成功，新的账户信息为：%s %s %d %d %f\n",account->use_name,account->password,account->role,account->borrow_num,account->fine);
        printf("是否继续修改？(输入1继续修改，输入0确定并退出)\n");
        if(input_int("请输入要继续修改的信息：",0,1,"输入错误，请输入0-1。") == 0){
            return ERR_OK;
        }else{
            continue;
        }
        default:
            break;
        }
    }
    return ERR_OK;
}
int delete_account(Account *account) {
    if (account == NULL) return ERR_PARAM;

    printf("此账户的用户名为：%s，密码为：%s，角色为：%d，借书次数为：%d，罚款金额为：%f\n",
           account->use_name, account->password, account->role,
           account->borrow_num, account->fine);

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
            // 如果删除的是当前登录用户，则登出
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
int list_accounts(void){
    if(account_head==NULL) return ERR_NOT_FOUND;
    Account *current=account_head;
    int count=0;
    printf("当前系统中已入库的账户个数为：%d\n",account_count);
    printf("账户信息如下：\n");
    while(current!=NULL){
        count++;
        printf("======================================第%d个账户信息====================================================\n",count);
        printf("用户名为：%s，密码为：%s，角色为：%d，借书次数为：%d，罚款金额为：%f,id: %s\n",current->use_name,current->password,current->role,current->borrow_num,current->fine,current->id);
        printf("====================================================================================\n");
        current=current->next;
    }
    return ERR_OK;
}