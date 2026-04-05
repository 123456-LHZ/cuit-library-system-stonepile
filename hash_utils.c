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
}

int hash_bucket_index_str(const char *s, int bucket_count)
{
    if (bucket_count <= 0)
        return 0;
    return (int)(hash_string_djb2(s) % (unsigned)bucket_count);
}
