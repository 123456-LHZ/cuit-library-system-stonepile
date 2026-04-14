#pragma once
#include "data.h"
#include "errcodes.h"
int check_account_status(Account* account,int role);
//判断账户状态函数，1表示正常，0表示锁定，-1表示不存在
int register_account(void); //注册账户
/* 成功登录后仅通过全局 current_user 表示当前用户（指向表内结点） */
int login_account(void);
void logout_account(void);
int update_account_password(void); //修改账户密码
//以下是具有管理员权限的账户操作
Account* find_account_by_username(const char *username); //按用户名查找账户
Account* find_account_by_id(const char *id); //按ID查找账户
int update_account_info(Account *account); //修改账户信息
int delete_account(Account *account); //删除账户
int list_accounts(void); //列出所有账户
void account_menu(void); //账户管理菜单