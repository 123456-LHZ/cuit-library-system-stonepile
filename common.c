#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include "common.h"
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
/* 判断字符串中是否含有数字 */
static int line_has_digit(const char *s)
{
    if (s == NULL)
        return 0;
    for (; *s != '\0'; s++) {
        if (isdigit((unsigned char)*s))
            return 1;
    }
    return 0;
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

void common_print_title(const char *title)
{
    const int width = 46;
    if (title == NULL) {
        title = "";
    }
    printf("\n%s╔════════════════════════════════════════════════╗%s\n", common_color_title(), common_color_reset());
    printf("%s║%s  ", common_color_title(), common_color_reset());
    common_print_field(title, width);
    printf("  %s║%s\n", common_color_title(), common_color_reset());
    printf("%s╠════════════════════════════════════════════════╣%s\n", common_color_title(), common_color_reset());
}

void common_print_menu_item(int number, const char *text)
{
    const int width = 42;
    char item[96];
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
    const int width = 42;
    char item[96];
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
    printf("%s╚════════════════════════════════════════════════╝%s\n", common_color_title(), common_color_reset());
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
        // 如果未包含换行符，说明输入被截断，清空剩余缓冲区
        if (!has_newline)
        {
            int c;
            while ((c = getchar()) != '\n' && c != EOF);
        }
        if (!allow_empty && strlen(buffer) == 0)//如果输入的字符串为空，则输出错误信息
        {
            printf("%s\n", err);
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

        if (!line_has_digit(line)) {
            //不含任何数字：不会当作 0 通过，只提示后重新读一行
            printf("请输入整数（不能只含符号、字母或标点）。\n");
            continue;
        }

        char *endptr = NULL;
        errno = 0;
        long tmp = strtol(line, &endptr, 10);

        if (errno == ERANGE) {
            printf("%s\n", err);
            continue;
        }

        while (*endptr != '\0' && isspace((unsigned char)*endptr))
            endptr++;

        if (endptr == line || *endptr != '\0') {
            printf("%s\n", err);
            continue;
        }

        if (tmp < (long)min || tmp > (long)max || tmp < (long)INT_MIN || tmp > (long)INT_MAX) {
            printf("%s\n", err);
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

        if (!line_has_digit(line)) {
            printf("请输入数字（不能只含符号、字母或标点）。\n");
            continue;
        }

        char *endptr = NULL;
        errno = 0;
        double tmp = strtod(line, &endptr);

        if (errno == ERANGE || !isfinite(tmp)) {
            printf("%s\n", err);
            continue;
        }

        while (*endptr != '\0' && isspace((unsigned char)*endptr))
            endptr++;

        if (endptr == line || *endptr != '\0') {
            printf("%s\n", err);
            continue;
        }

        if (tmp < min || tmp > max) {
            printf("%s\n", err);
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
    return 0;
}
/* 输出提示并等待用户回车，用于菜单返回前暂停。 */
void common_wait_for_continue(const char *prompt)
{
    char line[16];
    const char *msg = (prompt != NULL && prompt[0] != '\0')
        ? prompt
        : "即将返回菜单，输入任意键继续...";
    (void)input_string_ex(msg, line, sizeof(line), 1, NULL);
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

void common_print_field(const char *str, int width)
{
    int used = 0;
    int limit;
    const char *p;
    int total_width;

    if (width <= 0) {
        return;
    }
    if (str == NULL) {
        str = "";
    }

    total_width = common_display_width(str);
    limit = (total_width > width && width > 3) ? width - 3 : width;
    p = str;
    while (*p != '\0' && used < limit) {
        unsigned char c = (unsigned char)*p;
        int bytes = common_utf8_char_bytes(c);
        int char_width = common_utf8_char_width(c);
        if (used + char_width > limit) {
            break;
        }
        if (c < 0x20 || c == 0x7F) {
            putchar(' ');
        } else {
            printf("%.*s", bytes, p);
        }
        used += char_width;
        p += bytes;
    }

    if (total_width > width && width > 3) {
        printf("...");
        used += 3;
    }

    while (used < width) {
        putchar(' ');
        used++;
    }
}

