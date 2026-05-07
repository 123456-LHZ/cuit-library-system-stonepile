#include "list_utils.h"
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
}

/* 计算哈希桶编号 */
int hash_bucket_index(const char *s, int bucket_count)
{
    if (bucket_count <= 0)
        return 0;
    return (int)(hash_string_djb2(s) % (unsigned)bucket_count);
}
/* 链表头插入节点 */
int common_dlist_push_front(void **head, void *node, size_t prev_offset, size_t next_offset)
{
    if (head == NULL || node == NULL || prev_offset == next_offset) {
        return 0;
    }
    unsigned char *node_base = (unsigned char *)node;
    void **node_prev = (void **)(node_base + prev_offset);
    void **node_next = (void **)(node_base + next_offset);
    *node_prev = NULL;
    *node_next = *head;
    if (*head != NULL) {
        unsigned char *head_base = (unsigned char *)(*head);
        void **head_prev = (void **)(head_base + prev_offset);
        *head_prev = node;
    }
    *head = node;
    return 1;
}
/* 哈希表插入节点 */
int common_hash_push_front(
    void **buckets,
    int bucket_count,
    const char *key,
    void *node,
    size_t prev_offset,
    size_t next_offset
){
    if (buckets == NULL || bucket_count <= 0 || key == NULL || node == NULL || prev_offset == next_offset) {
        return 0;
    }
    int index = hash_bucket_index(key, bucket_count);
    return common_dlist_push_front((void **)&buckets[index], node, prev_offset, next_offset);
}
/* 从链表中删除节点 */
int common_slist_remove_node(void **phead, void *target, size_t prev_offset, size_t next_offset)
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
    if (*target_prev != NULL) 
    {
        unsigned char *prev_base = (unsigned char *)(*target_prev);
        void **prev_next = (void **)(prev_base + next_offset);
        *prev_next = *target_next;
    } 
    else 
    {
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
/* 在哈希表中查找节点 */
void* common_hash_find_node(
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

    int index = hash_bucket_index(key, bucket_count);
    void *cur = buckets[index];
    while (cur != NULL) {
        if (match(cur, key)) {
            return cur;
        }
        cur = *(void **)((unsigned char *)cur + next_offset);
    }
    return NULL;
}

/* 从主链表和哈希表中同时删除节点 */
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
){
    if (list_head == NULL || buckets == NULL || bucket_count <= 0 || key == NULL || target == NULL) {
        return 0;
    }

    int index = hash_bucket_index(key, bucket_count);
    /* 依赖 key 与 target 所在桶一致（与查找、插入使用同一哈希） */
    if (common_slist_remove_node((void **)&buckets[index], target, hash_prev_offset, hash_next_offset) == 0) {
        return 0;
    }
    if (common_slist_remove_node(list_head, target, list_prev_offset, list_next_offset) == 0) {
        return 0;
    }
    return 1;
}