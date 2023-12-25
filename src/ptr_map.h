#ifndef _PTR_MAP_H_
#define _PTR_MAP_H_

#include <stdbool.h>

#include "ptr_array.h"


struct ptr_map_entry {
    const char *name;
    void *value;
};


struct ptr_map {
    struct ptr_array entries; /* struct ptr_map_entry */
};


struct ptr_map_entry *ptr_map_get_entry(struct ptr_map *map, const char *name);
void ptr_map_clear(struct ptr_map *map);
void ptr_map_cleanup(struct ptr_map *map);
int ptr_map_indexof(struct ptr_map *map, const char *name);
bool ptr_map_has(struct ptr_map *map, const char *name);
void *ptr_map_get(struct ptr_map *map, const char *name);
void *ptr_map_get_i(struct ptr_map *map, int i);
void ptr_map_set_i(struct ptr_map *map, int i, void *value);
const char *ptr_map_get_name_i(struct ptr_map *map, int i);
void ptr_map_get_entry_i(struct ptr_map *map, int i, const char **name_ptr, void **value_ptr);
int ptr_map_set(struct ptr_map *map, const char *name, void *value);


#endif
