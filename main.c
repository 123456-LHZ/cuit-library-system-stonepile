#include <stdio.h>
#include "book.h"
#include "globals.h"
#include "hash_utils.h"
#include "data.h"

/* 读取一行菜单选择：返回 0–6；EOF 返回 -1；非法输入返回 -2 */
static int read_menu_choice(void)
{
    char line[256];
    char *p;
    int digit;

    if (fgets(line, sizeof line, stdin) == NULL) {
        return -1;
    }

    p = line;
    while (*p == ' ' || *p == '\t') {
        p++;
    }

    if (p[0] < '0' || p[0] > '6') {
        return -2;
    }
    digit = p[0] - '0';
    p++;

    while (*p == ' ' || *p == '\t') {
        p++;
    }
    if (*p != '\n' && *p != '\r' && *p != '\0') {
        return -2;
    }

    return digit;
}

void main_menu(void)
{
    for (;;) {
        printf("================主菜单===============\n");
        printf("1. 图书资源管理\n");
        printf("2. 读者服务管理\n");
        printf("3. 数据统计管理\n");
        printf("4. 系统维护管理\n");
        printf("5. 自助服务管理\n");
        printf("6. 账户管理系统\n");
        printf("0. 退出系统\n");
        printf("请选择你要进行的操作（0-6）：");
        fflush(stdout);

        switch (read_menu_choice()) {
        case -1:
            printf("输入结束，退出系统\n");
            return;
        case -2:
            printf("输入错误，请重新输入\n");
            continue;
        case 1:
            printf("进入图书资源管理\n");
            break;
        case 2:
            printf("进入读者服务管理\n");
            break;
        case 3:
            printf("进入数据统计管理\n");
            break;
        case 4:
            printf("进入系统维护管理\n");
            break;
        case 5:
            printf("进入自助服务管理\n");
            break;
        case 6:
            printf("进入账户管理系统\n");
            break;
        case 0:
            printf("退出系统\n");
            return;
        default:
            printf("输入错误，请重新输入\n");
            break;
        }
    }
}

int main(void)
{
    main_menu();
    return 0;
}
