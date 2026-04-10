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

/* 仅 account.c 内部使用：不要写进 account.h，也不要在其他 .c 里调用 */
static const char *account_prompt_for_step(int step)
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

static void account_copy_step_field(Account *account, int step, const char *buffer)
{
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

int input_account_data(Account *account){
   char buffer[200];
   if(account == NULL) return 0;
   int step = 0;
   printf("操作提示：输入 /b 可返回上一项；在用户名处直接回车可取消。\n");
   while(step < 2){
    const char *prompt = account_prompt_for_step(step);
    if(input_string_ex(prompt, buffer, sizeof(buffer), step == 0, "输入不能为空，请重新输入。") <= 0){
        printf("输入失败，请重新输入。\n");
        continue;
    }
    if(strcmp(buffer, "/b") == 0){
        if(step == 0){
            printf("已经是第一项，无法再返回。\n");
            continue;
        }
        else{
            step--;
            continue;
        }
    }
    if(step == 0 && buffer[0] == '\0'){
       return 0;
    }
    account_copy_step_field(account, step, buffer);
    step++;
}
return 1;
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
    printf("注册成功，您的账号编号为：%010d\n", account_next_id);
    return ERR_OK;
}