#pragma once

/*
 * 终端交互式「读一行」统一走 input_string_ex（内部 fgets + 清行缓冲）；
 * input_string / input_int / common_confirm_yes_no 均间接或直接调用它。
 */
int common_confirm_yes_no(const char *prompt);
/* 成功返回读取到的 int；失败或 EOF 时返回 0（与合法输入 0 无法区分，课程场景可接受） */
int input_int(const char *prompt,int min,int max,const char *error_msg);
double input_float(const char *prompt, double min, double max, const char *error_msg);
int input_string(const char *prompt,char *buffer,int size,const char *error_msg);
int input_string_ex(const char *prompt, char *buffer, int size, int allow_empty, const char *error_msg);
void common_wait_for_continue(const char *prompt);
