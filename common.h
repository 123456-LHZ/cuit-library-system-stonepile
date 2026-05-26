#pragma once

#include <stddef.h>
#include "errcodes.h"

/*
 * 模块：通用工具与控制台交互
 * 说明：终端读入、菜单样式与彩色输出、表格与 UTF-8 宽度、哈希与侵入式链表工具。
 * 读一行统一走 input_string_ex（fgets + 清缓冲）；input_string / input_int / common_confirm_yes_no 直接或间接调用。
 * 多步录入 common_input_multi_string_steps、哈希（hash_string_djb2、common_hash_*）亦在本模块。
 * 返回值：凡表示错误的 int 应与 errcodes.h 中 ERR_* 一致（输入类失败多为 ERR_PARAM）。
 */
/* 安全的 strnlen 替代实现，兼容所有编译器。 */
size_t my_strnlen(const char *s, size_t maxlen);
/* 去掉首尾空白（空格、制表符、回车、换行等），原地修改 */
void common_trim_inplace(char *s);
/* 拷贝到 dst 后对 dst 首尾去空白（用于表格呈现，dst 须有足够容量，含书目各字段最长） */
void common_trimmed_copy(char *dst, size_t dstsz, const char *src);
/* 比较两字符串是否在去掉首尾空白后相等（ISBN/用户名/编号等） */
int common_str_equal_trimmed(const char *a, const char *b);//忽略大小写比较
int common_confirm_yes_no(const char *prompt);//提示用户输入 yes/no 类型的确认，返回 1（是）/2（否）/0（无效输入或 EOF）
/* 终端输出样式*/
typedef enum {
    COMMON_STYLE_TITLE = 0,
    COMMON_STYLE_SUCCESS,
    COMMON_STYLE_WARNING,
    COMMON_STYLE_ERROR,
    COMMON_STYLE_HINT,
} CommonConsoleStyle;

/** 程序开始时调用：初始化配色（ANSI 序列，或老式控制台时用 Win32 属性近似）。 */
void common_init_console_style(void);
/** 开始一段着色输出（必须与 common_style_end 成对）；使用 VT 转义或 Win32 控制台属性。 */
void common_style_begin(CommonConsoleStyle style);
void common_style_end(void);
/** 指定样式输出一行 printf 正文并换行（用于成功/失败/警告等格式化提示）。 */
void common_style_println(CommonConsoleStyle style, const char *fmt, ...);
const char *common_color_reset(void); /* 重置颜色 */
const char *common_color_title(void); /* 蓝色标题，用于标题提示 */
const char *common_color_success(void); /* 绿色成功，用于成功提示 */
const char *common_color_warning(void); /* 黄色警告，用于警告提示 */
const char *common_color_error(void); /* 红色错误，用于错误提示 */
const char *common_color_hint(void);   /* 灰色说明，用于辅提示 */
void common_print_title(const char *title); /* 打印标题 */
void common_print_menu_separator(void); /* 打印菜单分隔符 */    
void common_print_menu_item(int number, const char *text); /* 打印菜单项 */
void common_print_menu_exit(const char *text); /* 打印菜单退出 */
void common_print_menu_end(void); /* 打印菜单结束 */
void common_print_success(const char *message);
void common_print_warning(const char *message); /* 打印警告 */
void common_print_error(const char *message); /* 打印错误 */
/** 菜单框下方一行辅提示（灰字），说明操作惯例或注意点。 */
void common_print_menu_tip(const char *message);
/** 独立一行「▸ 提示：…」，用于流程中简短说明。 */
void common_print_hint(const char *message);
/* 成功返回读取到的 int；失败或 EOF 时返回 0（与合法输入 0 无法区分，课程场景可接受） */
int input_int(const char *prompt,int min,int max,const char *error_msg);//输入整数
double input_float(const char *prompt, double min, double max, const char *error_msg);//输入浮点数
int input_string(const char *prompt,char *buffer,int size,const char *error_msg);//输入字符串
int input_string_ex(const char *prompt, char *buffer, int size, int allow_empty, const char *error_msg);//输入字符串扩展

typedef const char *(*common_multi_string_prompt_fn)(int step);//输入步骤数，返回第 step 步的提示
typedef int (*common_multi_string_apply_fn)(int step, const char *buffer, void *userdata);//输入步骤数，返回第 step 步的提示
/** 多步输入字符串，返回输入的步骤数。*/
int common_input_multi_string_steps(
    const char *hint_once,//一次性提示
    int step_count,//步骤数
    const char *nonempty_err_msg,//非空错误消息
    common_multi_string_prompt_fn prompt_fn,//提示函数
    common_multi_string_apply_fn apply_fn,//应用函数
    void *userdata);//用户数据

void common_wait_for_continue(const char *prompt);//等待用户继续
int common_utf8_char_bytes(unsigned char c);//计算UTF-8字符的字节数
int common_display_width(const char *str);//计算字符串的显示宽度
void common_update_table_width(int *width, const char *text);//更新表格宽度
void common_update_table_width_trimmed(int *width, const char *text);//更新表格宽度修剪 
void common_update_table_width_int(int *width, int value);//更新表格宽度整数
void common_update_table_width_double(int *width, double value);//更新表格宽度浮点数
void common_print_field(const char *str, int width);//输出字符串到表格单元
void common_print_field_trimmed(const char *str, int width);//输出字符串到表格单元修剪
/* 表格内：根据在馆可借册数打印「可借阅」(绿) 或「暂无可借」(红)，按可见字符宽度对齐，不含 ANSI 计入宽度。 */
void common_print_borrow_availability_field(int available_copies, int width);//输出借阅可用性字段
/* 单行完整输出一条记录；每列用字符串表示（数字请先 snprintf）。 */
void common_table_row_wrapped(int ncols, const char *const *texts, const int *widths);//输出表格行包裹
/*
 * UTF-8 终端表格：边框段长度须与 「空格 + common_print_field + " │"」宽度一致，
 *   即为 widths[i]+2。common_print_field 会输出完整文本（不截断为“...”），
 *   调用方应先用 common_update_table_width* 把每列 width 撑到本列最大宽度。
 */
/** 输出表格边框，使用指定的左右边框字符。*/
void common_table_border(const int *widths, int count,
    const char *left, const char *middle, const char *right);
/** 输出字符串到表格单元，按可见字符宽度对齐。*/
void common_table_cell(const char *text, int width);
/** 输出字符串到表格单元，按可见字符宽度对齐。*/
void common_table_cell_trimmed(const char *text, int width);
/** 输出字符串到表格单元，按可见字符宽度对齐。*/
void common_table_cell_int(int value, int width);
/** 输出整数到表格单元，按可见字符宽度对齐。*/
void common_table_cell_double(double value, int width);
/** 计算字符串的哈希值，使用 DJB2 算法。*/
unsigned hash_string_djb2(const char *s);
/** 计算字符串的哈希桶索引，使用模运算。*/
int hash_bucket_index(const char *s, int bucket_count);
/** 从单向链表中删除节点，更新相关指针。*/
int common_slist_remove_node(void **phead, void *target, size_t prev_offset, size_t next_offset);
/** 将节点插入双向链表的头部，更新相关指针。*/
int common_dlist_push_front(void **head, void *node, size_t prev_offset, size_t next_offset);
/** 将节点插入哈希桶的头部，更新相关指针。*/
int common_hash_push_front(
    void **buckets,
    int bucket_count,
    const char *key,
    void *node,
    size_t prev_offset,
    size_t next_offset);
/** 按哈希桶和键查找节点，返回匹配的节点指针。*/
void *common_hash_find_node(
    void **buckets,
    int bucket_count,
    const char *key,
    size_t next_offset,
    int (*match)(const void *node, const void *key));
/** 从链表和哈希桶中删除节点，更新相关指针。*/
int common_remove_node_with_hash(
    void **list_head,//链表头指针
    void **buckets,//哈希桶数组
    int bucket_count,//哈希桶数量
    const char *key,//用于哈希定位的键
    void *target,//目标节点
    size_t list_prev_offset,    //链表节点的 prev 指针偏移
    size_t list_next_offset,//链表节点的 next 指针偏移
    size_t hash_prev_offset,//哈希链节点的 prev 指针偏移
    size_t hash_next_offset);//哈希链节点的 next 指针偏移
