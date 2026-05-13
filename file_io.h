#pragma once

/*
 * 模块：持久化与进程退出清理
 * 说明：从 books.txt / accounts.txt 等加载至内存链表与哈希桶；
 *       save_all_data 写回各文件；program_release_heap_memory 释放堆并复位全局指针。
 */

void load_all_data(void);
void save_all_data(void);
void program_release_heap_memory(void);