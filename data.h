#pragma once
typedef struct book {
	char isbn[30];
	char title[100];
	char author[50];
	char publisher[50];
	int total;
	int borrowed;
	int borrowe_count;
	struct book* next;
} Book;
typedef struct account {
	char use_name[30];
	char password[50];
	int id[10];
    double fine;
    int role;
    int borrow_num;
	struct account* next;
}Account;
typedef struct BorrowRecord {
    char username[100];           // 借阅者账户名
    char isbn[30];                // 图书书号
    char borrow_date[20];         // 借书日期YYYY-MM-DD
    char due_date[20];            // 应还日期YYYY-MM-DD   
    int is_returned;              // 处于在被借状态或完成状态 
    double fine;                  // 该笔记录产生的罚款（还书时计算）（默认0）
    struct BorrowRecord *next;    
} BorrowRecord;