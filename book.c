
#include <stdlib.h>
#include <string.h>
#include "data.h"
#include "book.h"
#include "hash_utils.h"
#include "globals.h"

Book *find_book_by_isbn(Book *head, const char *isbn)
{
    if (isbn == NULL) {
        return NULL;
    }
    for (Book *p = head; p != NULL; p = p->next) {
        if (strcmp(p->isbn, isbn) == 0) {
            return p;
        }
    }
    return NULL;
}

int  add_book(Book** head ,const Book * new_book){
    if(head==NULL||new_book==NULL) return ERR_PARAM; 
    if(find_book_by_isbn(*head,new_book->isbn)!=NULL) return ERR_DUPLICATE;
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