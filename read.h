#pragma once
void reader_menu(void);
//以下是所有的普通读者的可用功能
int borrow_book(const char *isbn);//借阅书籍
int return_book(const char *isbn);//归还书籍
int renew_book(const char *isbn);//续借书籍
int reserve_book(const char *isbn);//预约书籍
int list_my_borrow_records(void);//查看我的借阅记录
//以下是管理员所能使用的功能
int list_all_borrow_records(void);	//列出所有借阅记录（全部）	
int list_borrow_records_by_reader(const char *username);//按读者用户名列出借阅记录	
int list_borrow_records_by_book(const char *isbn);//按图书ISBN列出借阅记录	
int list_overdue_records(void);//列出所有逾期未还的记录	
int admin_borrow_stats(void);//统计借阅情况	