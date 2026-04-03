#include <stdio.h>
#include <string.h>

int main_menu(void) {
    char name[101];
    int count;

    while (1) {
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

        if (scanf("%100s", name) != 1) {
            printf("输入错误，请重新输入\n");
            continue;
        }

        if (strlen(name) != 1) {
            printf("输入错误，请重新输入\n");
            continue;
        }

        count = name[0] - '0';
        if (count < 0 || count > 6) {
            printf("输入错误，请重新输入\n");
            continue;
        }

        switch (count) {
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
                break;
        }

        return count;
    }
}

int main(void) {
    return main_menu();
}