/* ANetCRAFT -- blocks, items and recipes. */
#ifndef AC_ITEMS_H
#define AC_ITEMS_H
#include "term.h"

enum {
    B_AIR, B_GRASS, B_DIRT, B_STONE, B_COBBLE, B_LOG, B_LEAVES, B_PLANKS, B_SAND, B_GRAVEL,
    B_COAL_ORE, B_IRON_ORE, B_GOLD_ORE, B_DIAMOND_ORE, B_WATER, B_LAVA, B_TORCH, B_TABLE, B_BEDROCK, B_GLASS,
    B_FURNACE, B_CHEST, B_LADDER, B_DOOR, B_DOOR_OPEN, B_BED, B_SNOW, B_ICE, B_CACTUS, B_TALL_GRASS,
    B_FLOWER, B_FARMLAND, B_WHEAT, B_OBSIDIAN, B_BRICK, B_WOOL, B_SAPLING, B_MUSHROOM, B_CRYSTAL, B_SANDSTONE,
    B_COUNT,
    I_FIRST = 64,
    I_COAL = I_FIRST, I_IRON, I_GOLD, I_DIAMOND, I_STICK, I_MEAT, I_STEAK, I_BONE, I_APPLE, I_SEEDS,
    I_WHEAT, I_BREAD, I_STRING, I_BOW, I_ARROW, I_BUCKET, I_WATER_BUCKET, I_LAVA_BUCKET, I_POWDER, I_STEW,
    I_PICK_WOOD, I_PICK_STONE, I_PICK_IRON, I_PICK_DIAMOND,
    I_AXE_WOOD, I_AXE_STONE, I_AXE_IRON, I_AXE_DIAMOND,
    I_SHOVEL_WOOD, I_SHOVEL_STONE, I_SHOVEL_IRON, I_SHOVEL_DIAMOND,
    I_SWORD_WOOD, I_SWORD_STONE, I_SWORD_IRON, I_SWORD_DIAMOND,
    I_HOE, I_ARMOR_IRON, I_ARMOR_GOLD, I_ARMOR_DIAMOND, I_TROPHY,
    I_END
};
enum { TOOL_NONE, TOOL_PICK, TOOL_AXE, TOOL_SHOVEL, TOOL_SWORD };

enum { BF_SOLID = 1, BF_OPAQUE = 2, BF_FALLS = 4, BF_FLUID = 8, BF_PLANT = 16, BF_USE = 32, BF_CLIMB = 64 };
typedef struct {
    const char *name;
    float hard;                     /* seconds with bare hands; below 0 never */
    unsigned char tool, tier;       /* what is quick on it; the pick tier it takes to get anything (0 any) */
    unsigned char drop;             /* 0 nothing */
    unsigned char flags, glow;      /* BF_*; light given off, 0-15 */
    unsigned char ch[2];            /* 16 colors: its two characters, and their colors */
    unsigned char attr;
    unsigned char rgb[2][3];        /* its two shades */
} Block;
extern const Block BLOCK[B_COUNT];

const char *item_name(int id);
unsigned char item_char(int id);
int   item_color(int id);           /* DOS color */
int   item_stack(int id);           /* how many to a slot */
int   item_tool(int id, int *tier); /* TOOL_*; tier 1 wood .. 4 diamond */
int   item_food(int id);
int   item_armor(int id);           /* percent of a blow it stops */
int   item_damage(int id);          /* what a hit with it does */
int   item_is_block(int id);        /* can be placed */
float mine_seconds(int held, int block, int *gives);

enum { ST_NONE, ST_TABLE, ST_FURNACE };
typedef struct { unsigned char out, n, station; struct { unsigned char id, n; } in[3]; } Recipe;
extern const Recipe RECIPE[];
extern const int RECIPES;
#endif
