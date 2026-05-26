/*
 * 模块：文本持久化与堆释放
 * 说明：固定宽度字段读写各实体文件；load_all_data / save_all_data 为总入口；
 *       program_release_heap_memory 逆序释放链表并清空哈希桶。
 */
#include "file_io.h"
#include "globals.h"
#include "account.h"
#include "book.h"
#include "record.h"
#include "payment.h"
#include "common.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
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
        return;
    }
    len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) {
        s[len - 1] = '\0';
        len--;
    }
}
/* 从固定宽度文本字段安全拷贝到目标缓冲区，并保证以 '\0' 结尾。 */
static void copy_fixed_field(
    char *dest,
     size_t dest_size,
     const char *src,
     size_t width
    )
{
    if (dest == NULL || src == NULL || dest_size == 0) return;
    size_t max_copy = width < dest_size - 1 ? width : dest_size - 1;
    size_t copy_len = strnlen(src, max_copy);
    memcpy(dest, src, copy_len);
    dest[copy_len] = '\0';
    trim_right_spaces(dest);
}
/* 校验一行记录是否至少达到解析所需的最小长度。 */
static int has_required_width(const char *line, size_t required_width)
{
    return line != NULL && strlen(line) >= required_width;
}
/* 按固定宽度写入文本字段；超出宽度时返回 0，避免静默截断。 */
static int write_fixed_field(
    FILE *fp,
    const char *text,
    size_t width
    )
{
    size_t len = 0;
    size_t i = 0;
    if (fp == NULL) return 0;
    if (text == NULL) text = "";
    len = strnlen(text, width + 1);
    if (len > width) return 0;
    if (fwrite(text, 1, len, fp) != len) return 0;
    for (i = len; i < width; ++i) if (fputc(' ', fp) == EOF) return 0;
    return 1;
}
/* 将 int 转为文本后按固定宽度写入（右对齐，左补空格）。与解析端 strtol + 去尾空格相容。 */
static int write_int_field(FILE *fp, int value, size_t width)
{
    char buffer[32] = {0};
    size_t digit_len = 0;
    size_t pad = 0;
    int n = snprintf(buffer, sizeof(buffer), "%d", value);
    if (n < 0) {
        return 0;
    }
    digit_len = (size_t)n;
    if (digit_len > width) {
        return 0;
    }
    for (pad = 0; pad + digit_len < width; ++pad) {
        if (fputc((unsigned char)' ', fp) == EOF) {
            return 0;
        }
    }
    return fwrite(buffer, 1, digit_len, fp) == digit_len ? 1 : 0;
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
    intmax_t borrow_time_raw = 0;
    intmax_t return_time_raw = 0;
    int matched = 0;
    int is_returned = 0;
    double ignored_fine = 0.0;

    if (line == NULL || id_buf == NULL || account_id_buf == NULL || book_isbn_buf == NULL ||
        borrow_time_out == NULL || return_time_out == NULL || is_returned_out == NULL) {
        return 0;
    }

    matched = sscanf(
        line,
        " %29s %29s %29s %" SCNdMAX " %" SCNdMAX " %d %lf",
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
    common_trim_inplace(id_buf);
    common_trim_inplace(account_id_buf);
    common_trim_inplace(book_isbn_buf);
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
            common_style_println(COMMON_STYLE_ERROR, "Failed to open account.txt: %s", err_msg);
        } else {
            common_style_println(COMMON_STYLE_ERROR, "Failed to open account.txt, errno=%d", errno);
        }
        return;
    }
    char line[1024];
    int max_loaded_id = 0;
    int loaded_count = 0;
    while (fgets(line, sizeof(line), fp) != NULL) {
        const size_t username_field_width = sizeof(((Account *)0)->username);
        const size_t password_field_width = sizeof(((Account *)0)->password);
        const size_t id_field_width = sizeof(((Account *)0)->id);
        const size_t account_text_prefix_width = username_field_width + password_field_width;
        line[strcspn(line, "\n")] = '\0';
        Account *acc = (Account *)malloc(sizeof(Account));
        if (acc == NULL) {
            continue;
        }
        memset(acc, 0, sizeof(Account));
        /* 账户文件前两段为固定宽度用户名和密码。 */
        copy_fixed_field(acc->username, sizeof(acc->username), line, username_field_width);
        copy_fixed_field(acc->password, sizeof(acc->password), line + username_field_width, password_field_width);
        if (acc->username[0] == '\0') {
            free(acc);
            continue;
        }
        acc->borrow_limit = 10;
        acc->total_borrow_count = 0;
        acc->fine = 0.0;
        acc->role = 0;
        acc->current_borrow_count = 0;
        /* 兼容旧记录：优先读取空格分隔的扩展字段，失败时退回固定宽度 ID。 */
            int borrow_limit = 0;
            int total_borrow_count = 0;
            double fine = 0.0;
            int role = 0;
            int current_borrow_count = 0;
            int id_value = 0;
            int matched = 0;
            const char *tail = (strlen(line) > account_text_prefix_width) ? (line + account_text_prefix_width) : "";
            matched = sscanf(tail, " %29s %d %d %lf %d %d", acc->id, &borrow_limit, &total_borrow_count, &fine, &role, &current_borrow_count);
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
                acc->total_borrow_count = total_borrow_count;
                acc->fine = fine;
                acc->role = role;
                acc->current_borrow_count = current_borrow_count;
            }
        if (acc->id[0] == '\0') {
            free(acc);
            continue;
        }
        if (!common_dlist_push_front((void **)&account_head, acc, offsetof(Account, prev), offsetof(Account, next)) ||
            !common_hash_push_front((void **)account_buckets, HASH_BUCKET_COUNT, acc->username, acc,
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
    /*在没有打开文件的情况下，输出错误信息*/
    if (fp == NULL) {
        char err_msg[128] = {0};
        if (strerror_s(err_msg, sizeof(err_msg), errno) == 0) {
            common_style_println(COMMON_STYLE_ERROR, "Failed to open book.txt: %s", err_msg);
        } else {
            common_style_println(COMMON_STYLE_ERROR, "Failed to open book.txt, errno=%d", errno);
        }
        return;
    }
    char line[1024];
    int loaded_count = 0;
    int skipped_count = 0;
    const size_t book_isbn_w = sizeof(((Book *)0)->isbn);
    const size_t book_title_w = sizeof(((Book *)0)->title);
    const size_t book_author_w = sizeof(((Book *)0)->author);
    const size_t book_publisher_w = sizeof(((Book *)0)->publisher);
    const size_t book_cat_w = 2;
    const size_t book_total_w = 6;
    const size_t book_borrowed_w = 6;
    const size_t book_borrowcnt_w = 6;
    const size_t book_cat_off = book_isbn_w + book_title_w + book_author_w + book_publisher_w;
    const size_t book_total_off = book_cat_off + book_cat_w;
    const size_t book_borrowed_off = book_total_off + book_total_w;
    const size_t book_borrowcnt_off = book_borrowed_off + book_borrowed_w;
    const size_t book_line_min_width = book_borrowcnt_off + book_borrowcnt_w;

    while (fgets(line, sizeof(line), fp) != NULL) {
        size_t L;
        line[strcspn(line, "\n")] = '\0';
        while ((L = strlen(line)) > 0 && line[L - 1] == '\r') {
            line[L - 1] = '\0';
        }
        /* 不足固定宽时在缓冲区末尾补空格，避免尾部少空格导致整条被丢弃（须 len+1 < sizeof(line)）。 */
        L = strlen(line);
        while (L < book_line_min_width && L + 1 < sizeof(line)) {
            line[L++] = ' ';
        }
        line[L] = '\0';
        if (line[strspn(line, " \t")] == '\0') {
            continue;
        }
        if (!has_required_width(line, book_line_min_width)) {
            skipped_count++;
            continue;
        }
        Book *book = (Book *)malloc(sizeof(Book));
        if (book == NULL) {
            skipped_count++;
            continue;
        }
        memset(book, 0, sizeof(Book));
        copy_fixed_field(book->isbn, sizeof(book->isbn), line, book_isbn_w);
        common_trim_inplace(book->isbn);
        copy_fixed_field(book->title, sizeof(book->title), line + book_isbn_w, book_title_w);
        copy_fixed_field(book->author, sizeof(book->author), line + book_isbn_w + book_title_w, book_author_w);
        copy_fixed_field(book->publisher, sizeof(book->publisher), line + book_isbn_w + book_title_w + book_author_w,
                          book_publisher_w);
        char cat_str[3] = {0};
        copy_fixed_field(cat_str, sizeof(cat_str), line + book_cat_off, book_cat_w);
        if (!parse_int_field(cat_str, (int *)&book->category)) {
            free(book);
            skipped_count++;
            continue;
        }
        book->total = 0;
        book->borrowed = 0;
        book->borrow_count = 0;
        char total_str[7] = {0};
        copy_fixed_field(total_str, sizeof(total_str), line + book_total_off, book_total_w);
        if (!parse_int_field(total_str, &book->total)) {
            free(book);
            skipped_count++;
            continue;
        }
        char borrowed_str[7] = {0};
        copy_fixed_field(borrowed_str, sizeof(borrowed_str), line + book_borrowed_off, book_borrowed_w);
        if (!parse_int_field(borrowed_str, &book->borrowed)) {
            free(book);
            skipped_count++;
            continue;
        }
        char borrow_count_str[7] = {0};
        copy_fixed_field(borrow_count_str, sizeof(borrow_count_str), line + book_borrowcnt_off,
                         book_borrowcnt_w);
        if (!parse_int_field(borrow_count_str, &book->borrow_count)) {
            free(book);
            skipped_count++;
            continue;
        }
        if (book->isbn[0] == '\0') {
            free(book);
            skipped_count++;
            continue;
        }
        if (!common_dlist_push_front((void **)&book_head, book, offsetof(Book, prev), offsetof(Book, next)) ||
            !common_hash_push_front((void **)book_buckets, HASH_BUCKET_COUNT, book->isbn, book,
                                    offsetof(Book, prev_hash), offsetof(Book, next_hash))) {
            (void)common_slist_remove_node((void **)&book_head, book, offsetof(Book, prev), offsetof(Book, next));
            free(book);
            skipped_count++;
            continue;
        }
        if (loaded_count < INT_MAX) {
            loaded_count++;
        }
    }
    fclose(fp);
    book_count = loaded_count;
    common_style_println(COMMON_STYLE_HINT, "已从 book.txt 载入 %d 本图书。", loaded_count);
    if (skipped_count > 0) {
        common_style_println(COMMON_STYLE_WARNING,
                            "另有 %d 行书目未能载入（行不足 %zu 列被截断、或分类/总册等数字字段无法解析、或入库失败）；"
                            "与借阅关联时还会出现「图书不存在」的提示。可用「保存书目」或由程序写出的格式对照修正。",
                            skipped_count,
                            book_line_min_width);
    }
}

/* 从 records.txt 加载借阅记录，并关联到账户链、图书链及记录哈希索引。 */
static void load_record_data(void)
{
    FILE* fp = fopen("records.txt", "r");
    if (fp == NULL) {
        char err_msg[128] = {0};
        if (strerror_s(err_msg, sizeof(err_msg), errno) == 0) {
            common_style_println(COMMON_STYLE_ERROR, "Failed to open records.txt: %s", err_msg);
        } else {
            common_style_println(COMMON_STYLE_ERROR, "Failed to open records.txt, errno=%d", errno);
        }
        return;
    }
    char line[1024];
    int loaded_count = 0;
    time_t now = time(NULL);
    Account *acc_iter = account_head;
    while (acc_iter != NULL) {
        acc_iter->fine = 0.0;
        acc_iter->total_borrow_count = 0;
        acc_iter->current_borrow_count = 0;
        acc_iter->borrow_list = NULL;
        acc_iter = acc_iter->next;
    }
    Book *book_iter = book_head;
    while (book_iter != NULL) {
        book_iter->borrowed = 0;
        book_iter->borrow_count = 0;
        book_iter->borrow_list = NULL;
        book_iter = book_iter->next;
    }
    while (fgets(line, sizeof(line), fp) != NULL) {
        line[strcspn(line, "\n")] = '\0';
        if (line[0] == '\0') continue;
        const size_t id_width           = sizeof(((BorrowRecord *)0)->id);      // 记录ID字段宽度
        const size_t account_id_width   = sizeof(((Account *)0)->id);           // 账户ID字段宽度
        const size_t book_isbn_width    = sizeof(((Book *)0)->isbn);            // 图书ISBN字段宽度
        const size_t borrow_time_width  = 12;                                   // 借书时间戳字段宽度
        const size_t return_time_width  = 12;                                   // 还书时间戳字段宽度
        const size_t is_returned_width  = 2;                                    // 是否归还字段宽度
        const size_t fine_width         = 10;                                   // 罚款字段宽度
        const size_t account_id_offset  = id_width;                             // 账户ID字段起始位置
        const size_t book_isbn_offset   = account_id_offset + account_id_width; // 图书ISBN字段起始位置
        const size_t borrow_time_offset = book_isbn_offset + book_isbn_width;   // 借书时间字段起始位置
        const size_t return_time_offset = borrow_time_offset + borrow_time_width; // 还书时间字段起始位置
        const size_t is_returned_offset = return_time_offset + return_time_width; // 是否归还字段起始位置
        const size_t fine_offset        = is_returned_offset + is_returned_width; // 罚款字段起始位置
        const size_t min_record_width   = fine_offset + fine_width;
        int parsed_by_fixed_width = has_required_width(line, min_record_width);
        int parsed_ok = 0;
        BorrowRecord *rec = (BorrowRecord *)malloc(sizeof(BorrowRecord));
        if (rec == NULL) continue;
        memset(rec, 0, sizeof(BorrowRecord));
        char id_buf[30] = {0};
        char account_id_buf[30] = {0};
        char book_isbn_buf[30] = {0};
        if (parsed_by_fixed_width) {
            copy_fixed_field(id_buf, sizeof(id_buf), line, id_width);
            copy_fixed_field(account_id_buf, sizeof(account_id_buf), line + account_id_offset, account_id_width);
            copy_fixed_field(book_isbn_buf, sizeof(book_isbn_buf), line + book_isbn_offset, book_isbn_width);
            char borrow_time_buf[13] = {0}; // 临时保存固定宽度解析出的借书时间戳
            copy_fixed_field(borrow_time_buf, sizeof(borrow_time_buf), line + borrow_time_offset, borrow_time_width);
            if (!parse_time_field(borrow_time_buf, &rec->borrow_time)) {
                parsed_by_fixed_width = 0;
            }
            char return_time_buf[13] = {0}; // 临时保存固定宽度解析出的还书时间戳
            copy_fixed_field(return_time_buf, sizeof(return_time_buf), line + return_time_offset, return_time_width);
            if (parsed_by_fixed_width && !parse_time_field(return_time_buf, &rec->return_time)) {
                parsed_by_fixed_width = 0;
            }
            char is_returned_buf[3] = {0}; // 临时保存固定宽度解析出的归还状态
            copy_fixed_field(is_returned_buf, sizeof(is_returned_buf), line + is_returned_offset, is_returned_width);
            if (parsed_by_fixed_width && !parse_int_field(is_returned_buf, &rec->is_returned)) {
                parsed_by_fixed_width = 0;
            }
            if (parsed_by_fixed_width) {
                parsed_ok = 1;
            }
        }
        if (!parsed_ok) { // 固定宽度解析失败时，尝试按空格分隔格式解析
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
        rec->fine = 0.0; // 不直接使用文件中的 fine，后面根据借阅时间重新计算
        if (rec->is_returned != 0 && rec->is_returned != 1) {
            free(rec);
            continue;
        }
        if (rec->is_returned == 1) {
            rec->fine = calc_fine_from_times(rec->borrow_time, rec->return_time);
        } else {
            rec->fine = calc_fine_from_times(rec->borrow_time, now);
        }
        Account *acc = find_account_by_id(account_id_buf); // 通过记录中的账户ID关联账户
        Book *book = find_book_by_isbn(book_isbn_buf);     // 通过记录中的ISBN关联图书
        if (acc == NULL || book == NULL) {
            common_style_println(COMMON_STYLE_WARNING,
                   "警告：借阅记录 %s 关联的账户 %s 或图书 %s 不存在，已跳过。",
                   rec->id, account_id_buf, book_isbn_buf);
            free(rec);
            continue;
        }
        rec->account = acc;
        rec->book = book;
        if (!common_dlist_push_front((void **)&borrow_record_head, rec, // 插入全局借阅记录链表
                                     offsetof(BorrowRecord, prev), offsetof(BorrowRecord, next))) {
            free(rec);
            continue;
        }
        if (!common_hash_push_front((void **)borrow_buckets, HASH_BUCKET_COUNT, // 插入记录ID哈希表
                                    rec->id, rec,
                                    offsetof(BorrowRecord, prev_hash), offsetof(BorrowRecord, next_hash))) {
            common_slist_remove_node((void **)&borrow_record_head, rec,
                                     offsetof(BorrowRecord, prev), offsetof(BorrowRecord, next));
            free(rec);
            continue;
        }
        if (!common_dlist_push_front((void **)&acc->borrow_list, rec, // 插入账户自己的借阅链表
                                     offsetof(BorrowRecord, prev_account), offsetof(BorrowRecord, next_account))) {
            common_remove_node_with_hash((void **)&borrow_record_head, (void **)borrow_buckets,
                                         HASH_BUCKET_COUNT, rec->id, rec,
                                         offsetof(BorrowRecord, prev), offsetof(BorrowRecord, next),
                                         offsetof(BorrowRecord, prev_hash), offsetof(BorrowRecord, next_hash));
            free(rec);
            continue;
        }
        if (!common_dlist_push_front((void **)&book->borrow_list, rec, // 插入图书自己的借阅链表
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
        if (rec->is_returned == 1) {
            acc->fine += rec->fine;
        } else {
            acc->current_borrow_count++;
            book->borrowed++;
        }
        acc->total_borrow_count++;
        book->borrow_count++;

        loaded_count++;
    }

    fclose(fp);
    borrow_record_count = loaded_count;
}

/* 从 payments.txt 加载模拟支付订单历史。 */
static void load_payment_order_data(void)
{
    FILE *fp = fopen("payments.txt", "r");
    char line[512];
    int loaded_count = 0;
    int max_order_id = 0;
    if (fp == NULL) {
        return;
    }
    while (fgets(line, sizeof(line), fp) != NULL) {
        char create_buf[32] = {0};
        char expire_buf[32] = {0};
        char paid_buf[32] = {0};
        int matched = 0;
        int numeric_id = 0;
        PaymentOrder *order = NULL;
        line[strcspn(line, "\n")] = '\0';
        if (line[0] == '\0') {
            continue;
        }
        order = (PaymentOrder *)malloc(sizeof(PaymentOrder));
        if (order == NULL) {
            continue;
        }
        memset(order, 0, sizeof(PaymentOrder));
        matched = sscanf(
            line,
            " %29s %29s %29s %29s %lf %19s %d %31s %31s %31s",
            order->order_id,
            order->account_id,
            order->username,
            order->record_id,
            &order->amount,
            order->method,
            &order->status,
            create_buf,
            expire_buf,
            paid_buf
        );
        if (matched != 10 ||
            !parse_time_field(create_buf, &order->create_time) ||
            !parse_time_field(expire_buf, &order->expire_time) ||
            !parse_time_field(paid_buf, &order->paid_time)) {
            free(order);
            continue;
        }
        payment_refresh_order_status(order);
        if (!common_dlist_push_front((void **)&payment_order_head, order,
                                     offsetof(PaymentOrder, prev), offsetof(PaymentOrder, next))) {
            free(order);
            continue;
        }
        if (order->order_id[0] == 'P') {
            numeric_id = atoi(order->order_id + 1);
            if (numeric_id > max_order_id) {
                max_order_id = numeric_id;
            }
        }
        loaded_count++;
    }
    fclose(fp);
    payment_order_count = loaded_count;
    payment_set_next_id(max_order_id);
}

/* 将全部账户数据保存到 account.txt，格式与 load_account_data 对应。 */
static void save_account_data(void){
    FILE* fp = fopen("account.txt","w");
    if(fp == NULL) {
        char err_msg[128] = {0};
        if (strerror_s(err_msg, sizeof(err_msg), errno) == 0) {
            common_style_println(COMMON_STYLE_ERROR, "Failed to open account.txt: %s", err_msg);
        } else {
            common_style_println(COMMON_STYLE_ERROR, "Failed to open account.txt, errno=%d", errno);
        }
        return;
    }
    Account *acc = account_head;
    while (acc != NULL && acc->next != NULL) {
        acc = acc->next;
    }
    while (acc != NULL) {
        if (!write_fixed_field(fp, acc->username, sizeof(acc->username)) ||
            !write_fixed_field(fp, acc->password, sizeof(acc->password)) ||
            fprintf(fp, "%s %d %d %.17g %d %d\n",
                    acc->id,
                    acc->borrow_limit,
                    acc->total_borrow_count,
                    acc->fine,
                    acc->role,
                    acc->current_borrow_count) < 0) {
            common_style_println(COMMON_STYLE_ERROR, "Failed to write account.txt");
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
            common_style_println(COMMON_STYLE_ERROR, "Failed to open book.txt: %s", err_msg);
        } else {
            common_style_println(COMMON_STYLE_ERROR, "Failed to open book.txt, errno=%d", errno);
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
            !write_int_field(fp, book->borrow_count, 6) ||
            fputc('\n', fp) == EOF) {
            common_style_println(COMMON_STYLE_ERROR, "Failed to write book.txt or field width overflowed");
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
            common_style_println(COMMON_STYLE_ERROR, "Failed to open records.txt: %s", err_msg);
        } else {
            common_style_println(COMMON_STYLE_ERROR, "Failed to open records.txt, errno=%d", errno);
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
            common_style_println(COMMON_STYLE_ERROR, "Failed to write records.txt or field width overflowed");
            break;
        }
        rec = rec->prev;
    }
    fclose(fp);
}

/* 将模拟支付订单历史保存到 payments.txt。 */
static void save_payment_order_data(void)
{
    FILE *fp = fopen("payments.txt", "w");
    if (fp == NULL) {
        char err_msg[128] = {0};
        if (strerror_s(err_msg, sizeof(err_msg), errno) == 0) {
            common_style_println(COMMON_STYLE_ERROR, "Failed to open payments.txt: %s", err_msg);
        } else {
            common_style_println(COMMON_STYLE_ERROR, "Failed to open payments.txt, errno=%d", errno);
        }
        return;
    }
    PaymentOrder *order = payment_order_head;
    while (order != NULL && order->next != NULL) {
        order = order->next;
    }
    while (order != NULL) {
        payment_refresh_order_status(order);
        if (fprintf(fp, "%s %s %s %s %.17g %s %d ",
                    order->order_id,
                    order->account_id,
                    order->username,
                    order->record_id,
                    order->amount,
                    order->method,
                    order->status) < 0 ||
            !write_time_field(fp, order->create_time, 20) ||
            fputc(' ', fp) == EOF ||
            !write_time_field(fp, order->expire_time, 20) ||
            fputc(' ', fp) == EOF ||
            !write_time_field(fp, order->paid_time, 20) ||
            fputc('\n', fp) == EOF) {
            common_style_println(COMMON_STYLE_ERROR, "Failed to write payments.txt");
            break;
        }
        order = order->prev;
    }
    fclose(fp);
}

/*************************************************
  Function:       load_all_data
  Description:   启动时一次性从磁盘加载账户、图书、借阅、支付订单到内存结构。
  Calls:         load_account_data, load_book_data, load_record_data, load_payment_order_data
  Return:        void（重复调用被静态标志忽略）
*************************************************/
void load_all_data(void)
{
    static int already_loaded = 0;
    if (already_loaded) {
        return;
    }
    load_account_data();
    load_book_data();
    load_record_data();
    load_payment_order_data();
    already_loaded = 1;
}
/*************************************************
  Function:       save_all_data
  Description:   退出前将内存中账户、图书、借阅、支付订单写回对应文本文件。
  Calls:         save_account_data, save_book_data, save_record_data, save_payment_order_data
*************************************************/
void save_all_data(void)
{
    save_account_data();
    save_book_data();
    save_record_data();
    save_payment_order_data();
}

/*************************************************
  Function:       program_release_heap_memory
  Description:   释放订单/借阅/图书/账户链表结点及逾期数组，复位全局计数与桶表；
                 并通知 Account 模块内置指针，避免悬挂引用。
  Calls:         overdue_array_free, account_notify_accounts_heap_freed, free, memset
  Others:        退出路径调用；勿在 load 之前重复调用导致悬空指针被使用。
*************************************************/
void program_release_heap_memory(void)
{
    PaymentOrder *po, *po_next;
    BorrowRecord *br, *br_next;
    Book *bk, *bk_next;
    Account *ac, *ac_next;

    overdue_array_free();

    for (po = payment_order_head; po != NULL; po = po_next) {
        po_next = po->next;
        free(po);
    }
    payment_order_head = NULL;
    payment_order_count = 0;

    for (br = borrow_record_head; br != NULL; br = br_next) {
        br_next = br->next;
        free(br);
    }
    borrow_record_head = NULL;
    borrow_record_count = 0;

    for (bk = book_head; bk != NULL; bk = bk_next) {
        bk_next = bk->next;
        free(bk);
    }
    book_head = NULL;
    book_count = 0;

    for (ac = account_head; ac != NULL; ac = ac_next) {
        ac_next = ac->next;
        free(ac);
    }
    account_notify_accounts_heap_freed();
    account_head = NULL;
    account_count = 0;
    current_user = NULL;

    memset(book_buckets, 0, sizeof(book_buckets));
    memset(account_buckets, 0, sizeof(account_buckets));
    memset(borrow_buckets, 0, sizeof(borrow_buckets));
}
