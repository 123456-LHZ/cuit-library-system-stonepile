#pragma once
#include <stddef.h>
unsigned hash_string_djb2(const char *s);
int hash_bucket_index(const char *s, int bucket_count);
int common_slist_remove_node(void **phead, void *target, size_t prev_offset, size_t next_offset);
int common_dlist_push_front(void **head, void *node, size_t prev_offset, size_t next_offset);
int common_hash_push_front(
    void **buckets,
    int bucket_count,
    const char *key,
    void *node,
    size_t prev_offset,
    size_t next_offset
);
void* common_hash_find_node(
    void **buckets,
    int bucket_count,
    const char *key,
    size_t next_offset,
    int (*match)(const void *node, const void *key)
);
int common_remove_node_with_hash(
    void **list_head,
    void **buckets,
    int bucket_count,
    const char *key,
    void *target,
    size_t list_prev_offset,
    size_t list_next_offset,
    size_t hash_prev_offset,
    size_t hash_next_offset
);
