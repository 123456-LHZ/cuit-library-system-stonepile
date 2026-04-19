#include "input_steps.h"
#include "common.h"
#include <stdio.h>
#include <string.h>

/* 分多步从终端读入信息 */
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
    if (step_count <= 0 || prompt_fn == NULL || apply_fn == NULL)
        return 0;
    if (hint_once != NULL)
        printf("%s", hint_once);
    while (step < step_count) {
        const char *prompt = prompt_fn(step);
        if (prompt == NULL)
            return 0;
        if (input_string_ex(prompt, buffer, sizeof(buffer), step == 0, err) <= 0)
            return 0;
        if (strcmp(buffer, "/b") == 0) {
            if (step == 0)
                printf("已经是第一项，无法再返回。\n");
            else
                step--;
            continue;
        }
        if (step == 0 && buffer[0] == '\0')
            return 0;
        if (!apply_fn(step, buffer, userdata))
            continue;
        step++;
    }
    return 1;
}
