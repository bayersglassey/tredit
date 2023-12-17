#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ptr_map.h"


static struct ptr_map_entry *ptr_map_get_entry(struct ptr_map *map, const char *name) {
    for (int i = 0; i < map->entries.len; i++) {
        struct ptr_map_entry *entry = map->entries.elems[i];
        if (entry->name == name || !strcmp(entry->name, name)) return entry;
    }
    return NULL;
}

void ptr_map_cleanup(struct ptr_map *map) {
    for (int i = 0; i < map->entries.len; i++) {
        struct ptr_map_entry *entry = map->entries.elems[i];
        free(entry);
    }
    ptr_array_cleanup(&map->entries);
}

int ptr_map_indexof(struct ptr_map *map, const char *name) {
    for (int i = 0; i < map->entries.len; i++) {
        struct ptr_map_entry *entry = map->entries.elems[i];
        if (entry->name == name || !strcmp(entry->name, name)) return i;
    }
    return -1;
}

bool ptr_map_has(struct ptr_map *map, const char *name) {
    return ptr_map_get_entry(map, name);
}

void *ptr_map_get(struct ptr_map *map, const char *name) {
    struct ptr_map_entry *entry = ptr_map_get_entry(map, name);
    return entry? entry->value: NULL;
}

void *ptr_map_get_i(struct ptr_map *map, int i) {
    struct ptr_map_entry *entry = map->entries.elems[i];
    return entry->value;
}

void ptr_map_set_i(struct ptr_map *map, int i, void *value) {
    struct ptr_map_entry *entry = map->entries.elems[i];
    entry->value = value;
}

const char *ptr_map_get_name_i(struct ptr_map *map, int i) {
    struct ptr_map_entry *entry = map->entries.elems[i];
    return entry->name;
}

void ptr_map_get_entry_i(struct ptr_map *map, int i, const char **name_ptr, void **value_ptr) {
    struct ptr_map_entry *entry = map->entries.elems[i];
    *name_ptr = entry->name;
    *value_ptr = entry->value;
}

int ptr_map_set(struct ptr_map *map, const char *name, void *value) {
    {
        /* look for existing entry */
        struct ptr_map_entry *entry = ptr_map_get_entry(map, name);
        if (entry) {
            entry->value = value;
            return 0;
        }
    }
    struct ptr_map_entry *entry = malloc(sizeof(*entry));
    if (!entry) {
        perror(__func__);
        fprintf(stderr, "Couldn't add entry with name \"%s\" to map %p\n",
            name, map);
        return 1;
    }
    entry->name = name;
    entry->value = value;
    if (ptr_array_append(&map->entries, entry)) {
        free(entry);
        fprintf(stderr, "Couldn't add entry with name \"%s\" to map %p\n",
            name, map);
        return 1;
    }
    return 0;
}
