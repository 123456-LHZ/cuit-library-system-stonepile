#include <stdio.h>
#include <string.h>
#include <stdlib.h>
 #include "book.h"
 #include "globals.h"
#include "data.h"
#include "common.h"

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
static void clear_all_books(void) {
    Book *p = book_head;
    while (p) {
        Book *next = p->next;
        free(p);
        p = next;
    }
    book_head = NULL;
    for (int i = 0; i < HASH_BUCKET_COUNT; i++) {
        book_buckets[i] = NULL;
    }
}

// 辅助：模拟用户输入字符串，返回 common_confirm_yes_no 的结果
static int mock_confirm(const char *input) {
    const char *tmp_name = "temp_input.txt";
    FILE *fp = fopen(tmp_name, "w");
    int result;

    if (!fp) return 0;
    fputs(input, fp);
    fclose(fp);

    if (freopen(tmp_name, "r", stdin) == NULL) {
        remove(tmp_name);
        return 0;
    }

    result = common_confirm_yes_no(NULL);

    /* Windows 控制台输入设备，恢复标准输入 */
    freopen("CON", "r", stdin);
    remove(tmp_name);
    return result;
}

// 主测试函数
void interactive_test_add_book(void) {
    printf("\n========== 连续添加图书测试 ==========\n");
    printf("输入图书信息，每次添加一本，可连续添加。\n");
    printf("输入空的书号结束测试。\n\n");

    while (1) {
        Book new_book = {0};

        printf("请输入书号 (直接回车结束): ");
        fgets(new_book.isbn, sizeof(new_book.isbn), stdin);
        new_book.isbn[strcspn(new_book.isbn, "\n")] = '\0';
        if (new_book.isbn[0] == '\0') {
            printf("测试结束。\n");
            break;
        }

        printf("请输入书名: ");
        fgets(new_book.title, sizeof(new_book.title), stdin);
        new_book.title[strcspn(new_book.title, "\n")] = '\0';

        printf("请输入作者: ");
        fgets(new_book.author, sizeof(new_book.author), stdin);
        new_book.author[strcspn(new_book.author, "\n")] = '\0';

        printf("请输入出版社: ");
        fgets(new_book.publisher, sizeof(new_book.publisher), stdin);
        new_book.publisher[strcspn(new_book.publisher, "\n")] = '\0';

        printf("请输入数量: ");
        char qty_str[20];
        fgets(qty_str, sizeof(qty_str), stdin);
        int qty = atoi(qty_str);
        if (qty <= 0) {
            printf("数量必须为正整数，跳过此输入。\n");
            continue;
        }
        new_book.total = qty;
        new_book.borrowed = 0;
        new_book.borrowe_count = 0;

        int ret = add_book(&book_head, &new_book);
        if (ret == ERR_OK) {
            printf("添加成功！\n");
        } else if (ret == ERR_DUPLICATE) {
            printf("添加失败：书号重复且用户取消覆盖。\n");
        } else {
            printf("添加失败，错误码 %d\n", ret);
        }

        // 显示当前所有图书
        printf("\n当前图书列表：\n");
        Book *p = book_head;
        if (!p) printf("（无图书）\n");
        while (p) {
            printf("  ISBN: %s, 书名: %s, 库存: %d\n", p->isbn, p->title, p->total);
            p = p->next;
        }
        printf("\n");
    }
}
int main(void)
{
    interactive_test_add_book();
    return 0;
}
