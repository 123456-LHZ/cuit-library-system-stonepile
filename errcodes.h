#pragma once
/*
 一下是所有的错误码的定义
 */
#define ERR_OK                  0    /* 正常 */
#define ERR_PARAM               -1   /* 参数错误 */
#define ERR_NOT_FOUND           -2   /* 数据不存在 */
#define ERR_BORROWED            -3   /* 图书尚有借出，不能删除 */
#define ERR_INVALID_TOTAL       -4   /* 新库存小于已借出数量 */
#define ERR_PERMISSION          -5   /* 权限不足 */
#define ERR_DUPLICATE           -6   /* 重复：ISBN 已存在 / 用户名已存在等 */
#define ERR_MEMORY              -7   /* 内存分配失败 */
#define ERR_INVALID_BOOK        -8   /* 不合法或用户放弃本次入库确认 */
#define ERR_INVALID_ACCOUNT     -9   /* 账户字段不合法或取消登录/注册录入 */
#define ERR_NOT_LOGIN           -10  /* 未登录 */
#define ERR_BORROW_LIMIT_REACHED -11  /* 借阅次数达到限制 */
#define ERR_BOOK_NOT_ENOUGH     -12  /* 图书库存不足 */
#define ERR_BOOK_NOT_FOUND      -13  /* 图书不存在 */
#define ERR_BOOK_BORROWED       -14  /* 图书已借出 */
