#include <stdio.h>
#include <string.h>
#include "common.h"

int common_confirm_yes_no(const char *prompt)
{
    char line[32];
    if (prompt != NULL) {
        printf("%s", prompt);
        fflush(stdout);
    }
    if (fgets(line, sizeof(line), stdin) == NULL) {
        return 0;
    }
    if (line[0] == 'y' || line[0] == 'Y' ||
        strncmp(line, "yes", 3) == 0 || strncmp(line, "YES", 3) == 0 ||
        strncmp(line, "是", strlen("是")) == 0) {
        return 1;
    }
    return 0;
}
