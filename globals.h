#pragma once
#include "data.h"

/* 逾期条目：用于逾期列表展示与按罚款排序；与 record 模块中逾期数组重建配套 */
typedef struct {
    BorrowRecord *record;   /* 指向仍在库中的借阅记录 */
    double overdue_days;     /* 超出应还期限的天数 */
    double fine;             /* 按规则累计的滞纳金（元） */
} OverdueItem;

/* 哈希桶个数：图书 ISBN、账户用户名、借阅记录 ID 等散列索引共用此宏 */
#define HASH_BUCKET_COUNT 64

/* 逾期动态数组：堆分配，可能为 NULL；由 overdue_array_rebuild 扩容/填充，
 * overdue_array_free、program_release_heap_memory 中释放 */
extern OverdueItem *g_overdue_array;
extern int g_overdue_count;    /* 当前有效元素个数，>=0，<= g_overdue_capacity */
extern int g_overdue_capacity;   /* 已分配槽位数 */

extern Book *book_buckets[HASH_BUCKET_COUNT];            /* 按 ISBN 索引的冲突链表表头 */
extern Account *account_buckets[HASH_BUCKET_COUNT];      /* 按用户名索引的冲突链表表头 */
extern BorrowRecord *borrow_buckets[HASH_BUCKET_COUNT];  /* 按借阅记录 ID 索引的冲突链表表头 */

extern Book *book_head;                 /* 图书主链表头结点（双向链表，插入顺序） */
extern Account *account_head;           /* 账户主链表头结点 */
extern BorrowRecord *borrow_record_head;/* 借阅记录主链表头结点 */
extern PaymentOrder *payment_order_head;/* 支付订单链表头结点 */

extern int account_count;       /* 账户节点数，应与链表一致 */
extern int book_count;          /* 图书节点数 */
extern int borrow_record_count; /* 借阅记录节点数 */
extern int payment_order_count; /* 支付订单节点数 */
extern int payment_next_id;     /* 生成新订单号的自增基准；加载后由 payment_set_next_id 与文件同步 */

extern Account *current_user;   /* 当前登录用户指针；未登录为 NULL；账户堆释放后必须置 NULL */