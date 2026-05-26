#pragma once
#include "data.h"
#include "errcodes.h"

/*
 * 模块：图书资源（CRUD、检索、管理端菜单）
 */
const char *book_category_name(BookCategory c);//图书分类名称
void book_print_profile_table(const Book *book, const char *title_banner, int incoming_preview);/*图书信息表格展示，incoming_preview 非 0 时仅展示部分字段用于入库预览*/
int book_isbn_match(const void *node, const void *key);            /* ISBN 作为唯一键，查找时用 */
int search_book_by_keyword(const char *keyword, int admin_table);   /* 非 0：管理端完整表；0：读者门户 + 彩色可借状态 */
int update_book(const char *isbn);                                //修改图书
int add_book(const Book *new_book);                               //添加新图书
Book* find_book_by_isbn(const char *isbn);                        //按ISBN查找图书
int delete_book(const char *isbn);                                //删除图书
int list_books(int admin_table);//列出所有图书，admin_table 非 0 时显示完整信息和管理员操作提示；返回图书数量
int input_book_data(Book *book);//交互式录入图书信息，成功返回 1，失败或取消返回 0
int book_menu(void);                                              //图书管理菜单