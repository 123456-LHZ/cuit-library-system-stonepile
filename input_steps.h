#pragma once

typedef const char *(*common_multi_string_prompt_fn)(int step, void *userdata);
typedef int (*common_multi_string_apply_fn)(int step, const char *buffer, void *userdata);

int common_input_multi_string_steps(
    const char *hint_once,
    int step_count,
    const char *nonempty_err_msg,
    common_multi_string_prompt_fn prompt_fn,
    common_multi_string_apply_fn apply_fn,
    void *userdata);
