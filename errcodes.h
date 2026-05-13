#pragma once

/*
 * 错误码约定：业务函数返回 int，0 表示成功（ERR_OK），负值为各类失败。
 * 调用方使用下列宏名判断，勿写魔法数字；与「取消录入」等混用的 0/1 约定见各函数说明。
 */

#define ERR_OK                   0
#define ERR_PARAM                -1
#define ERR_NOT_FOUND            -2
#define ERR_BORROWED             -3
#define ERR_INVALID_TOTAL        -4
#define ERR_PERMISSION           -5
#define ERR_DUPLICATE            -6
#define ERR_MEMORY               -7
#define ERR_INVALID_BOOK         -8
#define ERR_INVALID_ACCOUNT      -9
#define ERR_NOT_LOGIN            -10
#define ERR_BORROW_LIMIT_REACHED -11
#define ERR_BOOK_NOT_ENOUGH      -12
#define ERR_BOOK_NOT_FOUND       -13
#define ERR_BOOK_BORROWED        -14
