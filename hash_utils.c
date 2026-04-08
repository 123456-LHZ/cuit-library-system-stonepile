#include "hash_utils.h"
#include <stddef.h>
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
unsigned hash_int_djb2(int i)
{
    return (unsigned)i;
}//计算整数的哈希值
int hash_bucket_index_int(int i, int bucket_count)
{
    if (bucket_count <= 0)
        return 0;
    return (int)(hash_int_djb2(i) % (unsigned)bucket_count);
}//计算整数的哈希值对应的哈希桶索引
int hash_bucket_index_str(const char *s, int bucket_count)
{
    if (bucket_count <= 0)
        return 0;
    return (int)(hash_string_djb2(s) % (unsigned)bucket_count);
}//计算字符串的哈希值对应的哈希桶索引
