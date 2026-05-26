#pragma once
#include "errcodes.h"
#include "data.h"
#include <stddef.h>
#include <time.h>

/*
 * 模块：借阅记录与罚金
 * 说明：借阅记录的创建/归还落库、时间格式化、逾期数组的重建与释放。
 * 常量 FREE_DAYS、FINE_PER_DAY 与业务规则一致，修改时需同步还书计算逻辑。
 */
#define FREE_DAYS 30       /* 允许免费借阅天数（用于应还日推算） */
#define FINE_PER_DAY 1       /* 每日滞纳金（元），与逾期罚款计算一致 */

BorrowRecord* find_borrow_record(Book* book,Account* account);//按图书和账户查找借阅记录
BorrowRecord* find_borrow_record_by_id(const char *record_id);//按ID查找借阅记录
int create_borrow_record(BorrowRecord* record);//创建借阅记录
int finalize_return_record(BorrowRecord* record,time_t return_time,double fine);//完成归还记录
const char* format_time_safe(time_t t,char *buf,size_t buf_size);//格式化时间

void overdue_array_sort_by_fine_desc(void);//按滞纳金排序逾期数组
int overdue_array_rebuild(void);//重建逾期数组
void overdue_array_free(void);//释放逾期数组
