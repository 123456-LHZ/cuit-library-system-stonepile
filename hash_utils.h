#pragma once
#include <stddef.h>

unsigned hash_string_djb2(const char *s);
int hash_bucket_index(const char *s, int bucket_count);
