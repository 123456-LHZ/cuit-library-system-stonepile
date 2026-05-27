#pragma once
#include "data.h"
#include "errcodes.h"
/*
 * 模块：账户（登录注册、权限、管理员账户子菜单）
 */
int account_check_permission(Account* account,int required_role);//检查账户权限
int check_account_status(Account* account,int role);//检查账户状态
Account* account_get_current_user(void);//获取当前登录用户
/** 未登录时各功能共用的提示文案（菜单顶栏与 common_print_warning 一致） */
const char *account_login_required_message(void);
void account_print_login_required(void);
/** 未登录则打印统一警告并返回 ERR_NOT_LOGIN */
int account_require_login(void);
/** 未以管理员登录则打印统一提示；已登录但非管理员返回 ERR_PERMISSION */
int account_require_admin(void);
int register_account(void); //注册账户

int login_account(void);//登录账户
void logout_account(void);//退出登录
int update_account_password(void); //修改账户密码
//以下是具有管理员权限的账户操作
Account* find_account_by_username(const char *username); //按用户名查找账户
Account* find_account_by_id(const char *id); //按ID查找账户
int account_is_builtin_default(const Account *account); //判断账户是否为默认管理员账户
void account_notify_accounts_heap_freed(void); //账户堆内存释放后通知模块重置相关状态（如默认管理员账户指针）
int update_account_info(Account *account); //修改账户信息
int delete_account(Account *account); //删除账户
int list_accounts(void); //列出所有账户
void account_set_next_id(int next_id); // 数据加载后同步账号自增ID
int account_admin_operation_menu(void); //账户管理员操作菜单
void account_menu(void); //账户管理菜单
/** 主标题下行：账户名（至多 7 字+…）、权限读者/管理员；未登录时提示去「登录 / 账户」。 */
void account_print_menu_session_row(void);
