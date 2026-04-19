#include "hash_utils.h"
#include <stddef.h>
/* 计算字符串哈希值 */
unsigned hash_string_djb2(const char *s)
{
    unsigned h = 5381u;
    int c;

    if (s == NULL)
        return 0u;
    while ((c = (unsigned char)*s++) != '\0')
        h = ((h << 5) + h) + (unsigned)c;
    return h;
}//计算字符串的哈希值
/* 计算哈希桶编号 */
int hash_bucket_index(const char *s, int bucket_count)
{
    if (bucket_count <= 0)
        return 0;
    return (int)(hash_string_djb2(s) % (unsigned)bucket_count);
}//计算字符串的哈希值对应的哈希桶索引
