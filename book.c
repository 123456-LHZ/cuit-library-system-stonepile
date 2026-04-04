#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "data.h"
#include "book.h"
#define ERR_OK              0    // 成功
#define ERR_PARAM           -1   // 参数错误（空指针、非法输入）
#define ERR_NOT_FOUND       -2   // 数据不存在
#define ERR_BORROWED        -3   // 图书尚有未还，不能删除
#define ERR_INVALID_TOTAL   -4   // 新库存小于已借出数量
#define ERR_PERMISSION      -5   // 权限不足
#define ERR_DUPLICATE       -6   // 重复（如ISBN已存在）
#define ERR_MEMORY          -7   // 内存分配失败
int update_book(Book*head ,const char*isbn,Book *new_info){
    if(head==NULL||isbn==NULL||new_info==NULL) return -1;
    Book* target=find_book_by_isbn(head,isbn);
    if(target==NULL)return -2;                              //表示这个编码不存在

}