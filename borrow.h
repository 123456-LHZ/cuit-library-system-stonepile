#pragma once

#include "data_stats.h"

/*
 * 模块：借阅业务（读者与管理员）
 * 说明：借还书、借阅记录查询、逾期与管理员借阅子菜单；依赖 record、book、account、globals。
 */
void borrow_menu(void); /* 读者借阅主菜单（含图书数据统计四项） */
/* --- 普通读者 --- */
int borrow_book(const char *isbn);   /* 借阅书籍 */
int return_book(const char *isbn);   /* 归还书籍 */
int list_my_borrow_records(void);   /* 查看我的借阅记录 */
/* --- 管理员 --- */

int list_all_borrow_records(void);              /* 列出所有借阅记录 */
int list_borrow_records_by_reader(const char *username); /* 按用户名 */
int list_borrow_records_by_book(const char *isbn);       /* 按 ISBN */
int list_overdue_records(void);                 /* 逾期未还 */
int admin_borrow_stats(void);                   /* 借阅统计 */
int admin_borrow_menu(void);                    /* 管理员借阅子菜单 */