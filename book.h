#pragma once
#include "data.h"

#define ERR_OK              0  //正常
#define ERR_PARAM           -1 //参数错误
#define ERR_NOT_FOUND       -2 //数据不存在
#define ERR_BORROWED        -3 //图书尚有未还，不能删除
#define ERR_INVALID_TOTAL   -4 //新库存小于已借出数量
#define ERR_PERMISSION      -5 //权限不足
#define ERR_DUPLICATE       -6 //重复（如ISBN已存在）
#define ERR_MEMORY          -7 //内存分配失败
#define ERR_INVALID_BOOK    -8 //图书信息不合法（字段为空或数量不合理）

int update_book(Book*head ,const char*  isbn,Book * new_info);    //修改图书
int  add_book(Book** head ,const Book * new_book);                //添加新图书
Book* find_book_by_isbn(const char *isbn);                        //按ISBN查找图书
int delete_book(Book** head ,const char *isbn);                   //删除图书
void list_books(const Book *head);                                //盘点图书
int input_book_data(Book *book);