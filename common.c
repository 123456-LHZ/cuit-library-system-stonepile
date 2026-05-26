/*
 * 模块：通用控制台与数据结构工具
 * 说明：见 common.h 头文件模块说明。
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include "common.h"
#include "account.h"
#include <limits.h>
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <windows.h>

/* UTF-8 下一码点；成功返回 0 且回填 *out_bytes / *cp，失败返回 -1 */
static int common_utf8_decode_cp(const char *p, int max_bytes, int *out_bytes, uint32_t *cp)
{
    unsigned char b0;
    unsigned char b1;
    unsigned char b2;
    unsigned char b3;
    uint32_t v;
    if (p == NULL || out_bytes == NULL || cp == NULL || max_bytes < 1) {
        return -1;
    }
    b0 = (unsigned char)p[0];
    if (b0 < 0x80u) {
        *cp = b0;
        *out_bytes = 1;
        return 0;
    }
    if (max_bytes >= 2 && (b0 & 0xE0u) == 0xC0u) {
        b1 = (unsigned char)p[1];
        if ((b1 & 0xC0u) != 0x80u) {
            return -1;
        }
        v = ((uint32_t)(b0 & 0x1Fu) << 6) | (uint32_t)(b1 & 0x3Fu);
        if (v < 0x80u) {
            return -1;
        }
        *cp = v;
        *out_bytes = 2;
        return 0;
    }
    if (max_bytes >= 3 && (b0 & 0xF0u) == 0xE0u) {
        b1 = (unsigned char)p[1];
        b2 = (unsigned char)p[2];
        if (((b1 | b2) & 0xC0u) != 0x80u) {
            return -1;
        }
        v = ((uint32_t)(b0 & 0x0Fu) << 12) | ((uint32_t)(b1 & 0x3Fu) << 6) | (uint32_t)(b2 & 0x3Fu);
        if (v < 0x800u || (v >= 0xD800u && v <= 0xDFFFu)) {
            return -1;
        }
        *cp = v;
        *out_bytes = 3;
        return 0;
    }
    if (max_bytes >= 4 && (b0 & 0xF8u) == 0xF0u) {
        b1 = (unsigned char)p[1];
        b2 = (unsigned char)p[2];
        b3 = (unsigned char)p[3];
        if (((b1 | b2 | b3) & 0xC0u) != 0x80u) {
            return -1;
        }
        v = ((uint32_t)(b0 & 0x07u) << 18) | ((uint32_t)(b1 & 0x3Fu) << 12)
            | ((uint32_t)(b2 & 0x3Fu) << 6) | (uint32_t)(b3 & 0x3Fu);
        if (v < 0x10000u || v > 0x10FFFFu) {
            return -1;
        }
        *cp = v;
        *out_bytes = 4;
        return 0;
    }
    return -1;
}

/* 与常见 East Asian 终端一致：中文等双宽，拉丁/间隔号「·」等单宽 */
static int common_unicode_terminal_width(uint32_t cp)
{
    if (cp <= 0x7Fu) {
        return 1;
    }
    if (cp == 0x00A0u) {
        return 1;
    }
    /* En dash / Em dash */
    if (cp == 0x2013u || cp == 0x2014u) {
        return 1;
    }
    /* 间隔号 U+00B7「·」、音界号等在西文名中常见，终端多为单宽 */
    if (cp == 0x00B7u || cp == 0x2219u || cp == 0x22C5u || cp == 0x2022u) {
        return 1;
    }
    /* CJK Ext A / Unified / Compat */
    if (cp >= 0x3400u && cp <= 0x4DBFu) {
        return 2;
    }
    if (cp >= 0x4E00u && cp <= 0x9FFFu) {
        return 2;
    }
    if (cp >= 0xF900u && cp <= 0xFAFFu) {
        return 2;
    }
    /* Hangul syllables */
    if (cp >= 0xAC00u && cp <= 0xD7AFu) {
        return 2;
    }
    /* CJK punctuation & symbols (incl. ・ U+30FB) */
    if (cp >= 0x3000u && cp <= 0x30FFu) {
        return 2;
    }
    if (cp >= 0x31F0u && cp <= 0x31FFu) {
        return 2;
    }
    /* Fullwidth forms */
    if (cp >= 0xFF01u && cp <= 0xFF60u) {
        return 2;
    }
    if (cp >= 0xFFE0u && cp <= 0xFFE6u) {
        return 2;
    }
    /* 其余 BMP 拉丁、希腊、带重音等 — 按单宽 */
    if (cp < 0x1100u) {
        return 1;
    }
    /* 其它未覆盖字符偏保守给 2（避免大幅低估） */
    return 2;
}

typedef enum {
    COMMON_IO_PLAIN,
    COMMON_IO_ANSI,
    COMMON_IO_WIN32,
} CommonIoColorMode;

/* 控制台配色通道：PLAIN 则无序列也无 Win32 属性；ANSI 可走转义序列；WIN32 用 SetConsoleTextAttribute。 */
static CommonIoColorMode g_io_color_mode;//控制台配色通道

#define COMMON_STYLE_STACK 12
static WORD g_win32_saved_attr[COMMON_STYLE_STACK];//win32保存属性
static HANDLE g_win32_stdout;//win32标准输出句柄
static unsigned g_win32_stack_depth;//win32堆栈深度
static unsigned g_ansi_style_depth;//ansi风格深度

static WORD win32_attrib_for(CommonConsoleStyle st)
{
    switch (st) {
    case COMMON_STYLE_TITLE:
        return FOREGROUND_BLUE | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
    case COMMON_STYLE_SUCCESS:
        return FOREGROUND_GREEN | FOREGROUND_INTENSITY;
    case COMMON_STYLE_WARNING:
        return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
    case COMMON_STYLE_ERROR:
        return FOREGROUND_RED | FOREGROUND_INTENSITY;
    case COMMON_STYLE_HINT:
        /* 较深灰近似：不关强度时偏暗 */
        return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
    default:
        return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
    }
}

static WORD win32_combine_fg(CONSOLE_SCREEN_BUFFER_INFO *inf, WORD new_fg_bits)
{
    const WORD fg_mask =
        (WORD)(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
    return (inf->wAttributes & (WORD)~fg_mask) | new_fg_bits;
}
/* 开始一段着色输出（必须与 common_style_end 成对）；使用 VT 转义或 Win32 控制台属性。 */
void common_style_begin(CommonConsoleStyle style)
{
    switch (g_io_color_mode) {
    case COMMON_IO_WIN32: {
        CONSOLE_SCREEN_BUFFER_INFO info;

        if (g_win32_stdout == NULL || g_win32_stdout == INVALID_HANDLE_VALUE) {
            return;
        }
        if (!GetConsoleScreenBufferInfo(g_win32_stdout, &info)) {
            return;
        }
        if (g_win32_stack_depth >= COMMON_STYLE_STACK) {
            return;
        }
        g_win32_saved_attr[g_win32_stack_depth++] = info.wAttributes;
        SetConsoleTextAttribute(g_win32_stdout, win32_combine_fg(&info, win32_attrib_for(style)));
        return;
    }
    case COMMON_IO_ANSI: {
        const char *esc;
        switch (style) {
        case COMMON_STYLE_TITLE:
            esc = "\033[1;36m";
            break;
        case COMMON_STYLE_SUCCESS:
            esc = "\033[1;32m";
            break;
        case COMMON_STYLE_WARNING:
            esc = "\033[1;33m";
            break;
        case COMMON_STYLE_ERROR:
            esc = "\033[1;31m";
            break;
        case COMMON_STYLE_HINT:
            esc = "\033[0;90m";
            break;
        default:
            esc = "";
            break;
        }
        if (esc[0] != '\0') {
            fputs(esc, stdout);
        }
        g_ansi_style_depth++;
        return;
    }
    case COMMON_IO_PLAIN:
    default:
        return;
    }
}
/* 结束一段着色输出（必须与 common_style_begin 成对）；使用 VT 转义或 Win32 控制台属性。 */
void common_style_end(void)
{
    switch (g_io_color_mode) {
    case COMMON_IO_WIN32: {
        WORD restore;

        if (g_win32_stdout == NULL || g_win32_stdout == INVALID_HANDLE_VALUE ||
            g_win32_stack_depth == 0u) {
            return;
        }
        restore = g_win32_saved_attr[--g_win32_stack_depth];
        SetConsoleTextAttribute(g_win32_stdout, restore);
        return;
    }
    case COMMON_IO_ANSI:
        if (g_ansi_style_depth == 0u) {
            return;
        }
        fputs("\033[0m", stdout);
        g_ansi_style_depth--;
        return;
    case COMMON_IO_PLAIN:
    default:
        return;
    }
}
/* 指定样式输出一行 printf 正文并换行（用于成功/失败/警告等格式化提示）。 */
void common_style_println(CommonConsoleStyle style, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    common_style_begin(style);
    if (fmt != NULL) {
        vprintf(fmt, ap);
    }
    common_style_end();
    printf("\n");
    va_end(ap);
}

void common_init_console_style(void)
{
    // g_io_color_mode=COMMON_IO_PLAIN;
    // return ;
    g_io_color_mode = COMMON_IO_PLAIN;
    g_ansi_style_depth = 0u;
    g_win32_stack_depth = 0u;
    g_win32_stdout = GetStdHandle(STD_OUTPUT_HANDLE);
    /*判断控制台是否可用 ANSI（VT）或 Win32 属性着色*/
    HANDLE h;/*设置一个接受标准输出句柄的变量*/
    DWORD mode;/*设置一个接受模式标志的变量*/
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    if (getenv("NO_COLOR") != NULL) {
        /*检查环境变量中是否设置了NO_COLOR，如果设置了，则直接返回*/
        return;
    }
    h = g_win32_stdout;/*获取标准输出句柄*/
    if (h == INVALID_HANDLE_VALUE || h == NULL) {
        /*如果获取标准输出句柄失败，则直接返回*/
        return;
    }
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
    /*
     * 集成终端：常已启用 VT，或虽未打开 GetConsoleMode 仍转义ANSI。
     * 老式 conhost：SetConsoleMode VT 失败时用 Win32 前景色兜底（不再退化为全盘无色）。
     */
    if (!GetConsoleMode(h, &mode))
    {
        DWORD ft = GetFileType(h);/*获取文件类型*/
        g_io_color_mode = (ft != FILE_TYPE_DISK) ? COMMON_IO_ANSI : COMMON_IO_PLAIN;/*如果文件类型不是磁盘*/
        return;
    }
    /* 已是 VT 控制台（例如 Windows Terminal 复用控制台句柄时已打开） */
    if ((mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0) {
        g_io_color_mode = COMMON_IO_ANSI;
        return;
    }
    if (SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING))
    {
        g_io_color_mode = COMMON_IO_ANSI;
        return;
    }
    /* 真实宿主控制台且无 VT：用控制台 API 着色 */
    if (GetConsoleScreenBufferInfo(h, &csbi)) {
        g_io_color_mode = COMMON_IO_WIN32;
        return;
    }
    /* 异常情况 */
    g_io_color_mode = COMMON_IO_PLAIN;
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

#define COMMON_BOOK_DISP_BUF_SZ 136

void common_trimmed_copy(char *dst, size_t dstsz, const char *src)
{
    if (dst == NULL || dstsz == 0) {
        return;
    }
    if (src == NULL) {
        src = "";
    }
    snprintf(dst, dstsz, "%s", src);
    common_trim_inplace(dst);
}

void common_update_table_width_trimmed(int *width, const char *text)
{
    char buf[COMMON_BOOK_DISP_BUF_SZ];
    int w;
    if (width == NULL) {
        return;
    }
    common_trimmed_copy(buf, sizeof(buf), text);
    w = common_display_width(buf);
    if (w > *width) {
        *width = w;
    }
}

void common_print_field_trimmed(const char *str, int width)
{
    char buf[COMMON_BOOK_DISP_BUF_SZ];
    common_trimmed_copy(buf, sizeof(buf), str);
    common_print_field(buf, width);
}

void common_table_cell_trimmed(const char *text, int width)
{
    printf(" ");
    common_print_field_trimmed(text, width);
    printf(" │");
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
    return g_io_color_mode == COMMON_IO_ANSI ? "\033[0m" : "";
}
/*标题颜色（蓝色）*/
const char *common_color_title(void)
{
    return g_io_color_mode == COMMON_IO_ANSI ? "\033[1;36m" : "";
}
/*成功颜色（绿色）*/
const char *common_color_success(void)
{
    return g_io_color_mode == COMMON_IO_ANSI ? "\033[1;32m" : "";
}
/*警告颜色（黄色）*/
const char *common_color_warning(void)
{
    return g_io_color_mode == COMMON_IO_ANSI ? "\033[1;33m" : "";
}
/*错误颜色（红色）*/
const char *common_color_error(void)
{
    return g_io_color_mode == COMMON_IO_ANSI ? "\033[1;31m" : "";
}
/*提示颜色（灰色）*/
const char *common_color_hint(void)
{
    return g_io_color_mode == COMMON_IO_ANSI ? "\033[0;90m" : "";
}
/*打印菜单边框*/
static void common_print_menu_border(const char *left, const char *right)
{
    const int width = 74;
    int i;
    common_style_begin(COMMON_STYLE_TITLE);
    printf("%s", left);
    for (i = 0; i < width; i++) {
        printf("═");
    }
    printf("%s\n", right);
    common_style_end();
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
    common_style_begin(COMMON_STYLE_TITLE);
    printf("║");
    common_style_end();
    printf("  ");
    common_print_field(title, width);
    printf("  ");
    common_style_begin(COMMON_STYLE_TITLE);
    printf("║\n");
    common_style_end();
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
    common_style_begin(COMMON_STYLE_TITLE);
    printf("║");
    common_style_end();
    printf("  ");
    common_print_field(item, width);
    printf("  ");
    common_style_begin(COMMON_STYLE_TITLE);
    printf("║\n");
    common_style_end();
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
    common_style_begin(COMMON_STYLE_TITLE);
    printf("║");
    common_style_end();
    printf("  ");
    common_style_begin(COMMON_STYLE_WARNING);
    common_print_field(item, width);
    common_style_end();
    printf("  ");
    common_style_begin(COMMON_STYLE_TITLE);
    printf("║\n");
    common_style_end();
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
        common_style_begin(COMMON_STYLE_SUCCESS);
        printf("%s\n", message);
        common_style_end();
    }
}
/*打印警告的信息*/
void common_print_warning(const char *message)
{
    if (message != NULL) {
        common_style_begin(COMMON_STYLE_WARNING);
        printf("%s\n", message);
        common_style_end();
    }
}
/*打印错误的信息*/
void common_print_error(const char *message)
{
    if (message != NULL) {
        common_style_begin(COMMON_STYLE_ERROR);
        printf("%s\n", message);
        common_style_end();
    }
}
/*打印菜单的提示信息*/
void common_print_menu_tip(const char *message)
{
    if (message != NULL && message[0] != '\0') {
        printf("\n");
        common_style_begin(COMMON_STYLE_HINT);
        printf("▸ %s", message);
        common_style_end();
        printf("\n");
    }
}
/*打印提示的信息*/
void common_print_hint(const char *message)
{
    if (message != NULL && message[0] != '\0') {
        common_style_begin(COMMON_STYLE_HINT);
        printf("▸ 提示：%s", message);
        common_style_end();
        printf("\n");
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
        return ERR_PARAM;   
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
    const char *msg = (prompt != NULL && prompt[0] != '\0')
        ? prompt
        : "即将返回菜单，直接回车继续…";
    common_style_begin(COMMON_STYLE_HINT);
    printf("%s", msg);
    common_style_end();
    fflush(stdout);
    (void)input_string_ex(NULL, line, sizeof(line), 1, NULL);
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
/*
 * 控制台可见宽度：与 common_display_width / common_print_field 共用，
 * 「·」等与 CJK 计宽不一致的字符按码点区分，否则会少打空格导致表竖线错位。
 */
static int common_utf8_glyph_display_width(const char *p, int bytes)
{
    uint32_t cp;
    int decoded_len;
    if (p == NULL || bytes <= 0) {
        return 0;
    }
    if (common_utf8_decode_cp(p, bytes, &decoded_len, &cp) != 0 || decoded_len != bytes) {
        return 1;
    }
    return common_unicode_terminal_width(cp);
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
    int used;
    /*如果宽度小于0，则直接返回*/
    if (width <= 0) {
        return;
    }
    if (available_copies > 0) {
        common_style_begin(COMMON_STYLE_SUCCESS);
    } else {
        common_style_begin(COMMON_STYLE_ERROR);
    }
    printf("%s", plain);
    common_style_end();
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

/* 多步终端字符串录入 */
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
                common_style_println(COMMON_STYLE_WARNING, "已经是第一项，无法再返回。");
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
/* 将节点插入到链表的头部 */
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
/* 将节点插入到哈希桶的头部 */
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
/* 在哈希桶中查找节点 */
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
/* 从链表和哈希桶中删除节点 */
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