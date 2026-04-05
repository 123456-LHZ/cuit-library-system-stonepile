#pragma once

unsigned hash_string_djb2(const char *s);
int hash_bucket_index_str(const char *s, int bucket_count);
