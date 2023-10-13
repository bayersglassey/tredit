#ifndef _STRINGSTORE_H_
#define _STRINGSTORE_H_

#include "ptr_array.h"


struct stringstore_entry {
    char *data;
};


struct stringstore {
    struct ptr_array entries; /* struct stringstore_entry */
};


void stringstore_cleanup(struct stringstore *store);
const char *stringstore_add(struct stringstore *store, char *data);
const char *stringstore_add_copy(struct stringstore *store, const char *data);
const char *stringstore_add_copy_len(struct stringstore *store, const char *data, size_t len);

#endif
