#pragma once
#include "data.h"

#define ERR_OK              0
#define ERR_PARAM           -1
#define ERR_NOT_FOUND       -2
#define ERR_BORROWED        -3
#define ERR_INVALID_TOTAL   -4
#define ERR_PERMISSION      -5
#define ERR_DUPLICATE       -6
#define ERR_MEMORY          -7

int update_book(Book*head ,const char*  isbn,Book * new_info);    //修改图书
int  add_book(Book** head ,const Book * new_book);                //添加新图书
Book* find_book_by_isbn(Book* head,const char *isbn);             //查找图书
int delete_book(Book** head ,const char *isbn);                   //删除图书
void list_books(const Book *head);                                //盘点图书

