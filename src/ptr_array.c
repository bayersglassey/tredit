#include <stdio.h>
#include <stdlib.h>

#include "ptr_array.h"


#define PTR_ARRAY_RESIZE_AMOUNT 8


void ptr_array_clear(struct ptr_array *array) {
    array->len = 0;
}


void ptr_array_cleanup(struct ptr_array *array) {
    free(array->elems);
}


int ptr_array_resize(struct ptr_array *array, int new_size) {
    /* Resizes array's underlying storage to indicated size.
    Silently refuses to resize to less than array->len.
    Returns 0 on success, 1 otherwise. */
    if (new_size < array->len) return 0;
    void **new_elems = realloc(array->elems, sizeof(*new_elems) * new_size);
    if (!new_elems) {
        perror(__func__);
        fprintf(stderr, "Couldn't resize array elems %p from %i to %i\n",
            array->elems, array->size, new_size);
        return 1;
    }
    array->elems = new_elems;
    array->size = new_size;
    return 0;
}


int ptr_array_append(struct ptr_array *array, void *elem) {
    if (array->len >= array->size) {
        if (ptr_array_resize(array, array->size + PTR_ARRAY_RESIZE_AMOUNT)) return 1;
    }
    array->elems[array->len++] = elem;
    return 0;
}


int ptr_array_insert_before(struct ptr_array *array, int i, void *elem) {
    if (i < 0 || i > array->len) {
        fprintf(stderr, "Can't insert before %i (out of bounds)\n", i);
        return 1;
    }
    if (array->len >= array->size) {
        if (ptr_array_resize(array, array->size + PTR_ARRAY_RESIZE_AMOUNT)) return 1;
    }
    array->len++;
    for (int j = array->len - 1; j > i; j--) {
        array->elems[j] = array->elems[j - 1];
    }
    array->elems[i] = elem;
    return 0;
}


int ptr_array_insert_after(struct ptr_array *array, int i, void *elem) {
    return ptr_array_insert_before(array, i + 1, elem);
}


void *ptr_array_pop(struct ptr_array *array) {
    if (!array->len) return NULL;
    void *elem = array->elems[array->len - 1];
    array->len--;
    return elem;
}
