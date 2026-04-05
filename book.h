#pragma once
#include "data.h"
int update_book(Book*head ,const char*  isbn,Book * new_info);    //修改图书
int  add_book(Book** head ,const Book * new_book);                //添加新图书
Book* find_book_by_isbn(Book* head,const char *isbn);             //查找图书
int delete_book(Book** head ,const char *isbn);                   //删除图书
void list_books(const Book *head);                                //盘点图书

