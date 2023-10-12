#ifndef _STRINGSTORE_H_
#define _STRINGSTORE_H_

#include "ptr_array.h"


struct stringstore_entry {
    char *data;
};


struct stringstore {
    struct ptr_array entries; /* struct stringstore_entry */
};


const char *stringstore_add(struct stringstore *store, char *data);
const char *stringstore_add_copy(struct stringstore *store, const char *data);

#endif
