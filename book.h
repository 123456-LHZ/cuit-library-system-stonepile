#pragma once
#include "data.h"
#include "errcodes.h"

int update_book(const char *isbn);                                //修改图书
int add_book(const Book *new_book);                               //添加新图书
Book* find_book_by_isbn(const char *isbn);                        //按ISBN查找图书
int delete_book(const char *isbn);                                //删除图书
/* 返回本次列出的图书本数，>=0（当前无书时返回 0） */
int list_books(void);
int input_book_data(Book *book);
/* 用户选 0 退出时返回 ERR_OK；供上层菜单链式使用 */
int book_menu(void);