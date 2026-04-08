#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "common.h"
#include <limits.h>
#include <ctype.h>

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

int input_int(const char *prompt, int min, int max, const char *error_msg)
{
    char line[128];
    int value;
    const char *err = (error_msg != NULL) ? error_msg : "输入无效，请输入一个有效的整数。";

    while (1)
    {
        if (prompt != NULL)
        {
            printf("%s", prompt);
            fflush(stdout);
        }
        if (fgets(line, sizeof(line), stdin) == NULL)
        {
            return 0;
        }
        // 检查是否为空行（仅换行）
        if (line[0] == '\n')
        {
            printf("%s\n", err);
            continue;
        }
        // 尝试转换
        char *endptr;
        long tmp = strtol(line, &endptr, 10);
        // 检查是否整个字符串都被转换（忽略末尾换行和空白）
        while (*endptr != '\0' && isspace((unsigned char)*endptr)) endptr++;
        if (*endptr != '\0' && *endptr != '\n')
        {
            printf("%s\n", err);
            continue;
        }
        value = (int)tmp;
        // 检查范围溢出
        if (tmp < min || tmp > max || tmp < INT_MIN || tmp > INT_MAX)
        {
            printf("%s\n", err);
            continue;
        }
        break;
    }
    return value;
}
int input_string_ex(const char *prompt, char *buffer, int size, int allow_empty, const char *error_msg)
{
    if (buffer == NULL || size <= 0)
        return -1;   
    const char *err = (error_msg != NULL) ? error_msg : "输入无效，请输入一个有效的字符串。";
    while (1)
    {
        if (prompt != NULL)
        {
            printf("%s", prompt);
            fflush(stdout);
        }
        if (fgets(buffer, size, stdin) == NULL)
        {
            return 0;
        }
        int has_newline = (strchr(buffer, '\n') != NULL);
        // 去除换行符
        buffer[strcspn(buffer, "\n")] = '\0';
        
        // 如果未包含换行符，说明输入被截断，清空剩余缓冲区
        if (!has_newline)
        {
            int c;
            while ((c = getchar()) != '\n' && c != EOF);
        }
        if (!allow_empty && strlen(buffer) == 0)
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