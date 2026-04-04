#pragma once
typedef struct book {
	char isbn[30];         //图书的唯一的isbn编号
	char title[100];       //图书的名字
	char author[50];       //作者的名字
	char publisher[50];    //出版社的名称
	int total;             //总的图书的存量
	int borrowed;          //现在所借出的数量
	int borrowe_count;     //所借出的总次数
	struct book* next;     
} Book;
typedef struct account {
	char use_name[30];      //用户名
	char password[50];      //密码
	int id;             //自动分配的唯一的编号
    double fine;            //所累计的总的罚款数额
    int role;               //所用账号的权限级别（0表示普通读者，1表示管理员）
    int borrow_num;         //所借图书的次数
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
