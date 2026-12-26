/* World -- ported from the C# World.cs. Same 200x80 layout, same
 * generation shape (noise terrain, ore veins, caves, trees, water),
 * reimplemented with a small deterministic C PRNG instead of
 * System.Random (no bit-exact parity needed or attempted -- this is a
 * fresh rewrite, not a save-compatible port; see world.c's own PRNG
 * comment). */
#ifndef ANETCRAFT_WORLD_H
#define ANETCRAFT_WORLD_H

#define WORLD_W 200
#define WORLD_H 80
#define WORLD_SURFACE 26

typedef struct {
    int seed;
    unsigned char data[WORLD_W * WORLD_H];
    /* Per-cell mining-damage tick counter, parallel array (not a
     * sparse map like the C# Dictionary<string,int> -- the world is
     * only 16,000 cells, so a flat byte array is simpler and just as
     * cheap). Reset to 0 by ac_world_set(). */
    unsigned char dmg[WORLD_W * WORLD_H];
    /* Cached surface height per column, computed once at generation
     * time -- used by world-gen itself and later by spawn placement. */
    int heights[WORLD_W];
} AcWorld;

void ac_world_generate(AcWorld *w, int seed); /* seed<0 = time-based random */
int  ac_world_get(const AcWorld *w, int x, int y);
void ac_world_set(AcWorld *w, int x, int y, int block_id);
int  ac_world_solid(const AcWorld *w, int x, int y);
int  ac_world_damage(const AcWorld *w, int x, int y);
void ac_world_set_damage(AcWorld *w, int x, int y, int dmg);

#endif /* ANETCRAFT_WORLD_H */
