
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "data.h"
#include "book.h"
#include "hash_utils.h"
#include "globals.h"
#include "common.h"

static int same_book_info(const Book *a, const Book *b)
{
    return (strcmp(a->title, b->title) == 0 &&
    strcmp(a->author, b->author) == 0 &&
    strcmp(a->publisher, b->publisher) == 0);
}

Book* find_book_by_isbn(const char *isbn){
    if(isbn==NULL) return NULL;
    int index=hash_bucket_index_str(isbn,HASH_BUCKET_COUNT);
    if(book_buckets[index]==NULL) return NULL;
   Book* p=book_buckets[index];
   while(p!=NULL){
    if(strcmp(p->isbn,isbn)==0) return p;
    p=p->next_hash;
   }
    return NULL;
}

int  add_book(Book** head ,const Book * new_book){
    if(head==NULL||new_book==NULL) return ERR_PARAM; 
    Book *exist = find_book_by_isbn(new_book->isbn);
    if(exist!=NULL){
        if(same_book_info(exist,new_book)){
            exist->total += 1;
            return ERR_OK;
    }else{
        printf("检测到ISBN相同但图书信息不同，是否覆盖信息？(y/n): ");
        printf("旧的图书信息是：%s %s %s\n",exist->title,exist->author,exist->publisher);
        printf("新的图书信息是：%s %s %s\n",new_book->title,new_book->author,new_book->publisher);
        
        if (common_confirm_yes_no("是否覆盖信息？(y/n)（输入yes或者是yes或者y覆盖信息）: ")) {
            snprintf(exist->title,sizeof(exist->title),"%s",new_book->title);
            snprintf(exist->author,sizeof(exist->author),"%s",new_book->author);
            snprintf(exist->publisher,sizeof(exist->publisher),"%s",new_book->publisher);
            exist->total += 1;
            return ERR_OK;
        }else{
            printf("图书信息保留旧信息，新图书信息未添加\n");
            return ERR_DUPLICATE;
        }
    }
}
    Book* new_node=(Book*)malloc(sizeof(Book));
    if(new_node==NULL) return ERR_MEMORY;
    int index=hash_bucket_index_str(new_book->isbn,HASH_BUCKET_COUNT);
    memcpy(new_node,new_book,sizeof(Book));
    new_node->next=NULL;
    new_node->next_hash=NULL;
    new_node->next=*head;  //插入到全局链表中
    *head=new_node;
    new_node->next_hash=book_buckets[index]; //插入到哈希桶中
    book_buckets[index]=new_node;
    return ERR_OK;
}
/*int update_book(Book*head ,const char*isbn,Book *new_info){
    if(head==NULL||isbn==NULL||new_info==NULL) return -1;
    Book* target=find_book_by_isbn(head,isbn);
    if(target==NULL)return -2;                              //表示这个编码不存在

}*/