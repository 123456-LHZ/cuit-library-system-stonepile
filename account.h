#pragma once
#define USER_ROLE_READER 0
#include "data.h"
#define ERR_OK              0  //正常
#define ERR_PARAM           -1 //参数错误
#define ERR_NOT_FOUND       -2 //数据不存在
#define ERR_DUPLICATE       -3 //重复（如用户名已存在）
#define ERR_INVALID_ACCOUNT -4 //账户信息不合法（字段为空或数量不合理）
#define ERR_MEMORY          -5 //内存分配失败
int register_account(void); //注册账户
int login_account(const char *username, const char *password); //登录账户
int logout_account(const char *username); //注销账户
int update_account_password(const char *username, const char *password); //修改账户密码
//以下是具有管理员权限的账户操作
Account* find_account_by_username(const char *username); //按用户名查找账户
Account* find_account_by_id(const char *id); //按ID查找账户
int update_account_info(const char *username); //修改账户信息
int delete_account(const char *username); //删除账户
int list_accounts(void); //列出所有账户
void account_menu(void); //账户管理菜单