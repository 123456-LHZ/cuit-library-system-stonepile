#pragma once

/*
 * 终端交互式「读一行」统一走 input_string_ex（内部 fgets + 清行缓冲）；
 * input_string / input_int / common_input_multi_string_steps / common_confirm_yes_no 均间接或直接调用它。
 */
int common_confirm_yes_no(const char *prompt);
/* 成功返回读取到的 int；失败或 EOF 时返回 0（与合法输入 0 无法区分，课程场景可接受） */
int input_int(const char *prompt,int min,int max,const char *error_msg);
double input_float(const char *prompt, double min, double max, const char *error_msg);
int input_string(const char *prompt,char *buffer,int size,const char *error_msg);
int input_string_ex(const char *prompt, char *buffer, int size, int allow_empty, const char *error_msg);

/**
 * 多步录入：每步内部调用 input_string_ex；支持 /b 回退；第 0 步允许空串表示取消（返回 0）。
 * @return 1 全部完成；0 用户在第 0 步取消或某步输入失败；其他负值保留扩展
 */
typedef const char *(*common_multi_string_prompt_fn)(int step, void *userdata);
typedef int (*common_multi_string_apply_fn)(int step, const char *buffer, void *userdata);

int common_input_multi_string_steps(
    const char *hint_once,
    int step_count,
    const char *nonempty_err_msg,
    common_multi_string_prompt_fn prompt_fn,
    common_multi_string_apply_fn apply_fn,
    void *userdata);
