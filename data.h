#pragma once

/*
 * 模块：核心业务数据结构
 * 说明：图书、账户、借阅、支付订单及分类/状态枚举；与 globals 中链表头、哈希桶共同构成内存库。
 */
#include <time.h>

/* 图书分类（用于检索与展示；未录入或非法值时可视为未分类） */
typedef enum {
	BOOK_CAT_UNKNOWN = 0,
	BOOK_CAT_LITERATURE,   /* 文学 */
	BOOK_CAT_SCIENCE_TECH, /* 科技 */
	BOOK_CAT_HISTORY,      /* 历史 */
	BOOK_CAT_ART,          /* 艺术 */
	BOOK_CAT_EDUCATION,    /* 教育 */
	BOOK_CAT_ECONOMICS,    /* 经济 */
	BOOK_CAT_OTHER         /* 其他 */
} BookCategory;

typedef struct book {
	char isbn[30];         //图书的唯一的isbn编号
	char title[100];       //图书的名字
	char author[50];       //作者的名字
	char publisher[50];    //出版社的名称
	BookCategory category; //图书分类（枚举）
	int total;             //总的图书的存量
	int borrowed;          //现在所借出的数量
	int borrow_count;     //所借出的总次数
	struct book* prev;       // 全局双向链表前驱指针（book_head）
	struct book* next;       // 全局双向链表后继指针（book_head），保持插入/遍历顺序
	struct book* next_hash; // 哈希桶内冲突链，仅用于按 ISBN 快速查找
	struct book* prev_hash; // 哈希桶内冲突链前驱指针，仅用于按 ISBN 快速查找
	struct BorrowRecord* borrow_list; // 借阅记录链表
} Book;
typedef struct account {
	int borrow_limit;       //借阅的限制次数
	int total_borrow_count;       //借阅的次数
	char username[30];      //用户名
	char password[50];      //密码
	char id[30];             //自动分配的唯一的编号
    double fine;            //所累计的总的罚款数额
    int role;               //所用账号的权限级别（0表示普通读者，1表示管理员）
    int current_borrow_count;         //所借图书的次数
	struct account* prev;        // 全局双向链表前驱指针 account_head
	struct account* next;        // 全局双向链表后继指针 account_head
	struct account* next_hash;   // 按用户名查找的哈希桶链
	struct account* prev_hash;   // 按用户名查找的哈希桶链前驱指针，仅用于按用户名快速查找
	struct BorrowRecord* borrow_list; // 借阅记录链表
}Account;
typedef struct BorrowRecord {
	char id[30];                 //借阅记录的唯一编号
    Account* account;            // 借阅者账户
    Book* book;                  // 借阅的图书         
    int is_returned;              // 处于在被借状态或完成状态 
	time_t borrow_time;          // 借书时间
    time_t return_time;          // 还书时间   
    double fine;                  // 该笔记录产生的罚款（还书时计算）（默认0）
    struct BorrowRecord *prev;       // 全局双向链表前驱指针 borrow_record_head
    struct BorrowRecord *next;       // 全局双向链表后继指针 borrow_record_head
    struct BorrowRecord *next_hash;  // 按查找的哈希桶链
	struct BorrowRecord *prev_hash;  // 按找的哈希桶链前驱指针，仅用于按快速查找
	struct BorrowRecord *next_account;  // 按用户名查找的哈希桶链
	struct BorrowRecord *prev_account;  // 按用户名查找的哈希桶链前驱指针，仅用于按用户名快速查找
	struct BorrowRecord *next_book;  // 按图书ISBN查找的哈希桶链
	struct BorrowRecord *prev_book;  // 按图书ISBN查找的哈希桶链前驱指针，仅用于按图书ISBN快速查找
} BorrowRecord;

typedef enum {
    PAYMENT_PENDING = 0,    // 待支付
    PAYMENT_PAID,           // 已支付
    PAYMENT_CANCELLED,      // 已取消
    PAYMENT_EXPIRED         // 已过期
} PaymentStatus;

typedef struct PaymentOrder {
    char order_id[30];      // 支付订单号
    char account_id[30];    // 下单账户编号快照
    char username[30];      // 下单用户名快照
    char record_id[30];     // 单条记录编号；ALL 表示缴清全部欠款
    double amount;          // 订单金额
    char method[20];        // 模拟支付方式
    int status;             // PaymentStatus
    time_t create_time;     // 创建时间
    time_t expire_time;     // 过期时间
    time_t paid_time;       // 支付完成时间
    struct PaymentOrder *prev;
    struct PaymentOrder *next;
} PaymentOrder;
