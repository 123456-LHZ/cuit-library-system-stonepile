#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include "common.h"
#include <limits.h>
#include <ctype.h>
#include <math.h>
/* 防止仅 "+" / "-" 等被 strtol 当成 0 却“看似解析完”的边界情况 */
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

int input_string(const char *prompt, char *buffer, int size, const char *error_msg)
{
    return input_string_ex(prompt, buffer, size, 0, error_msg);
}

int input_int(const char *prompt, /* 输入时的提示语句 */
    int min, /* 允许的最小值 */
    int max, /* 允许的最大值 */
    const char *error_msg) /* 非法时的提示；EOF 时仍返回 0，与合法输入 0 二义性见 common.h 注释 */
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

int common_input_multi_string_steps(
    const char *hint_once,                       //开始的提示信息
    int step_count,                              //总共所需要的步骤数
    const char *nonempty_err_msg,                //输入不能为空时的错误信息
    common_multi_string_prompt_fn prompt_fn,     //每个步骤的提示信息
    common_multi_string_apply_fn apply_fn,       //每个步骤的输入处理函数
    void *userdata)                              //传入的各种结构体数据
{
    char buffer[512];
    int step = 0;
    const char *err = (nonempty_err_msg != NULL) ? nonempty_err_msg : "输入不能为空，请重新输入。";//定义输入为非法时的
    if (step_count <= 0 || prompt_fn == NULL || apply_fn == NULL)
        return 0;
    if (hint_once != NULL)
        printf("%s", hint_once);
    while (step < step_count) {
        const char *prompt = prompt_fn(step, userdata);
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