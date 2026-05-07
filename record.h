#pragma once
#include "data.h"
#include <stddef.h>
#include <time.h>

#define FREE_DAYS 30
#define FINE_PER_DAY 1

BorrowRecord* find_borrow_record(Book* book,Account* account);
BorrowRecord* find_borrow_record_by_id(const char *record_id);
int create_borrow_record(BorrowRecord* record);
int finalize_return_record(BorrowRecord* record,time_t return_time,double fine);
const char* format_time_safe(time_t t,char *buf,size_t buf_size);

void overdue_array_sort_by_fine_desc(void);
int overdue_array_rebuild(void);
void overdue_array_free(void);
