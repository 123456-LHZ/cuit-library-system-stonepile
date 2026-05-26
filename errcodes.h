#pragma once

/*
 * 错误码约定：业务函数返回 int，0 表示成功（ERR_OK），负值为各类失败。
 * 调用方使用下列宏名判断，勿写魔法数字；与「取消录入」等混用的 0/1 约定见各函数说明。
 */

#define ERR_OK                   0             //成功
#define ERR_PARAM                -1            //参数错误
#define ERR_NOT_FOUND            -2            //未找到
#define ERR_BORROWED             -3            //已借出
#define ERR_INVALID_TOTAL        -4            //无效的总数
#define ERR_PERMISSION           -5            //权限不足
#define ERR_DUPLICATE            -6            //重复
#define ERR_MEMORY               -7            //内存不足
#define ERR_INVALID_BOOK         -8            //无效的图书
#define ERR_INVALID_ACCOUNT      -9            //无效的账户
#define ERR_NOT_LOGIN            -10            //未登录
#define ERR_BORROW_LIMIT_REACHED -11            //借阅限制已达到
#define ERR_BOOK_NOT_ENOUGH      -12            //图书不足
#define ERR_BOOK_NOT_FOUND       -13            //图书未找到
#define ERR_BOOK_BORROWED        -14            //图书已借出
