#include "list_utils.h"
#include <stddef.h>
#include "hash_utils.h"
int common_slist_remove_node(void **phead, void *target, size_t prev_offset, size_t next_offset,void** hash,int hash_size)
{
    if (phead == NULL || target == NULL) {
        return 0;
    }
    if (next_offset == prev_offset) {
        return 0;
    }
    unsigned char *target_base = (unsigned char *)target;
    void **target_next = (void **)(target_base + next_offset);
    void **target_prev = (void **)(target_base + prev_offset);
    /* O(1) 直接摘链：依赖 target 的 prev/next 指针正确 */
    if (*target_prev != NULL) {
        unsigned char *prev_base = (unsigned char *)(*target_prev);
        void **prev_next = (void **)(prev_base + next_offset);
        *prev_next = *target_next;
    } else {
        *phead = *target_next;
    }
    /* 更新后继的 prev */
    if (*target_next != NULL) {
        unsigned char *next_base = (unsigned char *)(*target_next);
        void **next_prev = (void **)(next_base + prev_offset);
        *next_prev = *target_prev;
    }
    /* 断开 target 自身 */
    *target_prev = NULL;
    *target_next = NULL;

    return 1;
}
void* common_hash_find_node_str(
    void **buckets,
    int bucket_count,
    const char *key,
    size_t next_offset,
    int (*match)(const void *node, const void *key)
)
{
    if (buckets == NULL || bucket_count <= 0 || key == NULL || match == NULL) {
        return NULL;
    }

    int index = hash_bucket_index_str(key, bucket_count);
    void *cur = buckets[index];
    while (cur != NULL) {
        if (match(cur, key)) {
            return cur;
        }
        cur = *(void **)((unsigned char *)cur + next_offset);
    }
    return NULL;
}
void* common_hash_find_node_int(
    void **buckets,
    int bucket_count,
    int key,
    size_t next_offset,
    int (*match)(const void *node, const int key)
){
    if(buckets==NULL||bucket_count<=0||match==NULL) return NULL;
    int index=hash_bucket_index_int(key,bucket_count);
    void *cur=buckets[index];
    while(cur!=NULL){
        if(match(cur,key)){
            return cur;
        }
        cur=*(void**)((unsigned char*)cur+next_offset);
    }
    return NULL;
}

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
){
    if (list_head == NULL || buckets == NULL || bucket_count <= 0 || key == NULL || target == NULL) {
        return 0;
    }

    int index = hash_bucket_index_str(key, bucket_count);
    if (common_slist_remove_node((void **)&buckets[index], target, hash_prev_offset, hash_next_offset, NULL, 0) == 0) {
        return 0;
    }
    if (common_slist_remove_node(list_head, target, list_prev_offset, list_next_offset, NULL, 0) == 0) {
        return 0;
    }
    return 1;
}