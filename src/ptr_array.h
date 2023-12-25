#ifndef _PTR_ARRAY_H_
#define _PTR_ARRAY_H_


struct ptr_array {
    int size;
    int len;
    void **elems;
};


void ptr_array_clear(struct ptr_array *array);
void ptr_array_cleanup(struct ptr_array *array);
int ptr_array_append(struct ptr_array *array, void *elem);
int ptr_array_insert_before(struct ptr_array *array, int i, void *elem);
int ptr_array_insert_after(struct ptr_array *array, int i, void *elem);
void *ptr_array_pop(struct ptr_array *array);


#endif
