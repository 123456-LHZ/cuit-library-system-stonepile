#pragma once
#include "data.h"
#include "errcodes.h"

/*
 * 模块：账户（登录注册、权限、管理员账户子菜单）
 */
int account_check_permission(Account* account,int required_role);
int check_account_status(Account* account,int role);
Account* account_get_current_user(void);
int register_account(void); //注册账户

int login_account(void);
void logout_account(void);
int update_account_password(void); //修改账户密码
//以下是具有管理员权限的账户操作
Account* find_account_by_username(const char *username); //按用户名查找账户
Account* find_account_by_id(const char *id); //按ID查找账户
int account_is_builtin_default(const Account *account);
/** 释放账户链表后调用，避免指向已 free 的内置默认管理员指针悬挂。 */
void account_notify_accounts_heap_freed(void);
int update_account_info(Account *account); //修改账户信息
int delete_account(Account *account); //删除账户
int list_accounts(void); //列出所有账户
void account_set_next_id(int next_id); // 数据加载后同步账号自增ID
int account_admin_operation_menu(void); //账户管理员操作菜单
void account_menu(void); //账户管理菜单
/** 主标题下行：账户名（至多 7 字+…）、权限读者/管理员；退出后为没登录。与默认 current_user 一致（首次 init 即显示已登录）。 */
void account_print_menu_session_row(void);
