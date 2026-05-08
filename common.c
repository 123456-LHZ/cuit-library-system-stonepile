#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include "common.h"
#include "account.h"
#include <limits.h>
#include <ctype.h>
#include <math.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

/* 由 common_init_console_style() 设置：为 0 时各 common_color_* 返回空串（老式控制台等无 ANSI 时避免乱码）。 */
static int g_common_ansi_ok;
void common_init_console_style(void)
{
    /*判断Windows系统是否支持ANSI颜色*/
#ifdef _WIN32
    HANDLE h;//设置一个接受标准输出句柄的变量
    DWORD mode;//设置一个接受模式标志的变量
    if (getenv("NO_COLOR") != NULL) {
        g_common_ansi_ok = 0;//检查环境变量中是否设置了NO_COLOR，如果设置了，则直接返回
        return;
    }
    h = GetStdHandle(STD_OUTPUT_HANDLE);//获取标准输出句柄
    if (h == INVALID_HANDLE_VALUE || h == NULL) {
        g_common_ansi_ok = 0;//如果获取标准输出句柄失败，则直接返回
        return;
    }
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
    /*
     * 传统 Win32 控制台：开启 VT 后使用原生 ANSI；开启失败则关闭颜色（避免老式 conhost 乱码）。
     * 若 GetConsoleMode 失败（常见于 IDE 集成终端、管道、伪终端），stdout 往往仍由上层解释转义序列，
     * 此时在未重定向到磁盘的前提下仍启用 ANSI，以恢复配色。
     */
    if (!GetConsoleMode(h, &mode)) //检查是否成功获取模式标志
    {
        DWORD ft = GetFileType(h);//获取文件类型
        g_common_ansi_ok = (ft != FILE_TYPE_DISK);//如果文件类型不是磁盘，则直接返回
        return;
    }
    if (SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING)) //设置模式标志
    {
        g_common_ansi_ok = 1;//如果设置成功，则直接返回
    } else {
        g_common_ansi_ok = 0;//如果设置失败，则直接返回
    }
#else
    const char *term = getenv("TERM");

    if (getenv("NO_COLOR") != NULL) {
        g_common_ansi_ok = 0;
        return;
    }
    if (term != NULL && strcmp(term, "dumb") == 0) {
        g_common_ansi_ok = 0;
        return;
    }
    if (!isatty(fileno(stdout))) {
        g_common_ansi_ok = 0;
        return;
    }
    g_common_ansi_ok = 1;
#endif
}
/* 安全的 strnlen 替代实现，最多检查 maxlen 个字符。 */
size_t my_strnlen(const char *s, size_t maxlen)
{
    size_t len = 0;//设置一个接受字符串长度的变量
    if (s == NULL) return 0;
    while (len < maxlen && s[len] != '\0') {
        len++;
    }
    return len;
}
/* 去除字符串两端的空格 */
void common_trim_inplace(char *s)
{
    char *start;//设置一个接受字符串起始位置的变量
    char *end;//设置一个接受字符串结束位置的变量
    size_t len;//设置一个接受字符串长度的变量
    if (s == NULL) {//如果字符串为空，则直接返回
        return;
    }
    start = s;
    /*找到第一个非空格字符*/
    while (*start != '\0' && isspace((unsigned char)*start)) {
        start++;
    }
    if (*start == '\0') {
        s[0] = '\0';//如果字符串起始位置为空，则将字符串起始位置设置为'\0'
        return;
    }
    end = start + strlen(start);//计算字符串结束位置
    /*排除字符串末尾的空格*/
    while (end > start && isspace((unsigned char)end[-1])) {
        end--;
    }
    len = (size_t)(end - start);
    if (start != s) {//如果字符串起始位置不为空，则将字符串起始位置设置为'\0'
        memmove(s, start, len + 1u);
    } else {
        s[len] = '\0';
    }
}
/* 比较两个字符串（包含大小写不敏感），去除两端的空格 */
int common_str_equal_trimmed(const char *a, const char *b)
{
    char bufa[512];//设置一个接受字符串a的变量
    char bufb[512];//设置一个接受字符串b的变量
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
/*以下都是设置颜色的函数*/
/*重置颜色（白色）*/
const char *common_color_reset(void)
{
    return g_common_ansi_ok ? "\033[0m" : "";
}
/*标题颜色（蓝色）*/
const char *common_color_title(void)
{
    return g_common_ansi_ok ? "\033[1;36m" : "";
}
/*成功颜色（绿色）*/
const char *common_color_success(void)
{
    return g_common_ansi_ok ? "\033[1;32m" : "";
}
/*警告颜色（黄色）*/
const char *common_color_warning(void)
{
    return g_common_ansi_ok ? "\033[1;33m" : "";
}
/*错误颜色（红色）*/
const char *common_color_error(void)
{
    return g_common_ansi_ok ? "\033[1;31m" : "";
}
/*提示颜色（灰色）*/
const char *common_color_hint(void)
{
    return g_common_ansi_ok ? "\033[0;90m" : "";
}
/*打印菜单边框*/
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
    /*打印菜单界面的标题*/
void common_print_title(const char *title)
{
    const int width = 70;
    if (title == NULL) {//如果标题为空，则将标题设置为空字符串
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
/*打印菜单界面的分隔符*/
void common_print_menu_separator(void)
{
    common_print_menu_border("╠", "╣");
}
/*打印菜单的选项*/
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
/*打印菜单的退出选项*/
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
/*打印菜单的结束符*/
void common_print_menu_end(void)
{
    common_print_menu_border("╚", "╝");
}
/*打印成功的信息*/
void common_print_success(const char *message)
{
    if (message != NULL) {
        printf("%s%s%s\n", common_color_success(), message, common_color_reset());
    }
}
/*打印警告的信息*/
void common_print_warning(const char *message)
{
    if (message != NULL) {
        printf("%s%s%s\n", common_color_warning(), message, common_color_reset());
    }
}
/*打印错误的信息*/
void common_print_error(const char *message)
{
    if (message != NULL) {
        printf("%s%s%s\n", common_color_error(), message, common_color_reset());
    }
}
/*打印菜单的提示信息*/
void common_print_menu_tip(const char *message)
{
    if (message != NULL && message[0] != '\0') {
        printf("\n%s▸ %s%s\n", common_color_hint(), message, common_color_reset());
    }
}
/*打印提示的信息*/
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
                continue;
            }
            common_print_warning("输入长度超过本字段上限，已截断保存；本行后续字符已从输入流丢弃，如需完整内容请缩短后重试。");//输出警告信息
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
    const char *err = (error_msg != NULL) ? error_msg : "输入无效，请输入一个有效的整数。";//设置基础的输入非法时的输出的提示错误信息  
    while(1) {
        if (input_string_ex(prompt, line, sizeof(line), 0, err) <= 0)
            return 0;
        char *endptr = NULL;
        errno = 0;
        long tmp = strtol(line, &endptr, 10);
        /*如果输入的数字超出了long的范围，则输出错误信息*/
        if (errno == ERANGE) {
            common_print_warning(err);
            continue;
        }
        /*把只含非数字的字符串和空串都视为非法输入*/
        if (endptr == line) {
            common_print_warning(err);
            continue;
        }
        /*把输入的数字中的空格给去掉*/
        while (*endptr != '\0' && isspace((unsigned char)*endptr))
            endptr++;
        /*如果输入的数字中还有非数字的字符，则输出错误信息*/
        if (*endptr != '\0') {
            common_print_warning(err);
            continue;
        }
        /*如果输入的数字超出了int的范围，则输出错误信息*/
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
    /*循环输入，直到输入的数字符合要求为止*/
    while (1) {
        
        /*如果输入的数字超出了double的范围，则输出错误信息*/
        if (input_string_ex(prompt, line, sizeof(line), 0, err) <= 0)
            return 0.0;
        /*把输入的数字中的空格给去掉*/
        char *endptr = NULL;
        errno = 0;
        double tmp = strtod(line, &endptr);
        /*如果输入的数字超出了double的范围，则输出错误信息*/
        if (errno == ERANGE || !isfinite(tmp)) {
            common_print_warning(err);
            continue;
        }
        /*把只含非数字的字符串和空串都视为非法输入*/
        if (endptr == line) {
            common_print_warning(err);
            continue;
        }
        /*把输入的数字中的空格给去掉*/
        while (*endptr != '\0' && isspace((unsigned char)*endptr))
            endptr++;
        /*如果输入的数字中还有非数字的字符，则输出错误信息*/
        if (*endptr != '\0') {
            common_print_warning(err);
            continue;
        }
        /*如果输入的数字超出了double的范围，则输出错误信息*/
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
/* UTF-8 当前字符占用的字节数（1～4），供按码点遍历等复用 */
int common_utf8_char_bytes(unsigned char c)
{
    if (c < 0x80) return 1;
    if ((c & 0xE0) == 0xC0) return 2;
    if ((c & 0xF0) == 0xE0) return 3;
    if ((c & 0xF8) == 0xF0) return 4;
    return 1;
}
/* 获取UTF-8字符的宽度 */
static int common_utf8_char_width(unsigned char c)
{
    return (c < 0x80) ? 1 : 2;
}
/*处理所有字符的宽度（包括处理特殊字符（En Dash（短横线）和Em Dash（长横线）的宽度））*/
static int common_utf8_glyph_display_width(const char *p, int bytes)
{
    unsigned char a;
    if (p == NULL || bytes <= 0) {
        return 0;
    }
    a = (unsigned char)p[0];
    if (bytes == 3 && a == 0xE2 && (unsigned char)p[1] == 0x80) {
        unsigned char c = (unsigned char)p[2];
        if (c == 0x93 || c == 0x94) {
            return 1;
        }
    }
    return common_utf8_char_width(a);
}
/* 获取UTF-8字符串的宽度 */
int common_display_width(const char *str)
{
    int width = 0;
    if (str == NULL) {
        return 0;
    }
    while (*str != '\0') {
        unsigned char c = (unsigned char)*str;
        int bytes = common_utf8_char_bytes(c);
        width += common_utf8_glyph_display_width(str, bytes);
        str += bytes;
    }
    return width;
}
/* 更新表格的宽度 */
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
/* 更新内容为整数的表格的宽度 */
void common_update_table_width_int(int *width, int value)
{
    char text[32];
    snprintf(text, sizeof(text), "%d", value);
    common_update_table_width(width, text);
}
/* 更新内容为浮点数的表格的宽度 */
void common_update_table_width_double(int *width, double value)
{
    char text[48];
    snprintf(text, sizeof(text), "%.2f", value);
    common_update_table_width(width, text);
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
/*打印表格的边框*/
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
        for (k = 0; k < widths[i] + 2; k++) {//打印边框
            printf("─");
        }
        printf("%s", (i == count - 1) ? right : middle);//判断是否是最后一行，如果是最后一行，则打印右边的边框，否则打印中间的边框
    }
    printf("\n");
}
/*打印表格的单元格*/
void common_table_cell(const char *text, int width)
{
    printf(" ");
    common_print_field(text, width);
    printf(" │");
}
/*打印表格的整数单元格*/
void common_table_cell_int(int value, int width)
{
    char text[32];
    snprintf(text, sizeof(text), "%d", value);
    printf(" ");
    common_print_field(text, width);
    printf(" │");
}
/*打印表格的浮点数单元格*/
void common_table_cell_double(double value, int width)
{
    char text[48];
    snprintf(text, sizeof(text), "%.2f", value);
    printf(" ");
    common_print_field(text, width);
    printf(" │");
}
/*打印借阅 availability 字段*/
void common_print_borrow_availability_field(int available_copies, int width)
{
    const char *plain = (available_copies > 0) ? "可借阅" : "暂无可借";//判断是否可借阅，如果可借阅，则打印可借阅，否则打印暂无可借
    const char *clr = (available_copies > 0) ? common_color_success() : common_color_error();//判断是否可借阅，如果可借阅，则打印绿色，否则打印红色
    int used;
    /*如果宽度小于0，则直接返回*/
    if (width <= 0) {
        return;
    }
    printf("%s%s%s", clr, plain, common_color_reset());
    used = common_display_width(plain);
    while (used < width) {//如果字段的长度小于宽度，则打印空格
        putchar(' ');//把控制台字符设置为空格
        used++;//计算字段的长度
    }
}
/*打印字段*/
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
        int char_width = common_utf8_glyph_display_width(p, bytes);
        if (c < 0x20 || c == 0x7F) {
            putchar(' ');//把控制台字符设置为空格
        } else {
            printf("%.*s", bytes, p);//通过字节数来精确打印字符
        }
        used += char_width;//计算字段的长度
        p += bytes;//移动到下一个字符
    }
    /*如果字段的长度小于宽度，则打印空格*/
    while (used < width) {
        putchar(' ');
        used++;
    }
}

/* ---------- 多步终端字符串录入（原 input_steps.c） ---------- */

int common_input_multi_string_steps(
    const char *hint_once,
    int step_count,
    const char *nonempty_err_msg,
    common_multi_string_prompt_fn prompt_fn,
    common_multi_string_apply_fn apply_fn,
    void *userdata)
{
    char buffer[512];
    int step = 0;
    const char *err = (nonempty_err_msg != NULL) ? nonempty_err_msg : "输入不能为空，请重新输入。";

    if (step_count <= 0 || prompt_fn == NULL || apply_fn == NULL) {
        return 0;
    }
    if (hint_once != NULL) {
        printf("%s", hint_once);
    }
    while (step < step_count) {
        const char *prompt = prompt_fn(step);
        if (prompt == NULL) {
            return 0;
        }
        if (input_string_ex(prompt, buffer, sizeof(buffer), step == 0, err) <= 0) {
            return 0;
        }
        if (strcmp(buffer, "/b") == 0) {
            if (step == 0) {
                printf("已经是第一项，无法再返回。\n");
            } else {
                step--;
            }
            continue;
        }
        if (step == 0 && buffer[0] == '\0') {
            return 0;
        }
        if (!apply_fn(step, buffer, userdata)) {
            continue;
        }
        step++;
    }
    return 1;
}

/* ---------- DJB2 哈希与侵入式双链 / 哈希桶（原 list_utils.c） ---------- */

unsigned hash_string_djb2(const char *s)
{
    unsigned h = 5381u;
    int c;

    if (s == NULL) {
        return 0u;
    }
    while ((c = (unsigned char)*s++) != '\0') {
        h = ((h << 5) + h) + (unsigned)c;
    }
    return h;
}

int hash_bucket_index(const char *s, int bucket_count)
{
    if (bucket_count <= 0) {
        return 0;
    }
    return (int)(hash_string_djb2(s) % (unsigned)bucket_count);
}

int common_dlist_push_front(void **head, void *node, size_t prev_offset, size_t next_offset)
{
    if (head == NULL || node == NULL || prev_offset == next_offset) {
        return 0;
    }
    unsigned char *node_base = (unsigned char *)node;
    void **node_prev = (void **)(node_base + prev_offset);
    void **node_next = (void **)(node_base + next_offset);
    *node_prev = NULL;
    *node_next = *head;
    if (*head != NULL) {
        unsigned char *head_base = (unsigned char *)(*head);
        void **head_prev = (void **)(head_base + prev_offset);
        *head_prev = node;
    }
    *head = node;
    return 1;
}

int common_hash_push_front(
    void **buckets,
    int bucket_count,
    const char *key,
    void *node,
    size_t prev_offset,
    size_t next_offset)
{
    if (buckets == NULL || bucket_count <= 0 || key == NULL || node == NULL || prev_offset == next_offset) {
        return 0;
    }
    int index = hash_bucket_index(key, bucket_count);
    return common_dlist_push_front((void **)&buckets[index], node, prev_offset, next_offset);
}

int common_slist_remove_node(void **phead, void *target, size_t prev_offset, size_t next_offset)
{
    if (phead == NULL || target == NULL) {
        return 0;
    }
    if (next_offset == prev_offset) {
        return 0;
    }
    unsigned char *target_base = (unsigned char *)target;
    void **target_next = (void **)(target_base + next_offset);
    void **target_prev = (void **)(target_base + prev_offset);
    if (*target_prev != NULL) {
        unsigned char *prev_base = (unsigned char *)(*target_prev);
        void **prev_next = (void **)(prev_base + next_offset);
        *prev_next = *target_next;
    } else {
        *phead = *target_next;
    }
    if (*target_next != NULL) {
        unsigned char *next_base = (unsigned char *)(*target_next);
        void **next_prev = (void **)(next_base + prev_offset);
        *next_prev = *target_prev;
    }
    *target_prev = NULL;
    *target_next = NULL;
    return 1;
}

void *common_hash_find_node(
    void **buckets,
    int bucket_count,
    const char *key,
    size_t next_offset,
    int (*match)(const void *node, const void *key))
{
    if (buckets == NULL || bucket_count <= 0 || key == NULL || match == NULL) {
        return NULL;
    }
    int index = hash_bucket_index(key, bucket_count);
    void *cur = buckets[index];
    while (cur != NULL) {
        if (match(cur, key)) {
            return cur;
        }
        cur = *(void **)((unsigned char *)cur + next_offset);
    }
    return NULL;
}

int common_remove_node_with_hash(
    void **list_head,
    void **buckets,
    int bucket_count,
    const char *key,
    void *target,
    size_t list_prev_offset,
    size_t list_next_offset,
    size_t hash_prev_offset,
    size_t hash_next_offset)
{
    if (list_head == NULL || buckets == NULL || bucket_count <= 0 || key == NULL || target == NULL) {
        return 0;
    }
    int index = hash_bucket_index(key, bucket_count);
    if (common_slist_remove_node((void **)&buckets[index], target, hash_prev_offset, hash_next_offset) == 0) {
        return 0;
    }
    if (common_slist_remove_node(list_head, target, list_prev_offset, list_next_offset) == 0) {
        return 0;
    }
    return 1;
}