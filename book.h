#pragma once
#include "data.h"
#include "errcodes.h"

/*
 * 模块：图书资源（CRUD、检索、管理端菜单）
 */
const char *book_category_name(BookCategory c);
void book_print_profile_table(const Book *book, const char *title_banner, int incoming_preview);
int book_isbn_match(const void *node, const void *key);
int search_book_by_keyword(const char *keyword, int admin_table);   /* 非 0：管理端完整表；0：读者门户 + 彩色可借状态 */
int update_book(const char *isbn);                                //修改图书
int add_book(const Book *new_book);                               //添加新图书
Book* find_book_by_isbn(const char *isbn);                        //按ISBN查找图书
int delete_book(const char *isbn);                                //删除图书
int list_books(int admin_table); /* 非 0：管理端完整列；0：读者门户 + 彩色可借状态 */
int input_book_data(Book *book);
int book_menu(void);                                              //图书管理菜单