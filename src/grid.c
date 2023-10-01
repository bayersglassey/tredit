#include <stddef.h>

#include "grid.h"


struct edge *gridloc_get_edge(struct gridlocation *gridloc) {
    struct grid *grid = gridloc->grid;
    int rot = clamp_rot(gridloc->loc.rot);
    struct position *pos = &gridloc->loc.pos;
    int index;
    switch (rot) {
    case 0:
        index = get_index(grid->gridpair, pos->x + 1, pos->y);
        return index < 0? NULL: &grid->edges_v[index];
    case 1:
        index = get_index(grid->gridpair, pos->x, pos->y - 1);
        return index < 0? NULL: &grid->edges_h[index];
    case 2:
        index = get_index(grid->gridpair, pos->x - 1, pos->y);
        return index < 0? NULL: &grid->edges_v[index];
    default:
        index = get_index(grid->gridpair, pos->x, pos->y + 1);
        return index < 0? NULL: &grid->edges_h[index];
    }
}


struct gridlocation *gridloc_forward(struct gridlocation *gridloc) {
    /* Attempts to move 1 tile forwards, modifying gridloc with the new
    grid & location.
    Returns gridloc if successful (i.e. if it was possible to move forwards),
    else NULL.

        TODO: determine whether this algorithm can ever result in an infinite
        loop, and if so, detect it & return NULL.

        TODO: determine whether this algorithm can ever modify gridloc, yet
        return NULL.
        If so, use actual recursion instead, and return a new struct instance
        instead of a pointer?..

    */
restart:
    ;
    struct location *loc = &gridloc->loc;
    struct edge *edge = gridloc_get_edge(gridloc);
    struct connection *conn = edge? edge->conn: NULL;
    if (conn) {
        /* Move along a connection */
        if (conn->grid1 == gridloc->grid) {
            gridloc->grid = conn->grid2;
            add_loc(loc, &conn->loc);
        } else {
            gridloc->grid = conn->grid1;
            sub_loc(loc, &conn->loc);
        }
        return gridloc;
    }

    int rot = clamp_rot(loc->rot);
    struct position *pos = &loc->pos;
    struct grid *grid= gridloc->grid;
    struct grid *other_grid = get_other_grid(grid);
    int x = pos->x;
    int y = pos->y;
    int x2 = x;
    int y2 = y;
    switch (rot) {
    case 0:
        x++; break;
    case 1:
        y--; break;
    case 2:
        x--; break;
    default:
        y++; break;
    }

    int tile_i = get_tile_i(grid, x2, y2);
    if (tile_i < 0) {
        /* Moving towards edge of grid, or a hole (tile with i < 0) */
        if (other_grid) {
            /* Flipping over the edge of the grid */
            pos->x = x2;
            pos->y = y2;
            loc->rot += 2;
            gridloc->grid = other_grid;
            goto restart; /* poor man's tail recursion */
        } else{
            /* Can't move forward! */
            return NULL;
        }
    }

    /* Moving along the grid normally */
    pos->x = x2;
    pos->y = y2;
    return gridloc;
}
