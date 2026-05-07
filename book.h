#pragma once
#include "data.h"
#include "errcodes.h"
const char *book_category_name(BookCategory c);
int book_isbn_match(const void *node, const void *key);
int search_book_by_keyword(const char *keyword, int admin_table);   /* admin_table!=0: staff table; 0: basic portal reader */
int update_book(const char *isbn);                                //修改图书
int add_book(const Book *new_book);                               //添加新图书
Book* find_book_by_isbn(const char *isbn);                        //按ISBN查找图书
int delete_book(const char *isbn);                                //删除图书
int list_books(int admin_table); /* admin_table!=0 full columns; 0 reader portal + colored status */
int input_book_data(Book *book);
int book_menu(void);                                              //图书管理菜单