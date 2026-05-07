#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include "common.h"
#include "account.h"
#include <limits.h>
#include <ctype.h>
#include <math.h>
/* 安全的 strnlen 替代实现，最多检查 maxlen 个字符。 */
size_t my_strnlen(const char *s, size_t maxlen)
{
    size_t len = 0;
    if (s == NULL) return 0;
    while (len < maxlen && s[len] != '\0') {
        len++;
    }
    return len;
}

void common_trim_inplace(char *s)
{
    char *start;
    char *end;
    size_t len;

    if (s == NULL) {
        return;
    }
    start = s;
    while (*start != '\0' && isspace((unsigned char)*start)) {
        start++;
    }
    if (*start == '\0') {
        s[0] = '\0';
        return;
    }
    end = start + strlen(start);
    while (end > start && isspace((unsigned char)end[-1])) {
        end--;
    }
    len = (size_t)(end - start);
    if (start != s) {
        memmove(s, start, len + 1u);
    } else {
        s[len] = '\0';
    }
}

int common_str_equal_trimmed(const char *a, const char *b)
{
    char bufa[512];
    char bufb[512];

    if (a == NULL) {
        a = "";
    }
    if (b == NULL) {
        b = "";
    }
    snprintf(bufa, sizeof(bufa), "%s", a);
    snprintf(bufb, sizeof(bufb), "%s", b);
    common_trim_inplace(bufa);
    common_trim_inplace(bufb);
    return strcmp(bufa, bufb) == 0;
}

const char *common_color_reset(void)
{
    return "\033[0m";
}

const char *common_color_title(void)
{
    return "\033[1;36m";
}

const char *common_color_success(void)
{
    return "\033[1;32m";
}

const char *common_color_warning(void)
{
    return "\033[1;33m";
}

const char *common_color_error(void)
{
    return "\033[1;31m";
}

const char *common_color_hint(void)
{
    return "\033[0;90m";
}

static void common_print_menu_border(const char *left, const char *right)
{
    const int width = 74;
    int i;
    printf("%s%s", common_color_title(), left);
    for (i = 0; i < width; i++) {
        printf("═");
    }
    printf("%s%s\n", right, common_color_reset());
}

void common_print_title(const char *title)
{
    const int width = 70;
    if (title == NULL) {
        title = "";
    }
    printf("\n");
    common_print_menu_border("╔", "╗");
    printf("%s║%s  ", common_color_title(), common_color_reset());
    common_print_field(title, width);
    printf("  %s║%s\n", common_color_title(), common_color_reset());
    account_print_menu_session_row();
    common_print_menu_border("╠", "╣");
}

void common_print_menu_separator(void)
{
    common_print_menu_border("╠", "╣");
}

void common_print_menu_item(int number, const char *text)
{
    const int width = 70;
    char item[160];
    if (text == NULL) {
        text = "";
    }
    snprintf(item, sizeof(item), "[%d] %s", number, text);
    printf("%s║%s  ", common_color_title(), common_color_reset());
    common_print_field(item, width);
    printf("  %s║%s\n", common_color_title(), common_color_reset());
}

void common_print_menu_exit(const char *text)
{
    const int width = 70;
    char item[160];
    if (text == NULL) {
        text = "返回";
    }
    snprintf(item, sizeof(item), "[0] %s", text);
    printf("%s║%s  %s", common_color_title(), common_color_reset(), common_color_warning());
    common_print_field(item, width);
    printf("%s  %s║%s\n", common_color_reset(), common_color_title(), common_color_reset());
}

void common_print_menu_end(void)
{
    common_print_menu_border("╚", "╝");
}

void common_print_success(const char *message)
{
    if (message != NULL) {
        printf("%s%s%s\n", common_color_success(), message, common_color_reset());
    }
}

void common_print_warning(const char *message)
{
    if (message != NULL) {
        printf("%s%s%s\n", common_color_warning(), message, common_color_reset());
    }
}

void common_print_error(const char *message)
{
    if (message != NULL) {
        printf("%s%s%s\n", common_color_error(), message, common_color_reset());
    }
}

void common_print_menu_tip(const char *message)
{
    if (message != NULL && message[0] != '\0') {
        printf("\n%s▸ %s%s\n", common_color_hint(), message, common_color_reset());
    }
}

void common_print_hint(const char *message)
{
    if (message != NULL && message[0] != '\0') {
        printf("%s▸ 提示：%s%s\n", common_color_hint(), message, common_color_reset());
    }
}

/* 从终端读取一行字符串 */
int input_string_ex(const char *prompt, //输入时的提示语句
    char *buffer,  //承接数据的变量
    int size,    //承接数据的大小
     int allow_empty,//是否允许输入空字符串（0表示不允许，1表示允许）
      const char *error_msg)//输入为无效时的输出的提示错误信息
{
    if (buffer == NULL || size <= 0)//判断承接数据的变量是否为空，承接数据的大小是否大于0
        return -1;   
    const char *err = (error_msg != NULL) ? error_msg : "输入无效，请输入一个有效的字符串。";//设置基础的输入非法时的输出的提示错误信息
    while (1)//循环输入，直到输入的字符串符合要求为止
    {
        if (prompt != NULL)//如果提示语句不为空，则输出提示语句
        {
            printf("%s", prompt);//输出提示语句
            fflush(stdout);//刷新缓冲区（作用：通过将缓冲区的数据强制溢出，将数据立即输出）
        }
        if (fgets(buffer, size, stdin) == NULL)//从标准输入流中读取一行数据，并将其存储到buffer中
        {
            return 0;//如果读取失败，则返回0
        }
        int has_newline = (strchr(buffer, '\n') != NULL);//判断buffer中是否包含换行符
        // 去除换行符
        buffer[strcspn(buffer, "\n")] = '\0';//将buffer中的换行符替换为'\0'
        /* 未读入换行说明本行超过 size-1，剩余仍在 stdin，必须读到换行或 EOF，否则影响后续 input_int 等 */
        if (!has_newline)
        {
            int c;
            while ((c = getchar()) != '\n' && c != EOF) {
                ;
            }
        }
        common_trim_inplace(buffer);
        if (!allow_empty && strlen(buffer) == 0)//如果输入的字符串为空，则输出错误信息
        {
            common_print_warning(err);
            continue;
        }
        break;
    }
    return 1;
}

/* 读取一行非空字符串 */
int input_string(const char *prompt, char *buffer, int size, const char *error_msg)
{
    return input_string_ex(prompt, buffer, size, 0, error_msg);
}

/* 读取一个范围内的整数 */
int input_int(const char *prompt, /* 输入时的提示语句 */
    int min, /* 允许的最小值 */
    int max, /* 允许的最大值 */
    const char *error_msg) 
{
    char line[128];
    const char *err = (error_msg != NULL) ? error_msg : "输入无效，请输入一个有效的整数。";

    while(1) {
        if (input_string_ex(prompt, line, sizeof(line), 0, err) <= 0)
            return 0;

        char *endptr = NULL;
        errno = 0;
        long tmp = strtol(line, &endptr, 10);

        if (errno == ERANGE) {
            common_print_warning(err);
            continue;
        }
        /* endptr == line：未进行任何转换（空串、纯字母等），与合法的数值 0 区分 */
        if (endptr == line) {
            common_print_warning(err);
            continue;
        }

        while (*endptr != '\0' && isspace((unsigned char)*endptr))
            endptr++;

        if (*endptr != '\0') {
            common_print_warning(err);
            continue;
        }

        if (tmp < (long)min || tmp > (long)max || tmp < (long)INT_MIN || tmp > (long)INT_MAX) {
            common_print_warning(err);
            continue;
        }
        return (int)tmp;
    }
}

/* 读取一个范围内的浮点数 */
double input_float(const char *prompt, double min, double max, const char *error_msg)
{
    char line[128];
    const char *err = (error_msg != NULL) ? error_msg : "输入无效，请输入一个有效的数字。";

    while (1) {
        if (input_string_ex(prompt, line, sizeof(line), 0, err) <= 0)
            return 0.0;

        char *endptr = NULL;
        errno = 0;
        double tmp = strtod(line, &endptr);

        if (errno == ERANGE || !isfinite(tmp)) {
            common_print_warning(err);
            continue;
        }

        if (endptr == line) {
            common_print_warning(err);
            continue;
        }

        while (*endptr != '\0' && isspace((unsigned char)*endptr))
            endptr++;

        if (*endptr != '\0') {
            common_print_warning(err);
            continue;
        }

        if (tmp < min || tmp > max) {
            common_print_warning(err);
            continue;
        }
        return tmp;
    }
}

/* 忽略大小写比较两个字符串是否相同 */
int equals_ignore_case_ascii(const char *a, const char *b)
{
    unsigned char ca, cb;
    if (a == NULL || b == NULL) return 0;
    while (*a != '\0' && *b != '\0') {
        ca = (unsigned char)*a;
        cb = (unsigned char)*b;
        if (tolower(ca) != tolower(cb)) return 0;
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}//判断两个字符串是否相等，忽略大小写

/* 询问是或否 */
int common_confirm_yes_no(const char *prompt)
{
    char line[32];
    if (prompt != NULL) {
        printf("%s", prompt);
        fflush(stdout);
    }
    if (input_string_ex(NULL, line, sizeof(line), 0, "输入无效，请输入 y/yes/是 或 n/no/否。") <= 0) {
        return 0;
    }
    if (strcmp(line, "1") == 0 ||
        equals_ignore_case_ascii(line, "y") ||
        equals_ignore_case_ascii(line, "yes") ||
        strcmp(line, "是") == 0) {
        return 1;
    }
    if (strcmp(line, "2") == 0 ||
        equals_ignore_case_ascii(line, "n") ||
        equals_ignore_case_ascii(line, "no") ||
        strcmp(line, "否") == 0) {
        return 2;
    }
    common_print_warning("请键入：是 / y / yes / 1，或 否 / n / no / 2。");
    return 0;
}
/* 输出提示并等待用户回车，用于菜单返回前暂停。 */
void common_wait_for_continue(const char *prompt)
{
    char line[16];
    char styled[192];
    const char *msg = (prompt != NULL && prompt[0] != '\0')
        ? prompt
        : "即将返回菜单，直接回车继续…";
    snprintf(styled, sizeof(styled), "%s%s%s", common_color_hint(), msg, common_color_reset());
    (void)input_string_ex(styled, line, sizeof(line), 1, NULL);
}

static int common_utf8_char_bytes(unsigned char c)
{
    if (c < 0x80) return 1;
    if ((c & 0xE0) == 0xC0) return 2;
    if ((c & 0xF0) == 0xE0) return 3;
    if ((c & 0xF8) == 0xF0) return 4;
    return 1;
}

static int common_utf8_char_width(unsigned char c)
{
    return (c < 0x80) ? 1 : 2;
}

int common_display_width(const char *str)
{
    int width = 0;
    if (str == NULL) {
        return 0;
    }
    while (*str != '\0') {
        unsigned char c = (unsigned char)*str;
        int bytes = common_utf8_char_bytes(c);
        width += common_utf8_char_width(c);
        str += bytes;
    }
    return width;
}

void common_update_table_width(int *width, const char *text)
{
    int display_width;
    if (width == NULL) {
        return;
    }
    display_width = common_display_width(text);
    if (display_width > *width) {
        *width = display_width;
    }
}

void common_update_table_width_int(int *width, int value)
{
    char text[32];
    snprintf(text, sizeof(text), "%d", value);
    common_update_table_width(width, text);
}

void common_update_table_width_double(int *width, double value)
{
    char text[48];
    snprintf(text, sizeof(text), "%.2f", value);
    common_update_table_width(width, text);
}

static int common_slice_display_width(const char *start, const char *end)
{
    int width = 0;
    const char *p = start;
    while (p != NULL && end != NULL && p < end && *p != '\0') {
        unsigned char c = (unsigned char)*p;
        int bytes = common_utf8_char_bytes(c);
        width += (c < 0x20 || c == 0x7F) ? 1 : common_utf8_char_width(c);
        p += bytes;
    }
    return width;
}

static const char *common_skip_wrap_spaces(const char *p)
{
    while (p != NULL && (*p == ' ' || *p == '\t')) {
        p++;
    }
    return p;
}

static void common_next_wrap_slice(const char *start, int width,
    const char **slice_end, const char **next_start)
{
    int col = 0;
    const char *p = start ? start : "";
    const char *last_space = NULL;
    const char *last_space_next = NULL;
    const char *candidate_end = p;

    if (width <= 0) {
        *slice_end = p;
        *next_start = p;
        return;
    }

    p = common_skip_wrap_spaces(p);
    start = p;
    while (*p != '\0') {
        unsigned char c0 = (unsigned char)*p;
        int bytes = common_utf8_char_bytes(c0);
        int dw = (c0 < 0x20 || c0 == 0x7F) ? 1 : common_utf8_char_width(c0);
        const char *char_end = p + bytes;

        if (col + dw > width) {
            if (last_space != NULL && last_space > start) {
                *slice_end = last_space;
                *next_start = common_skip_wrap_spaces(last_space_next);
            } else {
                *slice_end = candidate_end;
                *next_start = p;
            }
            return;
        }

        if (c0 == ' ' || c0 == '\t') {
            last_space = p;
            last_space_next = char_end;
        }
        col += dw;
        candidate_end = char_end;
        p = char_end;
    }

    *slice_end = p;
    *next_start = p;
}

int common_wrapped_line_count(const char *str, int width)
{
    int lines = 0;
    const char *p = common_skip_wrap_spaces(str ? str : "");

    if (width <= 0 || *p == '\0') {
        return 1;
    }
    while (*p != '\0') {
        const char *slice_end = p;
        const char *next = p;
        common_next_wrap_slice(p, width, &slice_end, &next);
        lines++;
        if (next <= p) {
            break;
        }
        p = next;
    }
    return (lines > 0) ? lines : 1;
}

void common_print_wrapped_field_line(const char *str, int width, int line_idx)
{
    int cur_line;
    const char *p = common_skip_wrap_spaces(str ? str : "");
    const char *slice_start = p;
    const char *slice_end = p;
    int out = 0;

    if (width <= 0) {
        return;
    }
    for (cur_line = 0; cur_line <= line_idx; cur_line++) {
        const char *next = p;
        slice_start = p;
        common_next_wrap_slice(p, width, &slice_end, &next);
        if (cur_line == line_idx) {
            break;
        }
        if (*next == '\0' || next <= p) {
            slice_start = "";
            slice_end = slice_start;
            break;
        }
        p = next;
    }
    if (slice_end > slice_start) {
        printf("%.*s", (int)(slice_end - slice_start), slice_start);
        out = common_slice_display_width(slice_start, slice_end);
    }
    while (out < width) {
        putchar(' ');
        out++;
    }
}

void common_table_row_wrapped(int ncols, const char *const *texts, const int *widths)
{
    int i;

    if (ncols <= 0 || texts == NULL || widths == NULL) {
        return;
    }
    if (ncols > 24) {
        ncols = 24;
    }
    printf("│");
    for (i = 0; i < ncols; i++) {
        printf(" ");
        common_print_field(texts[i], widths[i]);
        printf(" │");
    }
    printf("\n");
}

void common_table_border(const int *widths, int count,
    const char *left, const char *middle, const char *right)
{
    int i;
    if (widths == NULL || count <= 0 || left == NULL || middle == NULL || right == NULL) {
        return;
    }
    printf("%s", left);
    for (i = 0; i < count; i++) {
        int k;
        for (k = 0; k < widths[i] + 2; k++) {
            printf("─");
        }
        printf("%s", (i == count - 1) ? right : middle);
    }
    printf("\n");
}

void common_table_cell(const char *text, int width)
{
    printf(" ");
    common_print_field(text, width);
    printf(" │");
}

void common_table_cell_int(int value, int width)
{
    char text[32];
    snprintf(text, sizeof(text), "%d", value);
    printf(" ");
    common_print_field(text, width);
    printf(" │");
}

void common_table_cell_double(double value, int width)
{
    char text[48];
    snprintf(text, sizeof(text), "%.2f", value);
    printf(" ");
    common_print_field(text, width);
    printf(" │");
}

void common_print_borrow_availability_field(int available_copies, int width)
{
    const char *plain = (available_copies > 0) ? "可借阅" : "暂无可借";
    const char *clr = (available_copies > 0) ? common_color_success() : common_color_error();
    int used;

    if (width <= 0) {
        return;
    }
    printf("%s%s%s", clr, plain, common_color_reset());
    used = common_display_width(plain);
    while (used < width) {
        putchar(' ');
        used++;
    }
}

void common_print_field(const char *str, int width)
{
    int used = 0;
    const char *p;

    if (width <= 0) {
        return;
    }
    if (str == NULL) {
        str = "";
    }

    /* 完整输出内容，不以省略号截断；若内容短于 width 则右侧补空格对齐 */
    p = str;
    while (*p != '\0') {
        unsigned char c = (unsigned char)*p;
        int bytes = common_utf8_char_bytes(c);
        int char_width = common_utf8_char_width(c);
        if (c < 0x20 || c == 0x7F) {
            putchar(' ');
        } else {
            printf("%.*s", bytes, p);
        }
        used += char_width;
        p += bytes;
    }

    while (used < width) {
        putchar(' ');
        used++;
    }
}

