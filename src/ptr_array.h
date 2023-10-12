#ifndef _PTR_ARRAY_H_
#define _PTR_ARRAY_H_


struct ptr_array {
    int size;
    int len;
    void **elems;
};


int ptr_array_add(struct ptr_array *array, void *elem);


#endif
