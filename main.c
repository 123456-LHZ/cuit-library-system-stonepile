#include "common.h"
#include "file_io.h"
#include "account.h"
#include "book.h"
#include "borrow.h"
#include "data_stats.h"
#include "system_maintenance.h"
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
        common_print_menu_tip("需已登录且具有管理员角色；按类进入子菜单逐项操作。[0]=返回");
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
            system_maintenance_menu();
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
        common_print_menu_tip("惯例：绿色=成功，黄色=注意，红色=错误；[0]=退出/返回。[1] 读者账户；[2] 读者借阅；[3] 管理员（图书/账户/借阅/统计/维护，子菜单操作）需管理员登录。");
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
    common_init_console_style();
    load_all_data();
    main_menu();
    save_all_data();
    program_release_heap_memory();
    return 0;
}