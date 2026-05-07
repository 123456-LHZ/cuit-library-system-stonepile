#pragma once

#include <stddef.h>

/*
 * 终端交互式「读一行」统一走 input_string_ex（内部 fgets + 清行缓冲）；
 * input_string / input_int / common_confirm_yes_no 均间接或直接调用它。
 */
/* 安全的 strnlen 替代实现，兼容所有编译器。 */
size_t my_strnlen(const char *s, size_t maxlen);
/* 去掉首尾空白（空格、制表符、回车、换行等），原地修改 */
void common_trim_inplace(char *s);
/* 比较两字符串是否在去掉首尾空白后相等（ISBN/用户名/编号等） */
int common_str_equal_trimmed(const char *a, const char *b);
int common_confirm_yes_no(const char *prompt);
const char *common_color_reset(void);
const char *common_color_title(void);
const char *common_color_success(void);
const char *common_color_warning(void);
const char *common_color_error(void);
const char *common_color_hint(void);   /* 灰色说明，用于辅提示 */
void common_print_title(const char *title);
void common_print_menu_separator(void);
void common_print_menu_item(int number, const char *text);
void common_print_menu_exit(const char *text);
void common_print_menu_end(void);
void common_print_success(const char *message);
void common_print_warning(const char *message);
void common_print_error(const char *message);
/** 菜单框下方一行辅提示（灰字），说明操作惯例或注意点。 */
void common_print_menu_tip(const char *message);
/** 独立一行「▸ 提示：…」，用于流程中简短说明。 */
void common_print_hint(const char *message);
/* 成功返回读取到的 int；失败或 EOF 时返回 0（与合法输入 0 无法区分，课程场景可接受） */
int input_int(const char *prompt,int min,int max,const char *error_msg);
double input_float(const char *prompt, double min, double max, const char *error_msg);
int input_string(const char *prompt,char *buffer,int size,const char *error_msg);
int input_string_ex(const char *prompt, char *buffer, int size, int allow_empty, const char *error_msg);
void common_wait_for_continue(const char *prompt);
int common_display_width(const char *str);
void common_update_table_width(int *width, const char *text);
void common_update_table_width_int(int *width, int value);
void common_update_table_width_double(int *width, double value);
void common_print_field(const char *str, int width);
/* 表格内：根据在馆可借册数打印「可借阅」(绿) 或「暂无可借」(红)，按可见字符宽度对齐，不含 ANSI 计入宽度。 */
void common_print_borrow_availability_field(int available_copies, int width);
/* UTF-8 单元格换行辅助，当前表格默认单行完整输出时不主动使用。 */
int common_wrapped_line_count(const char *str, int width);
void common_print_wrapped_field_line(const char *str, int width, int line_idx);
/* 单行完整输出一条记录；每列用字符串表示（数字请先 snprintf）。 */
void common_table_row_wrapped(int ncols, const char *const *texts, const int *widths);
/*
 * UTF-8 终端表格：边框段长度须与 「空格 + common_print_field + " │"」宽度一致，
 *   即为 widths[i]+2。common_print_field 会输出完整文本（不截断为“...”），
 *   调用方应先用 common_update_table_width* 把每列 width 撑到本列最大宽度。
 */
void common_table_border(const int *widths, int count,
    const char *left, const char *middle, const char *right);
void common_table_cell(const char *text, int width);
void common_table_cell_int(int value, int width);
void common_table_cell_double(double value, int width);
