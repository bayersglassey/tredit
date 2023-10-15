#ifndef _PTR_MAP_H_
#define _PTR_MAP_H_

#include "ptr_array.h"


struct ptr_map_entry {
    const char *name;
    void *value;
};


struct ptr_map {
    struct ptr_array entries; /* struct ptr_map_entry */
};


void ptr_map_cleanup(struct ptr_map *map);
void *ptr_map_get(struct ptr_map *map, const char *name);
void *ptr_map_get_i(struct ptr_map *map, int i);
const char *ptr_map_get_name_i(struct ptr_map *map, int i);
int ptr_map_set(struct ptr_map *map, const char *name, void *value);


#endif
