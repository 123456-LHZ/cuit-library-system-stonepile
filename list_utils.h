#pragma once
#include <stddef.h>
int common_slist_remove_node(void **phead, void *target, size_t prev_offset, size_t next_offset,void** hash,int hash_size);
void* common_hash_find_node_str(
    void **buckets,
    int bucket_count,
    const char *key,
    size_t next_offset,
    int (*match)(const void *node, const void *key)
);
void* common_hash_find_node_int(
    void **buckets,
    int bucket_count,
    int key,
    size_t next_offset,
    int (*match)(const void *node, const int key)
);
int common_remove_node_with_hash_str(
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
