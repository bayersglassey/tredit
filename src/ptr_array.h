#ifndef _PTR_ARRAY_H_
#define _PTR_ARRAY_H_


struct ptr_array {
    int size;
    int len;
    void **elems;
};


void ptr_array_cleanup(struct ptr_array *array);
int ptr_array_add(struct ptr_array *array, void *elem);
void *ptr_array_pop(struct ptr_array *array);


#endif
