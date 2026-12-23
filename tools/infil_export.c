/* `make infil-export SEEDS="seed:level ..."` (docs/EDITOR_SPEC.md D46): writes the maze st_generate
 * builds for each seed and level as a format-1 level (D12) to data/maps/infil/gen_<seed>_<level>.json,
 * so the team can start from it in the editor. Always the procedural maze (st_generate_maze), never a
 * template. Positions go back to tiles: guards and waypoints to the tile they stand on, cameras to the
 * floor tile under them with the sweep centre in whole degrees. Host tool, plain C. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "stealth/stealth.h"
#include "combat/ai.h"

static const char *const k_mission[3] = {"codes", "rescue", "data"};
static const char *const k_obj[6] = {"terminal", "vault", "hostage", "server", "keycard", "cache"};

static void tile(float x, float y, int *tx, int *ty) {
    if (!st_tile_of(x, y, tx, ty)) { *tx = 1; *ty = 1; }
}

static int export_one(uint32_t seed, int level, const char *dir) {
    static StMap m;
    st_generate_maze(&m, seed, level);
    char path[512];
    snprintf(path, sizeof(path), "%s/gen_%u_%d.json", dir, (unsigned)seed, level);
    FILE *f = fopen(path, "w");
    if (!f) { perror(path); return 1; }
    int tx, ty;
    fprintf(f, "{\n  \"format\": 1,\n  \"name\": \"gen_%u_%d\",\n", (unsigned)seed, level);
    fprintf(f, "  \"levels\": [%d],\n  \"missions\": [\"%s\"],\n  \"weight\": 1,\n", level, k_mission[m.mission]);
    fprintf(f, "  \"tiles\": [\n");
    for (int y = 0; y < ST_TH; y++) {
        char row[ST_TW + 1];
        for (int x = 0; x < ST_TW; x++) {
            uint8_t t = m.t[y][x];
            int k = ST_KIND(t);
            row[x] = k == ST_WALL ? '#' : k == ST_DOOR_LOCKED ? 'D' : k == ST_EXIT ? 'E' : (t & ST_DARK) ? ',' : '.';
        }
        row[ST_TW] = 0;
        fprintf(f, "    \"%s\"%s\n", row, y + 1 < ST_TH ? "," : "");
    }
    fprintf(f, "  ],\n");
    tile(m.start_x, m.start_y, &tx, &ty);
    fprintf(f, "  \"start\": [%d, %d],\n  \"guards\": [", tx, ty);
    for (int i = 0; i < m.ng; i++) {
        const StGuardSpawn *g = &m.g[i];
        tile(g->x, g->y, &tx, &ty);
        fprintf(f, "%s\n    {\"kind\": \"%s\", \"at\": [%d, %d], \"route\": [", i ? "," : "",
                g->kind == AI_GUNSLINGER ? "gunslinger" : "punk", tx, ty);
        for (int w = 0; w < g->nwp; w++) {
            tile(g->wx[w], g->wy[w], &tx, &ty);
            fprintf(f, "%s[%d, %d]", w ? ", " : "", tx, ty);
        }
        fprintf(f, "]}");
    }
    fprintf(f, "%s],\n  \"cams\": [", m.ng ? "\n  " : "");
    for (int i = 0; i < m.ncam; i++) {
        tile(m.cam[i].x, m.cam[i].y, &tx, &ty);
        int deg = (int)lroundf(m.cam[i].base * 180.0f / 3.14159265f);
        deg = ((deg % 360) + 360) % 360;
        fprintf(f, "%s\n    {\"at\": [%d, %d], \"dir\": %d}", i ? "," : "", tx, ty, deg);
    }
    fprintf(f, "%s],\n  \"objectives\": [", m.ncam ? "\n  " : "");
    for (int i = 0; i < m.nobj; i++) {
        tile(m.obj[i].x, m.obj[i].y, &tx, &ty);
        fprintf(f, "%s\n    {\"kind\": \"%s\", \"at\": [%d, %d]}", i ? "," : "", k_obj[m.obj[i].kind], tx, ty);
    }
    fprintf(f, "%s],\n  \"note\": \"exported from st_generate seed %u level %d (make infil-export)\"\n}\n",
            m.nobj ? "\n  " : "", (unsigned)seed, level);
    fclose(f);
    printf("written: %s (%s, %d guards, %d cameras)\n", path, k_mission[m.mission], m.ng, m.ncam);
    return 0;
}

int main(int argc, char **argv) {
    const char *dir = "data/maps/infil";
    int bad = 0, n = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-o") && i + 1 < argc) { dir = argv[++i]; continue; }
        char *colon = strchr(argv[i], ':');
        unsigned long seed = strtoul(argv[i], 0, 0);
        int level = colon ? atoi(colon + 1) : 0;
        if (level < 0 || level >= ST_LEVELS) { fprintf(stderr, "%s: level must be 0..%d\n", argv[i], ST_LEVELS - 1); bad++; continue; }
        bad += export_one((uint32_t)seed, level, dir);
        n++;
    }
    if (!n && !bad) fprintf(stderr, "usage: make infil-export SEEDS=\"seed:level ...\"  (writes data/maps/infil/gen_<seed>_<level>.json)\n");
    return bad || !n;
}
