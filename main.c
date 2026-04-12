#include <stdio.h>
#include "common.h"
#include "account.h"
#include "book.h"
/* 使用通用输入函数读取菜单选项 */
static int read_menu_choice(void)
{
    return input_int("请选择你要进行的操作（0-6）：", 0, 6, "输入错误，请输入 0-6。");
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
        switch (read_menu_choice()) {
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
        }
    }
}

/*nt main(void)
{
    main_menu();
    return 0;
}*/