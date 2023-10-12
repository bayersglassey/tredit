
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#include "stringstore.h"



static struct stringstore_entry *_stringstore_get_entry(struct stringstore *store, const char *data) {
    for (int i = 0; i < store->entries.len; i++) {
        struct stringstore_entry *entry = store->entries.elems[i];
        if (!strcmp(entry->data, data)) return entry;
    }
    return NULL;
}


static struct stringstore_entry *_stringstore_add_entry(struct stringstore *store, char *data) {
    struct stringstore_entry *entry = malloc(sizeof(*entry));
    if (!entry) {
        perror(__func__);
        fprintf(stderr, "Couldn't add entry to store %p with data: \"%s\"\n",
            store,
            data);
        return NULL;
    }
    if (ptr_array_add(&store->entries, entry)) {
        free(entry);
        fprintf(stderr, "Couldn't add entry to store %p with data: \"%s\"\n",
            store,
            data);
        return NULL;
    }
    return entry;
}


const char *stringstore_add(struct stringstore *store, char *data) {
    /* Adds the given string to the store.
    The store takes ownership of the string, and may even free it! */
    struct stringstore_entry *entry = _stringstore_get_entry(store, data);
    if (entry) {
        /* we already had an entry whose data is the same as what we were
        given, so we'll continue to use the existing entry, and free the
        data we were given */
        free(data);
    } else {
        entry = _stringstore_add_entry(store, data);
        if (!entry) {
            fprintf(stderr, "Couldn't add string to store %p: \"%s\"\n",
                store,
                data);
            return NULL;
        }
    }
    return entry->data;
}


const char *stringstore_add_copy(struct stringstore *store, const char *data) {
    struct stringstore_entry *entry = _stringstore_get_entry(store, data);
    if (entry) {
        /* we already had an entry whose data is the same as what we were
        given, so we'll continue to use the existing entry */
    } else {
        size_t data_len = strlen(data);
        char *data_copy = malloc(sizeof(data_len) + 1);
        if (!data_copy) {
            perror(__func__);
            fprintf(stderr, "Couldn't add copy of string to store %p: \"%s\"\n",
                store,
                data);
            return NULL;
        }
        strcpy(data_copy, data);
        entry = _stringstore_add_entry(store, data_copy);
        if (!entry) {
            free(data_copy);
            fprintf(stderr, "Couldn't add copy of string to store %p: \"%s\"\n",
                store,
                data);
            return NULL;
        }
    }
    return entry->data;
}
