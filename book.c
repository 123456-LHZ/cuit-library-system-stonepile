
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include "data.h"
#include "book.h"
#include "globals.h"
#include "common.h"
#include "input_steps.h"
#include "list_utils.h"
#include "errcodes.h"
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
        if (len >= 2) {
            char token[100];
            if (len >= sizeof(token))
                len = sizeof(token) - 1;
            memcpy(token, p, len);
            token[len] = '\0';

            total_score += count_occurrences(book->title, token) * weight_title;
            total_score += count_occurrences(book->author, token) * weight_author;
            total_score += count_occurrences(book->publisher, token) * weight_publisher;
            total_score += count_occurrences(cat_name, token) * weight_category;
            total_score += count_occurrences(book->isbn, token) * weight_isbn;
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
            printf("分类请输入 1-7 之间的整数。\n");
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
            printf("数量必须为正整数，请重新输入。\n");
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
        printf("检测到ISBN相同但图书信息不同，是否覆盖信息？(y/n): \n");
        printf("旧的图书信息是：%s %s %s [%s]\n", exist->title, exist->author, exist->publisher,
               book_category_name(exist->category));
        printf("新的图书信息是：%s %s %s [%s]\n", new_book->title, new_book->author, new_book->publisher,
               book_category_name(new_book->category));
        int confirm = common_confirm_yes_no("是否覆盖信息？(y/n)\n（输入1覆盖信息并累加库存，输入2不覆盖信息但添加数量，其他输入不覆盖信息且不添加数量）: ");
        if (confirm == 1) {
            snprintf(exist->title,sizeof(exist->title),"%s",new_book->title);
            snprintf(exist->author,sizeof(exist->author),"%s",new_book->author);
            snprintf(exist->publisher,sizeof(exist->publisher),"%s",new_book->publisher);
            exist->category = new_book->category;
            exist->total += new_book->total;
            return ERR_OK;
        }else if(confirm == 2){
            printf("图书信息保留旧信息，新图书信息未添加，添加图书的数量为%d\n",new_book->total);
            exist->total += new_book->total;
            return ERR_OK;
        }else{
            printf("图书信息保留旧信息，图书数量未添加\n");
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
/* 修改图书信息 */
int update_book(const char *isbn){
    if (isbn == NULL) return ERR_PARAM;
    Book *target = find_book_by_isbn(isbn);
    if (target == NULL) return ERR_NOT_FOUND;

    printf("当前图书信息：\n");
    printf("ISBN: %s\n", target->isbn);
    printf("书名: %s\n", target->title);
    printf("作者: %s\n", target->author);
    printf("出版社: %s\n", target->publisher);
    printf("分类: %s\n", book_category_name(target->category));
    while (1) {
        int result = input_int(
            "请选择要修改的字段（不修改请输入0）\n1.书名\n2.作者\n3.出版社\n4.分类\n0.退出: ",
            0, 4, "请输入0-4之间的整数。"
        );
        switch (result) {
            case 1: {
                char new_title[sizeof(target->title)];
                if (input_string_ex("请输入新的书名（直接回车可取消）: ", new_title, sizeof(new_title), 1, "读取输入失败。") <= 0
                    || new_title[0] == '\0') {
                    printf("取消修改书名。\n");
                    break;
                }
                snprintf(target->title, sizeof(target->title), "%s", new_title);
                printf("书名已更新为：%s\n", target->title);
                break;
            }
            case 2: {
                char new_author[sizeof(target->author)];
                if (input_string_ex("请输入新的作者（直接回车可取消）: ", new_author, sizeof(new_author), 1, "读取输入失败。") <= 0
                    || new_author[0] == '\0') {
                    printf("取消修改作者。\n");
                    break;
                }
                snprintf(target->author, sizeof(target->author), "%s", new_author);
                printf("作者已更新为：%s\n", target->author);
                break;
            }
            case 3: {
                char new_publisher[sizeof(target->publisher)];
                if (input_string_ex("请输入新的出版社（直接回车可取消）: ", new_publisher, sizeof(new_publisher), 1, "读取输入失败。") <= 0
                    || new_publisher[0] == '\0') {
                    printf("取消修改出版社。\n");
                    break;
                }
                snprintf(target->publisher, sizeof(target->publisher), "%s", new_publisher);
                printf("出版社已更新为：%s\n", target->publisher);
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
                    printf("取消修改分类。\n");
                    break;
                }
                c = strtol(category_text, &endptr, 10);
                while (endptr != NULL && (*endptr == ' ' || *endptr == '\t')) {
                    endptr++;
                }
                if (endptr == category_text || (endptr != NULL && *endptr != '\0')
                    || c < (int)BOOK_CAT_LITERATURE || c > (int)BOOK_CAT_OTHER) {
                    printf("请输入1-7之间的整数。\n");
                    return ERR_INVALID_BOOK;
                }
                target->category = (BookCategory)c;
                printf("分类已更新为：%s\n", book_category_name(target->category));
                break;
            }
            case 0:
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

    /* 显示图书完整信息让用户确认 */
    printf("\n=== 确认删除以下图书 ===\n");
    printf("ISBN: %s\n", target->isbn);
    printf("书名: %s\n", target->title);
    printf("作者: %s\n", target->author);
    printf("出版社: %s\n", target->publisher);
    printf("分类: %s\n", book_category_name(target->category));
    printf("库存: %d\n", target->total);
    printf("借出: %d\n", target->borrowed);
    printf("借出次数: %d\n", target->borrow_count);
    printf("========================\n");
    int confirm = common_confirm_yes_no("确定要删除这本书吗？(y/n): ");
    if (confirm != 1) {
        printf("已取消删除。\n");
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
    printf("图书删除成功。\n");
    return ERR_OK;
}//删除图书
/* 按关键字搜索图书 */
int search_book_by_keyword(const char *keyword, int admin_table){
    if(keyword==NULL || keyword[0]=='\0' || strspn(keyword, " \t\r\n") == strlen(keyword)) {
        printf("关键字不能为空。\n");
        return ERR_PARAM;
    }
    if(book_count==0){
        printf("暂无图书。\n");
        return ERR_NOT_FOUND;
    }
    BookScore *book_scores = (BookScore*)malloc(book_count*sizeof(BookScore));
    if (book_scores == NULL) {
        printf("内存不足，无法完成搜索。\n");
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
        printf("未找到匹配的图书。\n");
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
            common_update_table_width(&widths[1], b->isbn);
            common_update_table_width(&widths[2], b->title);
            common_update_table_width(&widths[3], b->author);
            common_update_table_width(&widths[4], b->publisher);
            common_update_table_width(&widths[5], book_category_name(b->category));
            common_update_table_width_int(&widths[6], b->total);
            common_update_table_width_int(&widths[7], b->borrowed);
            common_update_table_width_int(&widths[8], b->borrow_count);
        } else {
            common_update_table_width(&widths[0], b->isbn);
            common_update_table_width(&widths[1], b->title);
            common_update_table_width(&widths[2], b->author);
            common_update_table_width(&widths[3], b->publisher);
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
            snprintf(rankbuf, sizeof(rankbuf), "%d", i + 1);
            snprintf(buf6, sizeof(buf6), "%d", b->total);
            snprintf(buf7, sizeof(buf7), "%d", b->borrowed);
            snprintf(buf8, sizeof(buf8), "%d", b->borrow_count);
            row[0] = rankbuf;
            row[1] = b->isbn;
            row[2] = b->title;
            row[3] = b->author;
            row[4] = b->publisher;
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
            common_print_field(b->isbn, widths[0]);
            printf(" │");
            printf(" ");
            common_print_field(b->title, widths[1]);
            printf(" │");
            printf(" ");
            common_print_field(b->author, widths[2]);
            printf(" │");
            printf(" ");
            common_print_field(b->publisher, widths[3]);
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
        printf("共 %d 本图书\n", index);
    else {
        printf("共 %d 本图书。\n", index);
        printf("图例：%s可借阅%s = 当前在馆尚有可借册；%s暂无可借%s = 当前无在馆可借。\n",
               common_color_success(), common_color_reset(),
               common_color_error(), common_color_reset());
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
            printf("取消增加图书。\n");
            common_wait_for_continue(NULL);
            break;
        }
        int result = add_book(&new_book);
        if (result == ERR_OK)
            common_print_success("增加图书成功。");
        else
            printf("%s增加图书失败（错误码 %d）。%s\n", common_color_error(), result, common_color_reset());
        common_wait_for_continue(NULL);
        break;
    }
    case 2: {
        printf("请输入要修改的图书的ISBN（直接回车可取消操作）：\n");
        if (input_string_ex("ISBN: ", isbn, sizeof(isbn), 1, "读取输入失败，请重试。") <= 0
            || isbn[0] == '\0') {
            printf("取消修改图书。\n");
            common_wait_for_continue(NULL);
            break;
        }
        int result = update_book(isbn);
        if (result == ERR_OK)
            common_print_success("修改图书成功。");
        else
            printf("%s修改图书失败（错误码 %d）。%s\n", common_color_error(), result, common_color_reset());
        common_wait_for_continue(NULL);
        break;
    }
    case 3: {
        printf("请输入要删除的图书的ISBN（书号）（直接回车可取消操作）：\n");
        if (input_string_ex("ISBN（书号）: ", isbn, sizeof(isbn), 1, "ISBN不能为空。") <= 0 || isbn[0] == '\0') {
            printf("取消删除图书。\n");
            common_wait_for_continue(NULL);
            break;
        }
        int result = delete_book(isbn);
        if (result == ERR_OK)
            common_print_success("删除图书成功。");
        else if (result == ERR_BORROWED)
            common_print_warning("该图书有借出记录，无法删除。");
        else if (result == ERR_NOT_FOUND)
            common_print_warning("未找到该ISBN的图书。");
        else
            printf("%s删除图书失败（错误码 %d）。%s\n", common_color_error(), result, common_color_reset());
        common_wait_for_continue(NULL);
        break;
    }
    case 4: {
        printf("请输入要查找的图书的ISBN（直接回车可取消操作）：\n");
        if (input_string_ex("ISBN: ", isbn, sizeof(isbn), 1, "读取输入失败，请重试。") <= 0
            || isbn[0] == '\0') {
            printf("取消查找图书。\n");
            common_wait_for_continue(NULL);
            break;
        }
        Book *result = find_book_by_isbn(isbn);
        if (result == NULL)
            printf("未找到图书。\n");
        else {
            printf("图书信息如下：\n");
            printf("ISBN: %s\n", result->isbn);
            printf("书名: %s\n", result->title);
            printf("作者: %s\n", result->author);
            printf("出版社: %s\n", result->publisher);
            printf("分类: %s\n", book_category_name(result->category));
            printf("库存: %d\n", result->total);
            printf("借出: %d\n", result->borrowed);
            printf("借出次数: %d\n", result->borrow_count);
        }
        common_wait_for_continue(NULL);
        break;
    }
    case 5: {
        int count = list_books(1);
        printf("共%d本图书。\n", count);
        common_wait_for_continue(NULL);
        break;
    }
    case 6: {
        printf("请输入搜索关键字（可输入多个词，用空格分隔；直接回车可取消）：\n");
        if (input_string_ex("关键字: ", keyword, sizeof(keyword), 1, "读取输入失败，请重试。") <= 0
            || keyword[0] == '\0') {
            printf("取消关键字搜索。\n");
            common_wait_for_continue(NULL);
            break;
        }
        (void)search_book_by_keyword(keyword, 1);
        common_wait_for_continue(NULL);
        break;
    }
    default:
        printf("输入错误，请重新输入。\n");
        common_wait_for_continue(NULL);
        break;
    }
}

/* 图书管理菜单 */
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
            printf("退出图书资源管理。\n");
            return ERR_OK;
        }
        book_admin_handle_choice(choice);
    }
}
