#ifndef _GRID_H_
#define _GRID_H_

#include "ptr_array.h"


struct position;
struct location;
struct gridlocation;
struct gridpair;
struct grid;
struct edge;
struct connection;
struct tile;
struct tileset;
struct image;
struct object;


struct position {
    int x;
    int y;
};


struct location {
    struct position pos;
    int rot;
};


struct gridlocation {
    struct grid *grid; /* weakref */
    struct location loc;
};


struct gridpair {
    int w;
    int h;
    struct grid *grid1;
    struct grid *grid2; /* optional */
};


struct grid {
    struct gridpair *gridpair; /* weakref */
    struct tileset *tileset; /* weakref */
    struct tile *tiles; /* w*h */
    struct edge *edges_v; /* w*h */
    struct edge *edges_h; /* w*h */
};


struct tile {
    int i; /* index into tileset->images, or -1 for a hole */
    struct ptr_array objects; /* array of struct object */
};


struct edge {
    struct connection *conn; /* optional */
};


struct connection {
    struct grid *grid1; /* weakref */
    struct grid *grid2; /* weakref */
    struct location loc;
};


struct tileset {
    /* TODO */
    struct ptr_array images; /* array of struct image */
};


struct image {
    /* TODO */
    int dummy;
};


struct object {
    /* TODO */
    int dummy;
};


static void add_pos(struct position *pos1, struct position *pos2) {
    pos1->x += pos2->x;
    pos1->y += pos2->y;
}


static void sub_pos(struct position *pos1, struct position *pos2) {
    pos1->x -= pos2->x;
    pos1->y -= pos2->y;
}


static void add_loc(struct location *loc1, struct location *loc2) {
    loc1->rot += loc2->rot;
    add_pos(&loc1->pos, &loc2->pos);
}


static void sub_loc(struct location *loc1, struct location *loc2) {
    loc1->rot -= loc2->rot;
    sub_pos(&loc1->pos, &loc2->pos);
}


static int clamp_rot(int rot) {
    while (rot < 0) rot += 4;
    while (rot >= 4) rot -= 4;
    return rot;
}


static int get_index(struct gridpair *gridpair, int x, int y) {
    /* Returns -1 if out of bounds, else an index into any of grid's
    tiles/edges_v/edges_h fields */
    int w = gridpair->w;
    int h = gridpair->h;
    if (x < 0 || x >= w || y < 0 || y >= h) return -1;
    return gridpair->w * y + x;
}


static struct tile *get_tile(struct grid *grid, int x, int y) {
    int index = get_index(grid->gridpair, x, y);
    if (index < 0) return NULL;
    return &grid->tiles[index];
}


static int get_tile_i(struct grid *grid, int x, int y) {
    struct tile *tile = get_tile(grid, x, y);
    return tile? tile->i: -1;
}


static struct grid *get_other_grid(struct grid *grid) {
    struct gridpair *gridpair = grid->gridpair;
    return gridpair->grid1 == grid? gridpair->grid2: gridpair->grid1;
}


#endif
