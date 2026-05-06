#include "file_io.h"
#include "globals.h"
#include "account.h"
#include "book.h"
#include "record.h"
#include "list_utils.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <stdbool.h>
#include <ctype.h>
#include <limits.h>
#include <float.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <inttypes.h>
/* 去掉字符串末尾空白字符，便于固定宽度字段解析后清理填充空格。 */
static void trim_right_spaces(char *s)
{
    size_t len = 0;
    if (s == NULL) {
        return;     //把空字符串给排除
    }
    len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) {
        s[len - 1] = '\0';//把末尾的空格给去掉
        len--;
    }
}
/* 从固定宽度文本字段安全拷贝到目标缓冲区，并保证以 '\0' 结尾。 */
static void copy_fixed_field(
    char *dest,//作为目标的缓冲（承接被拷贝的字符串）
     size_t dest_size, //目标缓冲的大小
     const char *src, //源字符串（被拷贝的字符串）
     size_t width //被拷贝的字符串的长度
    )
{
    if (dest == NULL || src == NULL || dest_size == 0) return;//把非法的传入的参数的给排除
    size_t max_copy = width < dest_size - 1 ? width : dest_size - 1;//通过三元运算符来确定最大拷贝的长度
    size_t copy_len = strnlen(src, max_copy);//通过自定义的 my_strnlen 函数来确定拷贝的长度
    memcpy(dest, src, copy_len);//通过memcpy函数来拷贝字符串
    dest[copy_len] = '\0';//把末尾的空字符给加上去（防止拷贝的字符串长度小于目标缓冲的大小）
    trim_right_spaces(dest);//通过trim_right_spaces函数来去掉末尾的空格
}
/* 校验一行记录是否至少达到解析所需的最小长度。 */
static int has_required_width(const char *line, size_t required_width)
{
    return line != NULL && strlen(line) >= required_width;
}
/* 按固定宽度写入文本字段；超出宽度时返回 0，避免静默截断。 */
static int write_fixed_field(
    FILE *fp,//要写入的文件指针
    const char *text,//要写入的字符串
    size_t width//要写入的字符串的长度
    )
{
    size_t len = 0;//要写入的字符串的长度（先初始化为0）
    size_t i = 0;//要写入的字符串的索引（先初始化为0）
    if (fp == NULL) return 0;//把非法的传入的参数的给排除
    if (text == NULL) text = "";//把空字符串给排除（把空字符串转换为空字符串）
    len = strnlen(text, width + 1);//通过strnlen 函数来确定要写入的字符串的长度
    if (len > width) return 0;//把非法的传入的参数的给排除
    if (fwrite(text, 1, len, fp) != len) return 0;//把非法的传入的参数的给排除
    for (i = len; i < width; ++i) if (fputc(' ', fp) == EOF) return 0;//把非法的传入的参数的给排除
    return 1;//返回1表示写入成功
}
/* 将 int 转为文本后按固定宽度写入。 */
static int write_int_field(FILE *fp, int value, size_t width)
{
    char buffer[32] = {0};
    if (snprintf(buffer, sizeof(buffer), "%d", value) < 0) {
        return 0;//把非法的传入的参数的给排除
    }
    return write_fixed_field(fp, buffer, width);
}
/* 将 time_t 转为十进制时间戳后按固定宽度写入。 */
static int write_time_field(FILE *fp, time_t value, size_t width)
{
    char buffer[32] = {0};
    if (snprintf(buffer, sizeof(buffer), "%" PRIdMAX, (intmax_t)value) < 0) {
        return 0;
    }
    return write_fixed_field(fp, buffer, width);
}
/* 将 double 转为文本后按固定宽度写入。 */
static int write_double_field(FILE *fp, double value, size_t width)
{
    char buffer[64] = {0};
    if (snprintf(buffer, sizeof(buffer), "%.17g", value) < 0) {
        return 0;
    }
    return write_fixed_field(fp, buffer, width);
}
/* 严格解析整数字段：要求完整可解析且在 int 范围内。 */
static int parse_int_field(const char *text, int *out_value)
{
    char *end = NULL;
    long value = 0;
    if (text == NULL || out_value == NULL || text[0] == '\0') {
        return 0;
    }
    errno = 0;
    value = strtol(text, &end, 10);
    if (errno == ERANGE || end == text || *end != '\0' || value < INT_MIN || value > INT_MAX) {
        return 0;
    }
    *out_value = (int)value;
    return 1;
}
/* 严格解析时间戳字段（以十进制整数文本存储）。 */
static int parse_time_field(const char *text, time_t *out_value)
{
    char *end = NULL;
    long long value = 0;
    if (text == NULL || out_value == NULL || text[0] == '\0') {
        return 0;
    }
    errno = 0;
    value = strtoll(text, &end, 10);
    if (errno == ERANGE || end == text || *end != '\0') {
        return 0;
    }
    *out_value = (time_t)value;
    return 1;
}
/* 兼容解析 records.txt 的空格分隔格式（手工编辑更友好）。 */
static int parse_record_line_fallback(
    const char *line,
    char *id_buf,
    size_t id_buf_size,
    char *account_id_buf,
    size_t account_id_buf_size,
    char *book_isbn_buf,
    size_t book_isbn_buf_size,
    time_t *borrow_time_out,
    time_t *return_time_out,
    int *is_returned_out)
{
    long long borrow_time_raw = 0;
    long long return_time_raw = 0;
    int matched = 0;
    int is_returned = 0;
    double ignored_fine = 0.0;

    if (line == NULL || id_buf == NULL || account_id_buf == NULL || book_isbn_buf == NULL ||
        borrow_time_out == NULL || return_time_out == NULL || is_returned_out == NULL) {
        return 0;
    }

    matched = sscanf(
        line,
        " %29s %29s %29s %I64d %I64d %d %lf",
        id_buf,
        account_id_buf,
        book_isbn_buf,
        &borrow_time_raw,
        &return_time_raw,
        &is_returned,
        &ignored_fine
    );
    if (matched < 6) {
        return 0;
    }

    id_buf[id_buf_size - 1] = '\0';
    account_id_buf[account_id_buf_size - 1] = '\0';
    book_isbn_buf[book_isbn_buf_size - 1] = '\0';
    *borrow_time_out = (time_t)borrow_time_raw;
    *return_time_out = (time_t)return_time_raw;
    *is_returned_out = is_returned;
    return 1;
}
/* 按借阅时长计算罚款：超出免罚天数后按天向上取整计费。 */
static double calc_fine_from_times(time_t borrow_time, time_t end_time)
{
    double overdue_sec = 0.0;
    if (borrow_time <= 0 || end_time <= 0 || end_time < borrow_time) {
        return 0.0;
    }
    overdue_sec = difftime(end_time, borrow_time) - FREE_DAYS * 86400.0;
    if (overdue_sec <= 0.0) {
        return 0.0;
    }
    return ceil(overdue_sec / 86400.0) * FINE_PER_DAY;
}
/* 从 account.txt 加载账户数据并建立账户链表与用户名哈希索引。 */
static void load_account_data(void){
    FILE* fp = fopen("account.txt","r");
    if (fp == NULL) {
        char err_msg[128] = {0};
        if (strerror_s(err_msg, sizeof(err_msg), errno) == 0) {
            printf("Failed to open account.txt: %s\n", err_msg);
        } else {
            printf("Failed to open account.txt, errno=%d\n", errno);
        }
        return;
    }
    char line[1024];
    int max_loaded_id = 0;
    int loaded_count = 0;
    while (fgets(line, sizeof(line), fp) != NULL) {
        const size_t username_field_width = sizeof(((Account *)0)->use_name);
        const size_t password_field_width = sizeof(((Account *)0)->password);
        const size_t id_field_width = sizeof(((Account *)0)->id);
        const size_t account_text_prefix_width = username_field_width + password_field_width;
        line[strcspn(line, "\n")] = '\0';
        Account *acc = (Account *)malloc(sizeof(Account));
        if (acc == NULL) {
            continue;
        }
        memset(acc, 0, sizeof(Account));
        copy_fixed_field(acc->use_name, sizeof(acc->use_name), line, username_field_width);
        copy_fixed_field(acc->password, sizeof(acc->password), line + username_field_width, password_field_width);
        if (acc->use_name[0] == '\0') {
            free(acc);
            continue;
        }
        acc->borrow_limit = 10;
        acc->borrow_count = 0;
        acc->fine = 0.0;
        acc->role = 0;
        acc->borrow_num = 0;
            int borrow_limit = 0;
            int borrow_count = 0;
            double fine = 0.0;
            int role = 0;
            int borrow_num = 0;
            int id_value = 0;
            int matched = 0;
            const char *tail = (strlen(line) > account_text_prefix_width) ? (line + account_text_prefix_width) : "";
            matched = sscanf(tail, " %29s %d %d %lf %d %d", acc->id, &borrow_limit, &borrow_count, &fine, &role, &borrow_num);
            if (matched >= 1) {
                id_value = atoi(acc->id);
                if (id_value > max_loaded_id) {
                    max_loaded_id = id_value;
                }
            } 
            else {
                copy_fixed_field(acc->id, sizeof(acc->id), line + account_text_prefix_width, id_field_width);
                id_value = atoi(acc->id);
                if (id_value > max_loaded_id) {
                    max_loaded_id = id_value;
                }
            }
            if (matched == 6) {
                acc->borrow_limit = borrow_limit;
                acc->borrow_count = borrow_count;
                acc->fine = fine;
                acc->role = role;
                acc->borrow_num = borrow_num;
            }
        if (acc->id[0] == '\0') {
            free(acc);
            continue;
        }
        if (!common_dlist_push_front((void **)&account_head, acc, offsetof(Account, prev), offsetof(Account, next)) ||
            !common_hash_push_front((void **)account_buckets, HASH_BUCKET_COUNT, acc->use_name, acc,
                                    offsetof(Account, prev_hash), offsetof(Account, next_hash))) {
            (void)common_slist_remove_node((void **)&account_head, acc, offsetof(Account, prev), offsetof(Account, next));
            free(acc);
            continue;
        }
        if (loaded_count < INT_MAX) {
            loaded_count++;
        }
    }
    fclose(fp);
    account_count = loaded_count;
    account_set_next_id(max_loaded_id);
}
/* 从 book.txt 加载图书数据并建立图书链表与 ISBN 哈希索引。 */
static void load_book_data(void){
    FILE* fp = fopen("book.txt","r");
    if (fp == NULL) {
        char err_msg[128] = {0};
        if (strerror_s(err_msg, sizeof(err_msg), errno) == 0) {
            printf("Failed to open book.txt: %s\n", err_msg);
        } else {
            printf("Failed to open book.txt, errno=%d\n", errno);
        }
        return;
    }
    char line[1024];
    int loaded_count = 0;
    while(fgets(line, sizeof(line), fp) != NULL) {
        const size_t isbn_field_width = sizeof(((Book *)0)->isbn);
        const size_t title_field_width = sizeof(((Book *)0)->title);
        const size_t author_field_width = sizeof(((Book *)0)->author);
        const size_t publisher_field_width = sizeof(((Book *)0)->publisher);
        const size_t category_field_width = 2;
        const size_t total_field_width = 6;
        const size_t borrowed_field_width = 6;
        const size_t borrow_count_field_width = 6;
        const size_t category_offset = isbn_field_width + title_field_width + author_field_width + publisher_field_width;
        const size_t total_offset = category_offset + category_field_width;
        const size_t borrowed_offset = total_offset + total_field_width;
        const size_t borrow_count_offset = borrowed_offset + borrowed_field_width;
        const size_t min_record_width = borrow_count_offset + borrow_count_field_width;
        line[strcspn(line, "\n")] = '\0';   
        if (!has_required_width(line, min_record_width)) {
            continue;
        }
        Book *book = (Book *)malloc(sizeof(Book));
        if (book == NULL) {
            continue;
        }
        memset(book, 0, sizeof(Book));
        copy_fixed_field(book->isbn, sizeof(book->isbn), line, isbn_field_width);
        copy_fixed_field(book->title, sizeof(book->title), line + isbn_field_width, title_field_width);
        copy_fixed_field(book->author, sizeof(book->author), line + isbn_field_width + title_field_width, author_field_width);
        copy_fixed_field(book->publisher, sizeof(book->publisher), line + isbn_field_width + title_field_width + author_field_width, publisher_field_width);
        char cat_str[3] = {0};
        copy_fixed_field(cat_str, sizeof(cat_str), line + category_offset, category_field_width);
        if (!parse_int_field(cat_str, (int *)&book->category)) {
            free(book);
            continue;
        }
        book->total = 0;
        book->borrowed = 0;
        book->borrowe_count = 0;
        char total_str[7] = {0};
        copy_fixed_field(total_str, sizeof(total_str), line + total_offset, total_field_width);
        if (!parse_int_field(total_str, &book->total)) {
            free(book);
            continue;
        }
        char borrowed_str[7] = {0};
        copy_fixed_field(borrowed_str, sizeof(borrowed_str), line + borrowed_offset, borrowed_field_width);
        if (!parse_int_field(borrowed_str, &book->borrowed)) {
            free(book);
            continue;
        }
        char borrow_count_str[7] = {0};
        copy_fixed_field(borrow_count_str, sizeof(borrow_count_str), line + borrow_count_offset, borrow_count_field_width);
        if (!parse_int_field(borrow_count_str, &book->borrowe_count)) {
            free(book);
            continue;
        }
        if (book->isbn[0] == '\0') {
            free(book);
            continue;
        }
        if (!common_dlist_push_front((void **)&book_head, book, offsetof(Book, prev), offsetof(Book, next)) ||
            !common_hash_push_front((void **)book_buckets, HASH_BUCKET_COUNT, book->isbn, book,
                                    offsetof(Book, prev_hash), offsetof(Book, next_hash))) {
            (void)common_slist_remove_node((void **)&book_head, book, offsetof(Book, prev), offsetof(Book, next));
            free(book);
            continue;
        }
        if (loaded_count < INT_MAX) {
            loaded_count++;
        }
    }
    fclose(fp);
    book_count = loaded_count;
}

/* 从 records.txt 加载借阅记录，并关联到账户链、图书链及记录哈希索引。 */
static void load_record_data(void)
{
    FILE* fp = fopen("records.txt", "r");
    if (fp == NULL) {
        char err_msg[128] = {0};
        if (strerror_s(err_msg, sizeof(err_msg), errno) == 0) {
            printf("Failed to open records.txt: %s\n", err_msg);
        } else {
            printf("Failed to open records.txt, errno=%d\n", errno);
        }
        return;
    }
    char line[1024];
    int loaded_count = 0;
    time_t now = time(NULL);
    Account *acc_iter = account_head;
    while (acc_iter != NULL) {
        acc_iter->fine = 0.0;
        acc_iter = acc_iter->next;
    }
    while (fgets(line, sizeof(line), fp) != NULL) {
        line[strcspn(line, "\n")] = '\0';
        if (line[0] == '\0') continue;
        // 定义各字段宽度（与 save_records 严格对应）
        const size_t id_width           = sizeof(((BorrowRecord *)0)->id);
        const size_t account_id_width   = sizeof(((Account *)0)->id);
        const size_t book_isbn_width    = sizeof(((Book *)0)->isbn);
        const size_t borrow_time_width  = 12;   // 时间戳最长 12 字符
        const size_t return_time_width  = 12;
        const size_t is_returned_width  = 2;
        const size_t fine_width         = 10;
        // 计算各字段偏移
        const size_t account_id_offset  = id_width;
        const size_t book_isbn_offset   = account_id_offset + account_id_width;
        const size_t borrow_time_offset = book_isbn_offset + book_isbn_width;
        const size_t return_time_offset = borrow_time_offset + borrow_time_width;
        const size_t is_returned_offset = return_time_offset + return_time_width;
        const size_t fine_offset        = is_returned_offset + is_returned_width;
        const size_t min_record_width   = fine_offset + fine_width;
        int parsed_by_fixed_width = has_required_width(line, min_record_width);
        int parsed_ok = 0;
        // 分配节点
        BorrowRecord *rec = (BorrowRecord *)malloc(sizeof(BorrowRecord));
        if (rec == NULL) continue;
        memset(rec, 0, sizeof(BorrowRecord));
        // 读取记录ID
        char id_buf[30] = {0};
        // 读取账户ID
        char account_id_buf[30] = {0};
        // 读取图书ISBN
        char book_isbn_buf[30] = {0};
        if (parsed_by_fixed_width) {
            // 固定宽度解析
            copy_fixed_field(id_buf, sizeof(id_buf), line, id_width);
            copy_fixed_field(account_id_buf, sizeof(account_id_buf), line + account_id_offset, account_id_width);
            copy_fixed_field(book_isbn_buf, sizeof(book_isbn_buf), line + book_isbn_offset, book_isbn_width);
            // 读取借书时间戳
            char borrow_time_buf[13] = {0};
            copy_fixed_field(borrow_time_buf, sizeof(borrow_time_buf), line + borrow_time_offset, borrow_time_width);
            if (!parse_time_field(borrow_time_buf, &rec->borrow_time)) {
                parsed_by_fixed_width = 0;
            }
            // 读取还书时间戳
            char return_time_buf[13] = {0};
            copy_fixed_field(return_time_buf, sizeof(return_time_buf), line + return_time_offset, return_time_width);
            if (parsed_by_fixed_width && !parse_time_field(return_time_buf, &rec->return_time)) {
                parsed_by_fixed_width = 0;
            }
            // 读取是否归还
            char is_returned_buf[3] = {0};
            copy_fixed_field(is_returned_buf, sizeof(is_returned_buf), line + is_returned_offset, is_returned_width);
            if (parsed_by_fixed_width && !parse_int_field(is_returned_buf, &rec->is_returned)) {
                parsed_by_fixed_width = 0;
            }
            if (parsed_by_fixed_width) {
                parsed_ok = 1;
            }
        }
        if (!parsed_ok) {
            // 空格分隔解析（兼容手工编辑）
            if (!parse_record_line_fallback(
                    line,
                    id_buf, sizeof(id_buf),
                    account_id_buf, sizeof(account_id_buf),
                    book_isbn_buf, sizeof(book_isbn_buf),
                    &rec->borrow_time,
                    &rec->return_time,
                    &rec->is_returned)) {
                free(rec);
                continue;
            }
            parsed_ok = 1;
        }
        copy_fixed_field(rec->id, sizeof(rec->id), id_buf, sizeof(rec->id));
        if (rec->id[0] == '\0' || account_id_buf[0] == '\0' || book_isbn_buf[0] == '\0') {
            free(rec);
            continue;
        }
        // 罚款改为按时间实时计算，不读取文件中的 fine 字段
        rec->fine = 0.0;
        if (rec->is_returned != 0 && rec->is_returned != 1) {
            free(rec);
            continue;
        }
        if (rec->is_returned == 1) {
            rec->fine = calc_fine_from_times(rec->borrow_time, rec->return_time);
        } else {
            rec->fine = calc_fine_from_times(rec->borrow_time, now);
        }
        // 查找关联的账户和图书
        Account *acc = find_account_by_id(account_id_buf);
        Book *book = find_book_by_isbn(book_isbn_buf);
        if (acc == NULL || book == NULL) {
            free(rec);
            continue;   // 关联数据不存在则跳过该记录
        }
        rec->account = acc;
        rec->book = book;
        if (rec->is_returned == 1) {
            acc->fine += rec->fine;
            acc->borrow_count++;
        } else {
            acc->borrow_count++;
            acc->borrow_num++;
            book->borrowed++;
        }
        book->borrowe_count++;
        // 插入全局双向链表
        if (!common_dlist_push_front((void **)&borrow_record_head, rec,
                                     offsetof(BorrowRecord, prev), offsetof(BorrowRecord, next))) {
            free(rec);
            continue;
        }
        // 插入按记录ID的哈希表
        if (!common_hash_push_front((void **)borrow_buckets, HASH_BUCKET_COUNT,
                                    rec->id, rec,
                                    offsetof(BorrowRecord, prev_hash), offsetof(BorrowRecord, next_hash))) {
            common_slist_remove_node((void **)&borrow_record_head, rec,
                                     offsetof(BorrowRecord, prev), offsetof(BorrowRecord, next));
            free(rec);
            continue;
        }
        // 插入账户的借阅链表
        if (!common_dlist_push_front((void **)&acc->borrow_list, rec,
                                     offsetof(BorrowRecord, prev_account), offsetof(BorrowRecord, next_account))) {
            common_remove_node_with_hash((void **)&borrow_record_head, (void **)borrow_buckets,
                                         HASH_BUCKET_COUNT, rec->id, rec,
                                         offsetof(BorrowRecord, prev), offsetof(BorrowRecord, next),
                                         offsetof(BorrowRecord, prev_hash), offsetof(BorrowRecord, next_hash));
            free(rec);
            continue;
        }
        // 插入图书的借阅链表
        if (!common_dlist_push_front((void **)&book->borrow_list, rec,
                                     offsetof(BorrowRecord, prev_book), offsetof(BorrowRecord, next_book))) {
            common_slist_remove_node((void **)&acc->borrow_list, rec,
                                     offsetof(BorrowRecord, prev_account), offsetof(BorrowRecord, next_account));
            common_remove_node_with_hash((void **)&borrow_record_head, (void **)borrow_buckets,
                                         HASH_BUCKET_COUNT, rec->id, rec,
                                         offsetof(BorrowRecord, prev), offsetof(BorrowRecord, next),
                                         offsetof(BorrowRecord, prev_hash), offsetof(BorrowRecord, next_hash));
            free(rec);
            continue;
        }

        loaded_count++;
    }

    fclose(fp);
    borrow_record_count = loaded_count;
}
static void save_account_data(void){
    FILE* fp = fopen("account.txt","w");
    if(fp == NULL) {
        char err_msg[128] = {0};
        if (strerror_s(err_msg, sizeof(err_msg), errno) == 0) {
            printf("Failed to open account.txt: %s\n", err_msg);
        } else {
            printf("Failed to open account.txt, errno=%d\n", errno);
        }
        return;
    }
    Account *acc = account_head;
    while (acc != NULL && acc->next != NULL) {
        acc = acc->next;
    }
    while (acc != NULL) {
        if (!write_fixed_field(fp, acc->use_name, sizeof(acc->use_name)) ||
            !write_fixed_field(fp, acc->password, sizeof(acc->password)) ||
            fprintf(fp, "%s %d %d %.17g %d %d\n",
                    acc->id,
                    acc->borrow_limit,
                    acc->borrow_count,
                    acc->fine,
                    acc->role,
                    acc->borrow_num) < 0) {
            printf("Failed to write account.txt\n");
            break;
        }
        acc = acc->prev;
    }
    fclose(fp);
}
/* 将全部图书数据保存到 book.txt，格式与 load_book_data 对应。 */
static void save_book_data(void)
{
    FILE *fp = fopen("book.txt", "w");
    if (fp == NULL) {
        char err_msg[128] = {0};
        if (strerror_s(err_msg, sizeof(err_msg), errno) == 0) {
            printf("Failed to open book.txt: %s\n", err_msg);
        } else {
            printf("Failed to open book.txt, errno=%d\n", errno);
        }
        return;
    }
    Book *book = book_head;
    while (book != NULL && book->next != NULL) {
        book = book->next;
    }
    while (book != NULL) {
        if (!write_fixed_field(fp, book->isbn, sizeof(book->isbn)) ||
            !write_fixed_field(fp, book->title, sizeof(book->title)) ||
            !write_fixed_field(fp, book->author, sizeof(book->author)) ||
            !write_fixed_field(fp, book->publisher, sizeof(book->publisher)) ||
            !write_int_field(fp, (int)book->category, 2) ||
            !write_int_field(fp, book->total, 6) ||
            !write_int_field(fp, book->borrowed, 6) ||
            !write_int_field(fp, book->borrowe_count, 6) ||
            fputc('\n', fp) == EOF) {
            printf("Failed to write book.txt or field width overflowed\n");
            break;
        }
        book = book->prev;
    }
    fclose(fp);
}
/* 将全部借阅记录保存到 records.txt，格式与 load_record_data 对应。 */
static void save_record_data(void)
{
    FILE *fp = fopen("records.txt", "w");
    if (fp == NULL) {
        char err_msg[128] = {0};
        if (strerror_s(err_msg, sizeof(err_msg), errno) == 0) {
            printf("Failed to open records.txt: %s\n", err_msg);
        } else {
            printf("Failed to open records.txt, errno=%d\n", errno);
        }
        return;
    }
    BorrowRecord *rec = borrow_record_head;
    while (rec != NULL && rec->next != NULL) {
        rec = rec->next;
    }
    while (rec != NULL) {
        const char *account_id = (rec->account != NULL) ? rec->account->id : "";
        const char *book_isbn = (rec->book != NULL) ? rec->book->isbn : "";
        if (!write_fixed_field(fp, rec->id, sizeof(rec->id)) ||
            !write_fixed_field(fp, account_id, sizeof(((Account *)0)->id)) ||
            !write_fixed_field(fp, book_isbn, sizeof(((Book *)0)->isbn)) ||
            !write_time_field(fp, rec->borrow_time, 12) ||
            !write_time_field(fp, rec->return_time, 12) ||
            !write_int_field(fp, rec->is_returned, 2) ||
            !write_double_field(fp, rec->fine, 10) ||
            fputc('\n', fp) == EOF) {
            printf("Failed to write records.txt or field width overflowed\n");
            break;
        }
        rec = rec->prev;
    }
    fclose(fp);
}
/* 对外统一加载入口：按账户→图书→借阅记录顺序执行，且仅加载一次。 */
void load_all_data(void)
{
    static int already_loaded = 0;
    if (already_loaded) {
        return;
    }
    load_account_data();
    load_book_data();
    load_record_data();
    already_loaded = 1;
}
/* 对外统一保存入口（当前预留，待后续实现具体保存逻辑）。 */
void save_all_data(void)
{
    save_account_data();
    save_book_data();
    save_record_data();
}
