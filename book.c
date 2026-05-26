/*
 * 模块：图书资源
 * 说明：入库、修改、删除、关键字检索及管理端/读者端列表；与 book_buckets、book_head 同步。
 */

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include "data.h"
#include "book.h"
#include "globals.h"
#include "common.h"
#include "account.h"
typedef struct book_score{
    Book *book;
    int score;
}BookScore;
/* 单字节转小写，供不区分大小写比较 */
static inline unsigned ch_ic(char c)
{
    return (unsigned)tolower((unsigned char)c);
}
/* 不区分大小写的子串：极长模式避免栈上过大 lps 表 */
#define STR_IC_LPS_CAP 256
static const char *str_find_ic_long_naive(const char *haystack, const char *needle, size_t nlen)
{
    for (; *haystack != '\0'; haystack++) {
        const char *h = haystack;
        size_t k;
        for (k = 0; k < nlen && h[k] != '\0' && ch_ic(h[k]) == ch_ic(needle[k]); k++) {
        }
        if (k == nlen)
            return haystack;
    }
    return NULL;
}
/* 不区分大小写子串查找（keyword 非空；O(n+m) KMP，极短/极长模式有快路径） */
static const char *str_find_ic(const char *haystack, const char *needle)
{
    if (needle == NULL || needle[0] == '\0')
        return haystack;
    size_t nlen = strlen(needle);
    if (nlen == 1) {
        unsigned t = ch_ic(needle[0]);
        for (; *haystack != '\0'; haystack++) {
            if (ch_ic(*haystack) == t)
                return haystack;
        }
        return NULL;
    }
    if (nlen >= STR_IC_LPS_CAP)
        return str_find_ic_long_naive(haystack, needle, nlen);

    int lps[STR_IC_LPS_CAP];
    lps[0] = 0;
    size_t plen = 0;
    for (size_t i = 1; i < nlen; i++) {
        while (plen > 0 && ch_ic(needle[i]) != ch_ic(needle[plen]))
            plen = (size_t)lps[plen - 1];
        if (ch_ic(needle[i]) == ch_ic(needle[plen]))
            plen++;
        lps[i] = (int)plen;
    }
    size_t hi = 0, j = 0;
    while (haystack[hi] != '\0') {
        if (ch_ic(haystack[hi]) == ch_ic(needle[j])) {
            hi++;
            j++;
            if (j == nlen)
                return haystack + hi - nlen;
        } else if (j != 0) {
            j = (size_t)lps[j - 1];
        } else {
            hi++;
        }
    }
    return NULL;
}
/* 统计子串出现次数（不区分大小写） */
static int count_occurrences(const char *str, const char *keyword)
{
    int count = 0;
    const char *pos = str;
    if (str == NULL || keyword == NULL || keyword[0] == '\0')
        return 0;
    while ((pos = str_find_ic(pos, keyword)) != NULL) {
        count++;
        pos += strlen(keyword);
    }
    return count;
}
/* 单字节 ASCII 在书名里往往出现很多次；按次数计分会让「一个字母」匹配几乎全书。
 * 对此类 token 按「每字段是否命中」各记一次权重；多字节（如一个汉字）仍按出现次数计分。 */
static int token_is_single_byte_ascii_noise(const char *token, size_t len)
{
    return len == 1 && (unsigned char)token[0] < 0x80U;
}
static int token_field_score(const char *hay, const char *token, int weight, int ascii_noise)
{
    if (hay == NULL || token == NULL || token[0] == '\0')
        return 0;
    if (ascii_noise)
        return str_find_ic(hay, token) != NULL ? weight : 0;
    return count_occurrences(hay, token) * weight;
}
/* 搜索结果按分数从高到低排序 */
static int compare_score_desc(const void* a,const void* b){
    const BookScore *score_a = (const BookScore *)a;
    const BookScore *score_b = (const BookScore *)b;
    return score_b->score - score_a->score;
}
/* 图书分类的中文名称 */
const char *book_category_name(BookCategory c)
{
    switch (c) {
    case BOOK_CAT_LITERATURE:
        return "文学";
    case BOOK_CAT_SCIENCE_TECH:
        return "科技";
    case BOOK_CAT_HISTORY:
        return "历史";
    case BOOK_CAT_ART:
        return "艺术";
    case BOOK_CAT_EDUCATION:
        return "教育";
    case BOOK_CAT_ECONOMICS:
        return "经济";
    case BOOK_CAT_OTHER:
        return "其他";
    case BOOK_CAT_UNKNOWN:
    default:
        return "未分类";
    }
}

/* 与账户「说明 | 当前信息」一致；incoming_preview=1 时馆藏行显示为「本次入库数量」（待入库核对） */
void book_print_profile_table(const Book *book, const char *title_banner, int incoming_preview)
{
    int widths[] = {12, 4};
    char tbuf[32], bbuf[32], abuf[32];
    const char *hdr[] = { "说明", "当前信息" };
    const char *total_label = incoming_preview ? "本次入库数量" : "馆藏总数";

    if (book == NULL) {
        return;
    }
    snprintf(tbuf, sizeof(tbuf), "%d", book->total);
    snprintf(bbuf, sizeof(bbuf), "%d", book->borrowed);
    snprintf(abuf, sizeof(abuf), "%d", book->borrow_count);

    common_update_table_width(&widths[0], hdr[0]);
    common_update_table_width(&widths[1], hdr[1]);
    common_update_table_width(&widths[0], "书号（ISBN）");
    common_update_table_width(&widths[0], "书名");
    common_update_table_width(&widths[0], "作者");
    common_update_table_width(&widths[0], "出版社");
    common_update_table_width(&widths[0], "分类");
    common_update_table_width(&widths[0], total_label);
    common_update_table_width(&widths[0], "外借在册");
    common_update_table_width(&widths[0], "累计借出次数");
    common_update_table_width_trimmed(&widths[1], book->isbn);
    common_update_table_width_trimmed(&widths[1], book->title);
    common_update_table_width_trimmed(&widths[1], book->author);
    common_update_table_width_trimmed(&widths[1], book->publisher);
    common_update_table_width(&widths[1], book_category_name(book->category));
    common_update_table_width(&widths[1], tbuf);
    common_update_table_width(&widths[1], bbuf);
    common_update_table_width(&widths[1], abuf);

    if (title_banner != NULL && title_banner[0] != '\0') {
        printf("\n%s\n", title_banner);
    }
    common_table_border(widths, 2, "┌", "┬", "┐");
    common_table_row_wrapped(2, hdr, widths);
    common_table_border(widths, 2, "├", "┼", "┤");
    {
        char disp_isbn[sizeof(((Book *)0)->isbn) + 8];
        char disp_title[sizeof(((Book *)0)->title) + 12];
        char disp_author[sizeof(((Book *)0)->author) + 8];
        char disp_pub[sizeof(((Book *)0)->publisher) + 8];
        common_trimmed_copy(disp_isbn, sizeof(disp_isbn), book->isbn);
        common_trimmed_copy(disp_title, sizeof(disp_title), book->title);
        common_trimmed_copy(disp_author, sizeof(disp_author), book->author);
        common_trimmed_copy(disp_pub, sizeof(disp_pub), book->publisher);
        const char *row1[] = { "书号（ISBN）", disp_isbn };
        const char *row2[] = { "书名", disp_title };
        const char *row3[] = { "作者", disp_author };
        const char *row4[] = { "出版社", disp_pub };
        const char *row5[] = { "分类", book_category_name(book->category) };
        const char *row6[] = { total_label, tbuf };
        const char *row7[] = { "外借在册", bbuf };
        const char *row8[] = { "累计借出次数", abuf };
        common_table_row_wrapped(2, row1, widths);
        common_table_row_wrapped(2, row2, widths);
        common_table_row_wrapped(2, row3, widths);
        common_table_row_wrapped(2, row4, widths);
        common_table_row_wrapped(2, row5, widths);
        common_table_row_wrapped(2, row6, widths);
        common_table_row_wrapped(2, row7, widths);
        common_table_row_wrapped(2, row8, widths);
    }
    common_table_border(widths, 2, "└", "┴", "┘");
}
/* 计算图书与关键字的匹配程度 */
static int calculate_book_score(Book *book, const char *keyword)
{
    if (book == NULL || keyword == NULL || keyword[0] == '\0')
        return 0;
    char kw_copy[100];
    snprintf(kw_copy, sizeof(kw_copy), "%s", keyword);
    int total_score = 0;
    const int weight_title = 5;
    const int weight_author = 3;
    const int weight_publisher = 2;
    const int weight_category = 2;
    const int weight_isbn = 1;
    const char *cat_name = book_category_name(book->category);
    char *p = kw_copy;
    while (*p != '\0') {
        p += strspn(p, " \t\r\n");
        if (*p == '\0')
            break;
        size_t len = strcspn(p, " \t\r\n");
        if (len >= 1) {
            char token[100];
            if (len >= sizeof(token))
                len = sizeof(token) - 1;
            memcpy(token, p, len);
            token[len] = '\0';

            {
                int asc_noise = token_is_single_byte_ascii_noise(token, len);
                total_score += token_field_score(book->title, token, weight_title, asc_noise);
                total_score += token_field_score(book->author, token, weight_author, asc_noise);
                total_score += token_field_score(book->publisher, token, weight_publisher, asc_noise);
                total_score += token_field_score(cat_name, token, weight_category, asc_noise);
                total_score += token_field_score(book->isbn, token, weight_isbn, asc_noise);
            }
        }
        p += len;
    }
    return total_score;
}

/* 录入图书时每一步的提示文字 */
static const char *book_prompt_step(int step)
{
    switch (step) {
    case 0:
        return "请输入书号（直接回车结束输入）: ";
    case 1:
        return "请输入书名: ";
    case 2:
        return "请输入作者: ";
    case 3:
        return "请输入出版社: ";
    case 4:
        return "\n请选择图书分类：\n"
               "  1. 文学\n"
               "  2. 科技\n"
               "  3. 历史\n"
               "  4. 艺术\n"
               "  5. 教育\n"
               "  6. 经济\n"
               "  7. 其他\n"
               "请输入分类编号（1-7）: ";
    case 5:
        return "请输入本次入库数量（正整数）: ";
    default:
        return NULL;
    }
}

/* 处理录入图书时每一步的输入 */
static int book_apply_step(int step, const char *buffer, void *userdata)
{
    Book *book = (Book *)userdata;

    if (step >= 0 && step <= 3) {
        switch (step) {
        case 0:
            snprintf(book->isbn, sizeof(book->isbn), "%s", buffer);
            common_trim_inplace(book->isbn);
            break;
        case 1:
            snprintf(book->title, sizeof(book->title), "%s", buffer);
            break;
        case 2:
            snprintf(book->author, sizeof(book->author), "%s", buffer);
            break;
        case 3:
            snprintf(book->publisher, sizeof(book->publisher), "%s", buffer);
            break;
        default:
            break;
        }
        return 1;
    }
    if (step == 4) {
        char *endptr = NULL;
        long cat = strtol(buffer, &endptr, 10);
        while (endptr != NULL && *endptr != '\0' && (*endptr == ' ' || *endptr == '\t'))
            endptr++;
        if (endptr == buffer || (endptr != NULL && *endptr != '\0') || cat < (long)BOOK_CAT_LITERATURE || cat > (long)BOOK_CAT_OTHER) {
            common_style_println(COMMON_STYLE_WARNING, "分类请输入 1-7 之间的整数。");
            return 0;
        }
        book->category = (BookCategory)cat;
        return 1;
    }
    if (step == 5) {
        char *endptr = NULL;
        long qty = strtol(buffer, &endptr, 10);
        while (endptr != NULL && *endptr != '\0' && (*endptr == ' ' || *endptr == '\t'))
            endptr++;
        if (endptr == buffer || (endptr != NULL && *endptr != '\0') || qty <= 0 || qty > 1000000000L) {
            common_style_println(COMMON_STYLE_WARNING, "数量必须为正整数，请重新输入。");
            return 0;
        }
        book->total = (int)qty;
        return 1;
    }
    return 0;
}

/* 判断两本书信息是否相同（不含书号） */
static int same_book_info(const Book *a, const Book *b)
{
    return (a->category == b->category &&
            strcmp(a->title, b->title) == 0 &&
            strcmp(a->author, b->author) == 0 &&
            strcmp(a->publisher, b->publisher) == 0);
}

/* 单字段重录（step 与 book_apply_step / book_prompt_step 一致，0-5） */
static int book_reinput_one_field(Book *book, int step)
{
    char line[512];
    const char *prompt;
    if (book == NULL || step < 0 || step > 5) {
        return 0;
    }
    prompt = book_prompt_step(step);
    if (prompt == NULL) {
        return 0;
    }
    while (1) {
        if (input_string_ex(prompt, line, sizeof(line), 0, "读取输入失败，请重试。") <= 0) {
            return 0;
        }
        if (!book_apply_step(step, line, book)) {
            continue;
        }
        if (step == 0 && book->isbn[0] == '\0') {
            common_style_println(COMMON_STYLE_ERROR, "书号不能为空，请重新输入。");
            continue;
        }
        return 1;
    }
}

/* 录入完成后：展示汇总 → 确认 / 改单项 / 取消。返回 1 表示可调用 add_book，0 表示放弃入库 */
static int book_confirm_or_revise_before_add(Book *book)
{
    int choice;
    int field;
    if (book == NULL) {
        return 0;
    }
    while (1) {
        book_print_profile_table(book, "========== 请核对以下入库信息 ==========", 1);
        printf("1. 确认无误，提交入库\n");
        printf("2. 修改其中某项后重新核对\n");
        printf("0. 取消本次入库\n");
        choice = input_int("请选择（0-2）：", 0, 2, "请输入 0-2。");
        if (choice == 0) {
            return 0;
        }
        if (choice == 1) {
            return 1;
        }
        if (choice != 2) {
            continue;
        }
        printf("请选择要修改的项：1.书号 2.书名 3.作者 4.出版社 5.分类 6.入库数量 0.返回核对\n");
        field = input_int("请选择（0-6）：", 0, 6, "请输入 0-6。");
        if (field == 0) {
            continue;
        }
        if (field < 1 || field > 6) {
            continue;
        }
        if (!book_reinput_one_field(book, field - 1)) {
            common_style_println(COMMON_STYLE_HINT, "已取消该项修改。");
        }
    }
}

/* 修改图书退出时：三列表格对齐显示修改前 / 修改后 */
static void book_print_old_new_compare_table(const Book *before, const Book *after)
{
    int widths[3] = {14, 28, 28};
    char tbuf[16], bbuf[16];
    char n1b[16], n1a[16], n2b[16], n2a[16], n3b[16], n3a[16];
    const char *hdr[] = { "项目", "修改前", "修改后" };
    const char *r1[3], *r2[3], *r3[3], *r4[3], *r5[3], *r6[3], *r7[3], *r8[3];
    char b_isbn[sizeof(before->isbn) + 8];
    char a_isbn[sizeof(after->isbn) + 8];
    char b_tit[sizeof(before->title) + 12];
    char a_tit[sizeof(after->title) + 12];
    char b_au[sizeof(before->author) + 8];
    char a_au[sizeof(after->author) + 8];
    char b_pub[sizeof(before->publisher) + 8];
    char a_pub[sizeof(after->publisher) + 8];
    int i;
    if (before == NULL || after == NULL) {
        return;
    }
    for (i = 0; i < 3; i++) {
        common_update_table_width(&widths[i], hdr[i]);
    }
    common_update_table_width(&widths[0], "书号（ISBN）");
    common_update_table_width_trimmed(&widths[1], before->isbn);
    common_update_table_width_trimmed(&widths[2], after->isbn);
    common_update_table_width(&widths[0], "书名");
    common_update_table_width_trimmed(&widths[1], before->title);
    common_update_table_width_trimmed(&widths[2], after->title);
    common_update_table_width(&widths[0], "作者");
    common_update_table_width_trimmed(&widths[1], before->author);
    common_update_table_width_trimmed(&widths[2], after->author);
    common_update_table_width(&widths[0], "出版社");
    common_update_table_width_trimmed(&widths[1], before->publisher);
    common_update_table_width_trimmed(&widths[2], after->publisher);
    common_update_table_width(&widths[0], "分类");
    common_update_table_width(&widths[1], book_category_name(before->category));
    common_update_table_width(&widths[2], book_category_name(after->category));
    snprintf(tbuf, sizeof(tbuf), "%d", before->total);
    snprintf(bbuf, sizeof(bbuf), "%d", after->total);
    common_update_table_width(&widths[0], "馆藏总数");
    common_update_table_width(&widths[1], tbuf);
    common_update_table_width(&widths[2], bbuf);
    snprintf(tbuf, sizeof(tbuf), "%d", before->borrowed);
    snprintf(bbuf, sizeof(bbuf), "%d", after->borrowed);
    common_update_table_width(&widths[0], "外借在册");
    common_update_table_width(&widths[1], tbuf);
    common_update_table_width(&widths[2], bbuf);
    snprintf(tbuf, sizeof(tbuf), "%d", before->borrow_count);
    snprintf(bbuf, sizeof(bbuf), "%d", after->borrow_count);
    common_update_table_width(&widths[0], "累计借出次数");
    common_update_table_width(&widths[1], tbuf);
    common_update_table_width(&widths[2], bbuf);

    common_trimmed_copy(b_isbn, sizeof(b_isbn), before->isbn);
    common_trimmed_copy(a_isbn, sizeof(a_isbn), after->isbn);
    common_trimmed_copy(b_tit, sizeof(b_tit), before->title);
    common_trimmed_copy(a_tit, sizeof(a_tit), after->title);
    common_trimmed_copy(b_au, sizeof(b_au), before->author);
    common_trimmed_copy(a_au, sizeof(a_au), after->author);
    common_trimmed_copy(b_pub, sizeof(b_pub), before->publisher);
    common_trimmed_copy(a_pub, sizeof(a_pub), after->publisher);
    r1[0] = "书号（ISBN）"; r1[1] = b_isbn; r1[2] = a_isbn;
    r2[0] = "书名";         r2[1] = b_tit;  r2[2] = a_tit;
    r3[0] = "作者";         r3[1] = b_au;   r3[2] = a_au;
    r4[0] = "出版社";       r4[1] = b_pub;  r4[2] = a_pub;
    r5[0] = "分类";       r5[1] = book_category_name(before->category);
    r5[2] = book_category_name(after->category);
    snprintf(n1b, sizeof(n1b), "%d", before->total);
    snprintf(n1a, sizeof(n1a), "%d", after->total);
    r6[0] = "馆藏总数";   r6[1] = n1b;                   r6[2] = n1a;
    snprintf(n2b, sizeof(n2b), "%d", before->borrowed);
    snprintf(n2a, sizeof(n2a), "%d", after->borrowed);
    r7[0] = "外借在册";   r7[1] = n2b;                   r7[2] = n2a;
    snprintf(n3b, sizeof(n3b), "%d", before->borrow_count);
    snprintf(n3a, sizeof(n3a), "%d", after->borrow_count);
    r8[0] = "累计借出次数"; r8[1] = n3b;                 r8[2] = n3a;

    printf("\n========== 修改前后对照 ==========\n");
    common_table_border(widths, 3, "┌", "┬", "┐");
    common_table_row_wrapped(3, hdr, widths);
    common_table_border(widths, 3, "├", "┼", "┤");
    common_table_row_wrapped(3, r1, widths);
    common_table_row_wrapped(3, r2, widths);
    common_table_row_wrapped(3, r3, widths);
    common_table_row_wrapped(3, r4, widths);
    common_table_row_wrapped(3, r5, widths);
    common_table_row_wrapped(3, r6, widths);
    common_table_row_wrapped(3, r7, widths);
    common_table_row_wrapped(3, r8, widths);
    common_table_border(widths, 3, "└", "┴", "┘");
}

static int book_editable_fields_equal(const Book *a, const Book *b)
{
    if (a == NULL || b == NULL) {
        return 0;
    }
    return strcmp(a->title, b->title) == 0 &&
           strcmp(a->author, b->author) == 0 &&
           strcmp(a->publisher, b->publisher) == 0 &&
           a->category == b->category;
}

/* 判断图书 ISBN 是否匹配 */
 int book_isbn_match(const void *node, const void *key)
{
    const Book *book = (const Book *)node;
    const char *isbn = (const char *)key;
    return common_str_equal_trimmed(book->isbn, isbn);
}

/* 按 ISBN 查找图书 */
Book *find_book_by_isbn(const char *isbn)
{
    char key[sizeof(((Book *)0)->isbn)];
    if (isbn == NULL)
        return NULL;
    snprintf(key, sizeof(key), "%s", isbn);
    common_trim_inplace(key);
    if (key[0] == '\0')
        return NULL;
    return (Book *)common_hash_find_node(
        (void **)book_buckets,
        HASH_BUCKET_COUNT,
        key,
        offsetof(Book, next_hash),
        book_isbn_match);
}

/* 交互式录入图书信息 */
int input_book_data(Book *book)
{
    if (book == NULL)
        return 0;
    memset(book, 0, sizeof(*book));
    if (!common_input_multi_string_steps(
            "录入提示：输入 /b 可返回上一项；在书号处直接回车可取消。\n",
            6,
            "输入不能为空，请重新输入。",
            book_prompt_step,
            book_apply_step,
            book))
        return 0;
    book->borrowed = 0;
    book->borrow_count = 0;
    book->prev = NULL;
    book->next = NULL;
    book->next_hash = NULL;
    book->prev_hash = NULL;
    return 1;
}

/* 添加或合并图书 */
int add_book(const Book *new_book){
    if(new_book==NULL) return ERR_PARAM;
    if(new_book->isbn[0]=='\0') return ERR_INVALID_BOOK;
    Book *exist = find_book_by_isbn(new_book->isbn);
    if(exist!=NULL){
        if(same_book_info(exist,new_book)){
            exist->total += new_book->total;
            return ERR_OK;
    }else{
        common_style_println(COMMON_STYLE_WARNING, "检测到 ISBN 相同但书目信息不同，请对照下表后选择操作。");
        book_print_old_new_compare_table(exist, new_book);
        int confirm = common_confirm_yes_no("是否覆盖信息？(y/n)\n（输入1覆盖信息并累加库存，输入2不覆盖信息但添加数量，其他输入不覆盖信息且不添加数量）: ");
        if (confirm == 1) {
            snprintf(exist->title,sizeof(exist->title),"%s",new_book->title);
            snprintf(exist->author,sizeof(exist->author),"%s",new_book->author);
            snprintf(exist->publisher,sizeof(exist->publisher),"%s",new_book->publisher);
            exist->category = new_book->category;
            exist->total += new_book->total;
            return ERR_OK;
        }else if(confirm == 2){
            common_style_println(COMMON_STYLE_SUCCESS, "图书信息保留旧信息，新图书信息未添加，添加图书的数量为%d", new_book->total);
            exist->total += new_book->total;
            return ERR_OK;
        }else{
            common_style_println(COMMON_STYLE_HINT, "图书信息保留旧信息，图书数量未添加");
            return ERR_INVALID_BOOK;
        }
    }
}
    Book* new_node=(Book*)malloc(sizeof(Book));
    if(new_node==NULL) return ERR_MEMORY;
    memcpy(new_node,new_book,sizeof(Book));

    if (!common_dlist_push_front((void **)&book_head, new_node, offsetof(Book, prev), offsetof(Book, next))) {
        free(new_node);
        return ERR_MEMORY;
    }
    if (!common_hash_push_front((void **)book_buckets, HASH_BUCKET_COUNT, new_book->isbn, new_node,
        offsetof(Book, prev_hash), offsetof(Book, next_hash))) {
        (void)common_slist_remove_node((void **)&book_head, new_node, offsetof(Book, prev), offsetof(Book, next));
        free(new_node);
        return ERR_MEMORY;
    }
    book_count++;
    return ERR_OK;
}//增加新图书
/* 修改图书信息（编辑仅写入草稿，退出时表格确认后再写回书目） */
int update_book(const char *isbn){
    if (isbn == NULL) return ERR_PARAM;
    Book *target = find_book_by_isbn(isbn);
    if (target == NULL) return ERR_NOT_FOUND;

    Book original;
    Book draft;
    memcpy(&original, target, sizeof(Book));
    memcpy(&draft, target, sizeof(Book));

    printf("\n========== 当前图书完整信息（修改前快照）==========\n");
    printf("以下编辑仅影响草稿，需退出时确认后才会写入系统。\n");
    book_print_profile_table(&draft, NULL, 0);
    while (1) {
        int result = input_int(
            "请选择要修改的字段（0 结束并核对保存）\n1.书名\n2.作者\n3.出版社\n4.分类\n0.结束编辑并核对: ",
            0, 4, "请输入0-4之间的整数。"
        );
        switch (result) {
            case 1: {
                char new_title[sizeof(draft.title)];
                if (input_string_ex("请输入新的书名（直接回车可取消）: ", new_title, sizeof(new_title), 1, "读取输入失败。") <= 0
                    || new_title[0] == '\0') {
                    common_style_println(COMMON_STYLE_HINT, "取消修改书名。");
                    break;
                }
                snprintf(draft.title, sizeof(draft.title), "%s", new_title);
                common_style_println(COMMON_STYLE_SUCCESS, "（草稿）书名已改为：%s", draft.title);
                break;
            }
            case 2: {
                char new_author[sizeof(draft.author)];
                if (input_string_ex("请输入新的作者（直接回车可取消）: ", new_author, sizeof(new_author), 1, "读取输入失败。") <= 0
                    || new_author[0] == '\0') {
                    common_style_println(COMMON_STYLE_HINT, "取消修改作者。");
                    break;
                }
                snprintf(draft.author, sizeof(draft.author), "%s", new_author);
                common_style_println(COMMON_STYLE_SUCCESS, "（草稿）作者已改为：%s", draft.author);
                break;
            }
            case 3: {
                char new_publisher[sizeof(draft.publisher)];
                if (input_string_ex("请输入新的出版社（直接回车可取消）: ", new_publisher, sizeof(new_publisher), 1, "读取输入失败。") <= 0
                    || new_publisher[0] == '\0') {
                    common_style_println(COMMON_STYLE_HINT, "取消修改出版社。");
                    break;
                }
                snprintf(draft.publisher, sizeof(draft.publisher), "%s", new_publisher);
                common_style_println(COMMON_STYLE_SUCCESS, "（草稿）出版社已改为：%s", draft.publisher);
                break;
            }
            case 4: {
                char category_text[32];
                char *endptr = NULL;
                long c;
                if (input_string_ex(
                    "\n请选择新的图书分类：\n"
                    "  1. 文学\n"
                    "  2. 科技\n"
                    "  3. 历史\n"
                    "  4. 艺术\n"
                    "  5. 教育\n"
                    "  6. 经济\n"
                    "  7. 其他\n"
                    "请输入分类编号（1-7）: ",
                    category_text, sizeof(category_text), 1, "读取输入失败。") <= 0
                    || category_text[0] == '\0') {
                    common_style_println(COMMON_STYLE_HINT, "取消修改分类。");
                    break;
                }
                c = strtol(category_text, &endptr, 10);
                while (endptr != NULL && (*endptr == ' ' || *endptr == '\t')) {
                    endptr++;
                }
                if (endptr == category_text || (endptr != NULL && *endptr != '\0')
                    || c < (int)BOOK_CAT_LITERATURE || c > (int)BOOK_CAT_OTHER) {
                    common_style_println(COMMON_STYLE_WARNING, "请输入1-7之间的整数。");
                    break;
                }
                draft.category = (BookCategory)c;
                common_style_println(COMMON_STYLE_SUCCESS, "（草稿）分类已改为：%s", book_category_name(draft.category));
                break;
            }
            case 0:
                if (book_editable_fields_equal(&original, &draft)) {
                    common_print_hint("未修改书名、作者、出版社或分类，无需保存。");
                    return ERR_OK;
                }
                book_print_old_new_compare_table(&original, &draft);
                if (common_confirm_yes_no("确定按上表将修改写入书目记录吗？(y/n) ") != 1) {
                    common_print_hint("已取消保存，书目信息未改变。");
                    return ERR_OK;
                }
                snprintf(target->title, sizeof(target->title), "%s", draft.title);
                snprintf(target->author, sizeof(target->author), "%s", draft.author);
                snprintf(target->publisher, sizeof(target->publisher), "%s", draft.publisher);
                target->category = draft.category;
                common_print_success("修改已保存。");
                return ERR_OK;
            default:
                break;
        }
    }
    return ERR_OK;
}//修改图书
/* 删除图书 - 显示信息并让用户确认 */
int delete_book(const char *isbn){
    if(isbn==NULL) return ERR_PARAM;
    Book *target = find_book_by_isbn(isbn);
    if(target==NULL) return ERR_NOT_FOUND;
    if(target->borrowed>0) return ERR_BORROWED;
    if (target->borrow_list != NULL) {
        common_print_warning("该图书仍有关联借阅记录，无法删除。");
        return ERR_BORROWED;
    }

    book_print_profile_table(target, "=== 确认删除以下图书 ===", 0);
    int confirm = common_confirm_yes_no("确定要删除这本书吗？(y/n): ");
    if (confirm != 1) {
        common_style_println(COMMON_STYLE_HINT, "已取消删除。");
        return ERR_OK;
    }

    if(common_remove_node_with_hash(
        (void **)&book_head,
        (void **)book_buckets,
        HASH_BUCKET_COUNT,
        isbn,
        (void *)target,
        offsetof(Book,prev),
        offsetof(Book,next),
        offsetof(Book,prev_hash),
        offsetof(Book,next_hash)
    )==0) return ERR_MEMORY;
    free(target);
    if (book_count > 0)
        book_count--;
    common_style_println(COMMON_STYLE_SUCCESS, "图书删除成功。");
    return ERR_OK;
}//删除图书
/* 按关键字搜索图书 */
int search_book_by_keyword(const char *keyword, int admin_table){
    if(keyword==NULL || keyword[0]=='\0' || strspn(keyword, " \t\r\n") == strlen(keyword)) {
        common_style_println(COMMON_STYLE_ERROR, "关键字不能为空。");
        return ERR_PARAM;
    }
    if(book_count==0){
        common_style_println(COMMON_STYLE_HINT, "暂无图书。");
        return ERR_NOT_FOUND;
    }
    BookScore *book_scores = (BookScore*)malloc(book_count*sizeof(BookScore));
    if (book_scores == NULL) {
        common_style_println(COMMON_STYLE_ERROR, "内存不足，无法完成搜索。");
        return ERR_MEMORY;
    }
    Book* p=book_head;
    int index=0;
    while(p!=NULL){
        int score=calculate_book_score(p,keyword);
        if(score>0 && index < book_count){
            book_scores[index].book=p;
            book_scores[index].score=score;
            index++;
        }
        p=p->next;
    }
    if(index==0){
        common_style_println(COMMON_STYLE_WARNING, "未找到匹配的图书。");
        free(book_scores);
        return ERR_NOT_FOUND;
    }
    qsort(book_scores,index,sizeof(BookScore),compare_score_desc);
    printf("==============搜索结果==============\n");
    int admin_view = (admin_table != 0);
    int ncols = admin_view ? 9 : 6;
    int widths[9] = {4, 4, 4, 4, 6, 4, 4, 4, 4};
    if (admin_view) {
        common_update_table_width(&widths[0], "排名");
        common_update_table_width(&widths[1], "ISBN");
        common_update_table_width(&widths[2], "书名");
        common_update_table_width(&widths[3], "作者");
        common_update_table_width(&widths[4], "出版社");
        common_update_table_width(&widths[5], "分类");
        common_update_table_width(&widths[6], "馆藏总数");
        common_update_table_width(&widths[7], "外借在册");
        common_update_table_width(&widths[8], "累计借出次");
    } else {
        common_update_table_width(&widths[0], "ISBN");
        common_update_table_width(&widths[1], "书名");
        common_update_table_width(&widths[2], "作者");
        common_update_table_width(&widths[3], "出版社");
        common_update_table_width(&widths[4], "分类");
        common_update_table_width(&widths[5], "借阅状态");
        common_update_table_width(&widths[5], "暂无可借");
    }
    for (int i = 0; i < index; i++) {
        Book *b = book_scores[i].book;
        if (admin_view) {
            common_update_table_width_int(&widths[0], i + 1);
            common_update_table_width_trimmed(&widths[1], b->isbn);
            common_update_table_width_trimmed(&widths[2], b->title);
            common_update_table_width_trimmed(&widths[3], b->author);
            common_update_table_width_trimmed(&widths[4], b->publisher);
            common_update_table_width(&widths[5], book_category_name(b->category));
            common_update_table_width_int(&widths[6], b->total);
            common_update_table_width_int(&widths[7], b->borrowed);
            common_update_table_width_int(&widths[8], b->borrow_count);
        } else {
            common_update_table_width_trimmed(&widths[0], b->isbn);
            common_update_table_width_trimmed(&widths[1], b->title);
            common_update_table_width_trimmed(&widths[2], b->author);
            common_update_table_width_trimmed(&widths[3], b->publisher);
            common_update_table_width(&widths[4], book_category_name(b->category));
        }
    }
    common_table_border(widths, ncols, "┌", "┬", "┐");
    printf("│");
    if (admin_view) {
        common_table_cell("排名", widths[0]);
        common_table_cell("ISBN", widths[1]);
        common_table_cell("书名", widths[2]);
        common_table_cell("作者", widths[3]);
        common_table_cell("出版社", widths[4]);
        common_table_cell("分类", widths[5]);
        common_table_cell("馆藏总数", widths[6]);
        common_table_cell("外借在册", widths[7]);
        common_table_cell("累计借出次", widths[8]);
    } else {
        common_table_cell("ISBN", widths[0]);
        common_table_cell("书名", widths[1]);
        common_table_cell("作者", widths[2]);
        common_table_cell("出版社", widths[3]);
        common_table_cell("分类", widths[4]);
        common_table_cell("借阅状态", widths[5]);
    }
    printf("\n");
    common_table_border(widths, ncols, "├", "┼", "┤");
    for (int i = 0; i < index; i++) {
        Book *b = book_scores[i].book;
        char rankbuf[16], buf6[16], buf7[16], buf8[16];
        const char *row[9];
        if (admin_view) {
            char dis_isbn[sizeof(b->isbn) + 8];
            char dis_tit[sizeof(b->title) + 12];
            char dis_au[sizeof(b->author) + 8];
            char dis_pub[sizeof(b->publisher) + 8];
            snprintf(rankbuf, sizeof(rankbuf), "%d", i + 1);
            snprintf(buf6, sizeof(buf6), "%d", b->total);
            snprintf(buf7, sizeof(buf7), "%d", b->borrowed);
            snprintf(buf8, sizeof(buf8), "%d", b->borrow_count);
            common_trimmed_copy(dis_isbn, sizeof(dis_isbn), b->isbn);
            common_trimmed_copy(dis_tit, sizeof(dis_tit), b->title);
            common_trimmed_copy(dis_au, sizeof(dis_au), b->author);
            common_trimmed_copy(dis_pub, sizeof(dis_pub), b->publisher);
            row[0] = rankbuf;
            row[1] = dis_isbn;
            row[2] = dis_tit;
            row[3] = dis_au;
            row[4] = dis_pub;
            row[5] = book_category_name(b->category);
            row[6] = buf6;
            row[7] = buf7;
            row[8] = buf8;
            common_table_row_wrapped(ncols, row, widths);
        } else {
            int avail = b->total - b->borrowed;
            if (avail < 0)
                avail = 0;
            printf("│");
            printf(" ");
            common_print_field_trimmed(b->isbn, widths[0]);
            printf(" │");
            printf(" ");
            common_print_field_trimmed(b->title, widths[1]);
            printf(" │");
            printf(" ");
            common_print_field_trimmed(b->author, widths[2]);
            printf(" │");
            printf(" ");
            common_print_field_trimmed(b->publisher, widths[3]);
            printf(" │");
            printf(" ");
            common_print_field(book_category_name(b->category), widths[4]);
            printf(" │");
            printf(" ");
            common_print_borrow_availability_field(avail, widths[5]);
            printf(" │\n");
        }
    }
    common_table_border(widths, ncols, "└", "┴", "┘");
    if (admin_view)
        common_style_println(COMMON_STYLE_HINT, "共 %d 本图书", index);
    else {
        common_style_println(COMMON_STYLE_HINT, "共 %d 本图书。", index);
        printf("图例：");
        common_style_begin(COMMON_STYLE_SUCCESS);
        printf("可借阅");
        common_style_end();
        printf(" = 当前在馆尚有可借册；");
        common_style_begin(COMMON_STYLE_ERROR);
        printf("暂无可借");
        common_style_end();
        printf(" = 当前无在馆可借。\n");
    }
    free(book_scores);
    return ERR_OK;
}
static void book_admin_handle_choice(int choice)
{
    char isbn[30];
    char keyword[100];
    switch (choice) {
    case 1: {
        printf("请输入新图书的信息（在ISBN（书号）处直接回车可取消）：\n");
        Book new_book;
        if (input_book_data(&new_book) == 0) {
            common_style_println(COMMON_STYLE_HINT, "取消增加图书。");
            common_wait_for_continue(NULL);
            break;
        }
        if (!book_confirm_or_revise_before_add(&new_book)) {
            common_style_println(COMMON_STYLE_HINT, "已取消入库。");
            common_wait_for_continue(NULL);
            break;
        }
        int result = add_book(&new_book);
        if (result == ERR_OK) {
            common_print_success("增加图书成功。");
        } else {
            common_style_println(COMMON_STYLE_ERROR, "增加图书失败（错误码 %d）。", result);
        }
        common_wait_for_continue(NULL);
        break;
    }
    case 2: {
        printf("请输入要修改的图书的ISBN（直接回车可取消操作）：\n");
        if (input_string_ex("ISBN: ", isbn, sizeof(isbn), 1, "读取输入失败，请重试。") <= 0
            || isbn[0] == '\0') {
            common_style_println(COMMON_STYLE_HINT, "取消修改图书。");
            common_wait_for_continue(NULL);
            break;
        }
        int result = update_book(isbn);
        if (result == ERR_NOT_FOUND) {
            common_print_warning("未找到该ISBN的图书。");
        } else if (result != ERR_OK) {
            common_style_println(COMMON_STYLE_ERROR, "修改图书遇到问题（错误码 %d）。", result);
        }
        common_wait_for_continue(NULL);
        break;
    }
    case 3: {
        printf("请输入要删除的图书的ISBN（书号）（直接回车可取消操作）：\n");
        if (input_string_ex("ISBN（书号）: ", isbn, sizeof(isbn), 1, "ISBN不能为空。") <= 0 || isbn[0] == '\0') {
            common_style_println(COMMON_STYLE_HINT, "取消删除图书。");
            common_wait_for_continue(NULL);
            break;
        }
        int result = delete_book(isbn);
        if (result == ERR_OK) {
            common_print_success("删除图书成功。");
        } else if (result == ERR_BORROWED) {
            common_print_warning("该图书有借出记录，无法删除。");
        } else if (result == ERR_NOT_FOUND) {
            common_print_warning("未找到该ISBN的图书。");
        } else {
            common_style_println(COMMON_STYLE_ERROR, "删除图书失败（错误码 %d）。", result);
        }
        common_wait_for_continue(NULL);
        break;
    }
    case 4: {
        printf("请输入要查找的图书的ISBN（直接回车可取消操作）：\n");
        if (input_string_ex("ISBN: ", isbn, sizeof(isbn), 1, "读取输入失败，请重试。") <= 0
            || isbn[0] == '\0') {
            common_style_println(COMMON_STYLE_HINT, "取消查找图书。");
            common_wait_for_continue(NULL);
            break;
        }
        Book *result = find_book_by_isbn(isbn);
        if (result == NULL)
            common_style_println(COMMON_STYLE_WARNING, "未找到图书。");
        else {
            book_print_profile_table(result, "图书信息如下", 0);
        }
        common_wait_for_continue(NULL);
        break;
    }
    case 5: {
        int count = list_books(1);
        common_style_println(COMMON_STYLE_HINT, "共%d本图书。", count);
        common_wait_for_continue(NULL);
        break;
    }
    case 6: {
        printf("请输入搜索关键字（可输入多个词，用空格分隔；直接回车可取消）：\n");
        if (input_string_ex("关键字: ", keyword, sizeof(keyword), 1, "读取输入失败，请重试。") <= 0
            || keyword[0] == '\0') {
            common_style_println(COMMON_STYLE_HINT, "取消关键字搜索。");
            common_wait_for_continue(NULL);
            break;
        }
        (void)search_book_by_keyword(keyword, 1);
        common_wait_for_continue(NULL);
        break;
    }
    default:
        common_style_println(COMMON_STYLE_WARNING, "输入错误，请重新输入。");
        common_wait_for_continue(NULL);
        break;
    }
}

/*************************************************
  Function:       book_menu
  Description:   管理员图书 CRUD、检索与列表；无管理员权限时返回 ERR_PERMISSION。
  Return:        循环内多为 ERR_OK；无权为 ERR_PERMISSION
*************************************************/
int book_menu(void)
{
    Account *user = account_get_current_user();
    if (check_account_status(user, 1) != ERR_OK) {
        common_print_warning("您没有权限访问此功能,请使用管理员账户登录");
        common_wait_for_continue(NULL);
        return ERR_PERMISSION;
    }
    while (1) {
        int choice;
        common_print_title("图书资源管理");
        common_print_menu_item(1, "增加图书");
        common_print_menu_item(2, "修改图书");
        common_print_menu_item(3, "删除图书");
        common_print_menu_item(4, "查找图书");
        common_print_menu_item(5, "列出图书");
        common_print_menu_item(6, "关键字搜索图书");
        common_print_menu_exit("退出图书管理");
        common_print_menu_end();
        common_print_menu_tip("馆藏与编目维护；删除前请确认无外借。查找单本可看到完整馆藏数字。[0]=退出");
        choice = input_int("请选择你要进行的操作（0-6）：", 0, 6, "输入错误，请输入0-6。");
        if (choice == 0) {
            common_style_println(COMMON_STYLE_HINT, "退出图书资源管理。");
            return ERR_OK;
        }
        book_admin_handle_choice(choice);
    }
}