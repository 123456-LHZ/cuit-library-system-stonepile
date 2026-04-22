#include <stdio.h>
#include "common.h"
#include "file_io.h"
#include "account_menu.h"
#include "book_menu.h"
#include "read_menu.h"
static int read_menu_choice(void)
{
    return input_int("请选择你要进行的操作（0-6）：", 0, 6, "输入错误，请输入 0-6。");
}
/* 主菜单 */
void main_menu(void)
{
   while(1) {
        printf("===============主菜单================\n");
        printf("1. 图书资源管理\n");
        printf("2. 读者服务管理\n");
        printf("3. 数据统计管理\n");
        printf("4. 系统维护管理\n");
        printf("5. 自助服务管理\n");
        printf("6. 账户管理系统\n");
        printf("0. 退出系统\n");
        switch (read_menu_choice()) {
        case 1:
            book_menu();
            break;
        case 2:
            borrow_menu();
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
            account_menu();
            break;
        case 0:
            printf("退出系统\n");
            return;
        }
    }
}
/* 程序入口 */
int main(void)
{
    load_all_data();
    main_menu();
    save_all_data();
    return 0;
}