#include "../include/blockdefs.h"
#include <string.h>

/* name, ch, fg, bg, bold, hard, drop, trans */
const AcBlockDef AC_BLK[AC_NUM_BLOCKS] = {
    /* 0  air       */ { "air",       ' ', 0,  -1, 0, 0,   0,  1 },
    /* 1  grass     */ { "grass",     '\xDF', 32, 33, 1, 1,   2,  0 },
    /* 2  dirt      */ { "dirt",      '\xB2', 33, 40, 0, 1,   2,  0 },
    /* 3  stone     */ { "stone",     '\xB1', 37, 40, 0, 4,   4,  0 },
    /* 4  cobble    */ { "cobble",    '\xB0', 30, 40, 1, 3,   4,  0 },
    /* 5  log       */ { "log",       '\xBA', 33, 40, 1, 2,   5,  0 },
    /* 6  leaves    */ { "leaves",    '\xB2', 32, 40, 0, 1,   0,  1 },
    /* 7  planks    */ { "planks",    '\xB0', 33, 40, 0, 2,   7,  0 },
    /* 8  sand      */ { "sand",      '\xB0', 33, 43, 1, 1,   8,  0 },
    /* 9  gravel    */ { "gravel",    '\xB2', 37, 40, 0, 1,   9,  0 },
    /* Ore/torch glyphs deliberately avoid CP437's 0x00-0x1F range
     * (diamond-suit '\x04', up-arrow '\x18', etc look fine on a raw
     * DOS-console-style CP437 terminal, but that whole range is the
     * C0 control-code range almost everywhere else -- confirmed via a
     * real PTY test where the original choices rendered as invisible
     * control bytes instead of glyphs on a modern terminal). Using
     * plain ASCII '*'/'!' in the printable 0x20-0x7E range instead,
     * which renders identically everywhere. */
    /* 10 coal_ore  */ { "coal_ore",  '*',    30, 37, 0, 5,   30, 0 },
    /* 11 iron_ore  */ { "iron_ore",  '*',    33, 37, 0, 6,   31, 0 },
    /* 12 gold_ore  */ { "gold_ore",  '*',    33, 37, 1, 7,   32, 0 },
    /* 13 dia_ore   */ { "dia_ore",   '*',    36, 37, 1, 9,   33, 0 },
    /* 14 water     */ { "water",     '\xF7', 34, 34, 1, 0,   0,  1 },
    /* 15 lava      */ { "lava",      '\xF7', 33, 31, 1, 0,   0,  0 },
    /* 16 torch     */ { "torch",     '!',    33, -1, 1, 0,   16, 1 },
    /* 17 craft_tbl */ { "craft_tbl", '\xDB', 33, 40, 0, 2,   17, 0 },
    /* 18 bedrock   */ { "bedrock",   '\xB2', 30, 30, 0, 999, 0,  0 },
    /* 19 glass     */ { "glass",     '\xB0', 36, -1, 1, 2,   19, 1 },
};

int ac_block_solid(int id) {
    if (id < 0 || id >= AC_NUM_BLOCKS) return 0;
    return id != BLK_AIR && !AC_BLK[id].trans;
}

static const struct { int id; const char *name; } ITEM_NAMES[] = {
    { ITEM_COAL,         "Coal" },
    { ITEM_IRON_INGOT,   "Iron Ingot" },
    { ITEM_GOLD_INGOT,   "Gold Ingot" },
    { ITEM_DIAMOND,      "Diamond" },
    { ITEM_WOOD_PICK,    "Wood Pick" },
    { ITEM_STONE_PICK,   "Stone Pick" },
    { ITEM_IRON_PICK,    "Iron Pick" },
    { ITEM_DIAMOND_PICK, "Diamond Pick" },
    { ITEM_WOOD_AXE,     "Wood Axe" },
    { ITEM_STONE_AXE,    "Stone Axe" },
    { ITEM_IRON_AXE,     "Iron Axe" },
    { ITEM_WOOD_SHOVEL,  "Wood Shovel" },
    { ITEM_STONE_SHOVEL, "Stone Shovel" },
    { ITEM_STICK,        "Stick" },
    { ITEM_MEAT,         "Meat" },
    { ITEM_BONE,         "Bone" },
    { ITEM_APPLE,        "Apple" },
    { ITEM_WOOD_SWORD,   "Wood Sword" },
    { ITEM_STONE_SWORD,  "Stone Sword" },
    { ITEM_IRON_SWORD,   "Iron Sword" },
    { ITEM_DIAMOND_SWORD,"Diamond Sword" },
};
#define N_ITEM_NAMES (int)(sizeof(ITEM_NAMES) / sizeof(ITEM_NAMES[0]))

const char *ac_item_name(int id) {
    int i;
    for (i = 0; i < N_ITEM_NAMES; i++)
        if (ITEM_NAMES[i].id == id) return ITEM_NAMES[i].name;
    if (id >= 0 && id < AC_NUM_BLOCKS) return AC_BLK[id].name;
    return "???";
}

char ac_item_char(int id) {
    if (id == 0) return ' ';
    if (id >= 0 && id < AC_NUM_BLOCKS) return AC_BLK[id].ch;
    switch (id) {
        case ITEM_WOOD_PICK: case ITEM_STONE_PICK:
        case ITEM_IRON_PICK: case ITEM_DIAMOND_PICK: return '\xF0'; /* identity */
        case ITEM_WOOD_AXE:  case ITEM_STONE_AXE:  case ITEM_IRON_AXE: return '/';
        case ITEM_WOOD_SHOVEL: case ITEM_STONE_SHOVEL: return '/';
        case ITEM_STICK: return '|';
        case ITEM_COAL: return '*';
        case ITEM_DIAMOND: return '\xFE'; /* solid square, matches the original glyph */
        case ITEM_MEAT: return '%';
        case ITEM_BONE: return '!';
        case ITEM_APPLE: return '@';
        case ITEM_WOOD_SWORD: case ITEM_STONE_SWORD:
        case ITEM_IRON_SWORD: case ITEM_DIAMOND_SWORD: return '/';
        default: return '?';
    }
}

float ac_tool_speed(int tool_id, int block_id) {
    switch (tool_id) {
        case ITEM_WOOD_PICK:
            switch (block_id) {
                case BLK_STONE: case BLK_COAL_ORE: case BLK_COBBLE: return 2.5f;
                case BLK_IRON_ORE: return 2.0f;
            }
            break;
        case ITEM_STONE_PICK:
            switch (block_id) {
                case BLK_STONE: case BLK_COAL_ORE: case BLK_COBBLE: return 5.0f;
                case BLK_IRON_ORE: return 4.0f;
                case BLK_GOLD_ORE: return 3.0f;
            }
            break;
        case ITEM_IRON_PICK:
            switch (block_id) {
                case BLK_STONE: case BLK_COAL_ORE: case BLK_COBBLE: return 10.0f;
                case BLK_IRON_ORE: return 8.0f;
                case BLK_GOLD_ORE: return 6.0f;
                case BLK_DIA_ORE: return 3.0f;
            }
            break;
        case ITEM_DIAMOND_PICK:
            switch (block_id) {
                case BLK_STONE: case BLK_COAL_ORE: case BLK_COBBLE: return 20.0f;
                case BLK_IRON_ORE: return 16.0f;
                case BLK_GOLD_ORE: return 12.0f;
                case BLK_DIA_ORE: return 8.0f;
            }
            break;
        case ITEM_WOOD_AXE:
            switch (block_id) {
                case BLK_LOG: return 3.0f;
                case BLK_LEAVES: return 2.0f;
                case BLK_PLANKS: return 3.0f;
            }
            break;
        case ITEM_STONE_AXE:
            switch (block_id) {
                case BLK_LOG: return 6.0f;
                case BLK_LEAVES: return 4.0f;
                case BLK_PLANKS: return 6.0f;
            }
            break;
        case ITEM_IRON_AXE:
            switch (block_id) {
                case BLK_LOG: return 12.0f;
                case BLK_LEAVES: return 8.0f;
                case BLK_PLANKS: return 12.0f;
            }
            break;
        case ITEM_WOOD_SHOVEL:
            switch (block_id) {
                case BLK_DIRT: case BLK_GRASS: case BLK_SAND: case BLK_GRAVEL: return 3.0f;
            }
            break;
        case ITEM_STONE_SHOVEL:
            switch (block_id) {
                case BLK_DIRT: case BLK_GRASS: case BLK_SAND: case BLK_GRAVEL: return 6.0f;
            }
            break;
    }
    return 0.0f;
}

int ac_sword_damage(int item_id) {
    switch (item_id) {
        case ITEM_WOOD_SWORD: return 3;
        case ITEM_STONE_SWORD: return 5;
        case ITEM_IRON_SWORD: return 7;
        case ITEM_DIAMOND_SWORD: return 11;
        default: return 0;
    }
}

int ac_food_heal(int item_id) {
    switch (item_id) {
        case ITEM_MEAT: return 6;
        case ITEM_APPLE: return 3;
        default: return 0;
    }
}

const AcRecipe AC_RECIPES[AC_NUM_RECIPES] = {
    { BLK_PLANKS,       4, {{BLK_LOG,1},{0,0}},              1, 0 },
    { ITEM_STICK,       4, {{BLK_PLANKS,2},{0,0}},           1, 0 },
    { BLK_CRAFT_TBL,    1, {{BLK_PLANKS,4},{0,0}},           1, 0 },
    { BLK_TORCH,        4, {{ITEM_COAL,1},{ITEM_STICK,1}},   2, 0 },
    { BLK_GLASS,        1, {{BLK_SAND,1},{0,0}},             1, 1 },
    { ITEM_WOOD_PICK,   1, {{BLK_PLANKS,3},{ITEM_STICK,2}},  2, 1 },
    { ITEM_STONE_PICK,  1, {{BLK_COBBLE,3},{ITEM_STICK,2}},  2, 1 },
    { ITEM_IRON_PICK,   1, {{ITEM_IRON_INGOT,3},{ITEM_STICK,2}}, 2, 1 },
    { ITEM_DIAMOND_PICK,1, {{ITEM_DIAMOND,3},{ITEM_STICK,2}}, 2, 1 },
    { ITEM_WOOD_AXE,    1, {{BLK_PLANKS,2},{ITEM_STICK,2}},  2, 1 },
    { ITEM_STONE_AXE,   1, {{BLK_COBBLE,2},{ITEM_STICK,2}},  2, 1 },
    { ITEM_IRON_AXE,    1, {{ITEM_IRON_INGOT,2},{ITEM_STICK,2}}, 2, 1 },
    { ITEM_WOOD_SHOVEL, 1, {{BLK_PLANKS,1},{ITEM_STICK,2}},  2, 1 },
    { ITEM_STONE_SHOVEL,1, {{BLK_COBBLE,1},{ITEM_STICK,2}},  2, 1 },
    { ITEM_WOOD_SWORD,  1, {{BLK_PLANKS,2},{ITEM_STICK,1}},  2, 1 },
    { ITEM_STONE_SWORD, 1, {{BLK_COBBLE,2},{ITEM_STICK,1}},  2, 1 },
    { ITEM_IRON_SWORD,  1, {{ITEM_IRON_INGOT,2},{ITEM_STICK,1}}, 2, 1 },
    { ITEM_DIAMOND_SWORD,1,{{ITEM_DIAMOND,2},{ITEM_STICK,1}}, 2, 1 },
};
