#include "common.h"
#include "file_io.h"
#include "account.h"
#include "book.h"
#include "read.h"
#include "data_stats.h"
#include "system_maintain.h"
static int read_menu_choice(void)
{
    return input_int("请选择你要进行的操作（0-3）：", 0, 3, "输入错误，请输入 0-3。");
}

static void admin_operation_menu(void)
{
    Account *user = account_get_current_user();
    if (user == NULL) {
        common_print_warning("请先登录管理员账户。");
        common_wait_for_continue(NULL);
        return;
    }
    if (check_account_status(user, 1) != ERR_OK) {
        common_print_error("权限不足：管理员操作仅允许管理员账户进入。");
        common_wait_for_continue(NULL);
        return;
    }

    while (1) {
        common_print_title("管理员操作");
        common_print_menu_item(1, "图书资源管理");
        common_print_menu_item(2, "账户管理员操作");
        common_print_menu_item(3, "借阅管理员操作");
        common_print_menu_item(4, "数据统计管理");
        common_print_menu_item(5, "系统维护管理");
        common_print_menu_exit("返回主菜单");
        common_print_menu_end();
        switch (input_int("请选择管理员功能（0-5）：", 0, 5, "输入错误，请输入 0-5。")) {
        case 1:
            book_menu();
            break;
        case 2:
            account_admin_operation_menu();
            break;
        case 3:
            admin_borrow_menu();
            break;
        case 4:
            data_stats_menu();
            break;
        case 5:
            system_maintain_menu();
            break;
        case 0:
            return;
        default:
            break;
        }
    }
}
/* 主菜单 */
void main_menu(void)
{
   while(1) {
        common_print_title("图书管理系统");
        common_print_menu_item(1, "登录 / 账户");
        common_print_menu_item(2, "基础借阅功能");
        common_print_menu_item(3, "管理员操作");
        common_print_menu_exit("退出系统");
        common_print_menu_end();
        switch (read_menu_choice()) {
        case 1:
            account_menu();
            break;
        case 2:
            borrow_menu();
            break;
        case 3:
            admin_operation_menu();
            break;
        case 0:
            common_print_success("退出系统。");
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