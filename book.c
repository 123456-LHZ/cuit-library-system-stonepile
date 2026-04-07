
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "data.h"
#include "book.h"
#include "hash_utils.h"
#include "globals.h"
#include "common.h"
int input_book_data(Book *book)
{
    char buffer[200];
    if (book == NULL)
        return 0;
    if (input_string_ex("请输入书号（直接回车结束输入）: ", buffer, sizeof(buffer), 1, NULL) <= 0)
        return 0;
    if (buffer[0] == '\0')
        return 0;   // 用户取消
    snprintf(book->isbn, sizeof(book->isbn), "%s", buffer);
    if (input_string("请输入书名: ", buffer, sizeof(buffer), "书名不能为空，请重新输入。") <= 0)
        return 0;
    snprintf(book->title, sizeof(book->title), "%s", buffer);
    if (input_string("请输入作者: ", buffer, sizeof(buffer), "作者不能为空，请重新输入。") <= 0)
        return 0;
    snprintf(book->author, sizeof(book->author), "%s", buffer);
    if (input_string("请输入出版社: ", buffer, sizeof(buffer), "出版社不能为空，请重新输入。") <= 0)
        return 0;
    snprintf(book->publisher, sizeof(book->publisher), "%s", buffer);
    int qty = input_int("请输入本次入库数量（正整数）: ", 1, 1000000000, "数量必须为正整数，请重新输入。");
    if (qty <= 0) return 0;
    book->total = qty;          // 本次增加的数量
    book->borrowed = 0;
    book->borrowe_count = 0;
    book->next = NULL;
    book->next_hash = NULL;

    return 1;
}
static int same_book_info(const Book *a, const Book *b)
{
    return (strcmp(a->title, b->title) == 0 &&
    strcmp(a->author, b->author) == 0 &&
    strcmp(a->publisher, b->publisher) == 0);
}//比较两本书的信息是否相同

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
}//根据ISBN查找图书（哈希桶内冲突链）

int  add_book(Book** head ,const Book * new_book){
    if(head==NULL||new_book==NULL) return ERR_PARAM; 
    Book *exist = find_book_by_isbn(new_book->isbn);
    if(exist!=NULL){
        if(same_book_info(exist,new_book)){
            exist->total += new_book->total;
            return ERR_OK;
    }else{
        printf("检测到ISBN相同但图书信息不同，是否覆盖信息？(y/n): \n");
        printf("旧的图书信息是：%s %s %s\n",exist->title,exist->author,exist->publisher);
        printf("新的图书信息是：%s %s %s\n",new_book->title,new_book->author,new_book->publisher);
        int confirm = common_confirm_yes_no("是否覆盖信息？(y/n)\n（输入1覆盖信息,输入2不覆盖信息但添加数量，其他输入不覆盖信息且不添加数量）: ");
        if (confirm == 1) {
            snprintf(exist->title,sizeof(exist->title),"%s",new_book->title);
            snprintf(exist->author,sizeof(exist->author),"%s",new_book->author);
            snprintf(exist->publisher,sizeof(exist->publisher),"%s",new_book->publisher);
            exist->total += new_book->total;
            return ERR_OK;
        }else if(confirm == 2){
            printf("图书信息保留旧信息，新图书信息未添加，添加图书的数量为%d\n",new_book->total);
            exist->total += new_book->total;
            return ERR_DUPLICATE;
        }else{
            printf("图书信息保留旧信息，图书数量未添加\n");
            return ERR_INVALID_BOOK;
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