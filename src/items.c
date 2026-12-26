/* ANetCRAFT -- blocks, items and recipes.  See items.h. */
#include "items.h"

#define S  BF_SOLID
#define SO (BF_SOLID | BF_OPAQUE)
#define P  BF_PLANT
/* name, seconds, tool, tier, drop, flags, glow, characters, attr, shades */
const Block BLOCK[B_COUNT] = {
    [B_AIR]         = { "Air",          0,    0, 0, 0, 0, 0,                          { ' ', ' ' },   ATTR(GRAY, BLACK),    { { 0, 0, 0 }, { 0, 0, 0 } } },
    [B_GRASS]       = { "Grass",        0.9f, TOOL_SHOVEL, 0, B_DIRT, SO, 0,          { 0xDF, 0xDF }, ATTR(LGREEN, BROWN),  { { 92, 168, 60 }, { 128, 88, 54 } } },
    [B_DIRT]        = { "Dirt",         0.75f, TOOL_SHOVEL, 0, B_DIRT, SO, 0,         { 0xB1, 0xB1 }, ATTR(BROWN, BLACK),   { { 134, 94, 60 }, { 116, 80, 50 } } },
    [B_STONE]       = { "Stone",        4.5f,   TOOL_PICK, 1, B_COBBLE, SO, 0,          { 0xB1, 0xB1 }, ATTR(GRAY, BLACK),    { { 122, 124, 128 }, { 106, 108, 113 } } },
    [B_COBBLE]      = { "Cobblestone",  4.5f,   TOOL_PICK, 1, B_COBBLE, SO, 0,          { 0xB0, 0xB2 }, ATTR(GRAY, BLACK),    { { 134, 134, 134 }, { 88, 88, 90 } } },
    [B_LOG]         = { "Log",          1.6f,   TOOL_AXE, 0, B_LOG, SO, 0,              { 0xBA, 0xBA }, ATTR(BROWN, BLACK),   { { 110, 80, 46 }, { 84, 60, 34 } } },
    [B_LEAVES]      = { "Leaves",       0.4f, TOOL_AXE, 0, 0, 0, 0,                   { 0xB2, 0xB1 }, ATTR(GREEN, BLACK),   { { 54, 124, 44 }, { 40, 98, 34 } } },
    [B_PLANKS]      = { "Planks",       1.5f, TOOL_AXE, 0, B_PLANKS, SO, 0,           { 0xCD, 0xCD }, ATTR(YELLOW, BROWN),  { { 180, 142, 88 }, { 156, 120, 72 } } },
    [B_SAND]        = { "Sand",         0.75f, TOOL_SHOVEL, 0, B_SAND, SO | BF_FALLS, 0, { 0xB1, 0xB1 }, ATTR(YELLOW, BROWN), { { 222, 206, 148 }, { 208, 190, 132 } } },
    [B_GRAVEL]      = { "Gravel",       0.9f, TOOL_SHOVEL, 0, B_GRAVEL, SO | BF_FALLS, 0, { 0xB2, 0xB0 }, ATTR(GRAY, BLACK), { { 136, 128, 124 }, { 106, 100, 98 } } },
    [B_COAL_ORE]    = { "Coal Ore",     9,    TOOL_PICK, 1, I_COAL, SO, 0,            { '*', 0xB1 },  ATTR(BLACK, GRAY),    { { 112, 114, 118 }, { 34, 34, 38 } } },
    [B_IRON_ORE]    = { "Iron Ore",     9,    TOOL_PICK, 2, B_IRON_ORE, SO, 0,        { '*', 0xB1 },  ATTR(BROWN, GRAY),    { { 118, 118, 122 }, { 214, 170, 138 } } },
    [B_GOLD_ORE]    = { "Gold Ore",     10,   TOOL_PICK, 3, B_GOLD_ORE, SO, 0,        { '*', 0xB1 },  ATTR(YELLOW, GRAY),   { { 118, 118, 122 }, { 250, 214, 62 } } },
    [B_DIAMOND_ORE] = { "Diamond Ore",  12,   TOOL_PICK, 3, I_DIAMOND, SO, 0,         { '*', 0xB1 },  ATTR(LCYAN, GRAY),    { { 118, 118, 122 }, { 96, 232, 228 } } },
    [B_WATER]       = { "Water",        -1,   0, 0, 0, BF_FLUID, 0,                   { 0xF7, 0xF7 }, ATTR(LBLUE, BLUE),    { { 48, 104, 208 }, { 40, 90, 190 } } },
    [B_LAVA]        = { "Lava",         -1,   0, 0, 0, BF_FLUID, 14,                  { 0xF7, 0xF7 }, ATTR(YELLOW, RED),    { { 252, 132, 28 }, { 222, 74, 14 } } },
    [B_TORCH]       = { "Torch",        0.05f, 0, 0, B_TORCH, 0, 14,                  { 0xB3, ' ' },  ATTR(YELLOW, BLACK),  { { 255, 214, 90 }, { 128, 92, 50 } } },
    [B_TABLE]       = { "Crafting Table", 2.5f, TOOL_AXE, 0, B_TABLE, SO | BF_USE, 0, { '#', '#' },   ATTR(YELLOW, BROWN),  { { 172, 120, 66 }, { 108, 72, 40 } } },
    [B_BEDROCK]     = { "Bedrock",      -1,   0, 0, 0, SO, 0,                         { 0xB2, 0xB2 }, ATTR(DGRAY, BLACK),   { { 62, 62, 66 }, { 34, 34, 38 } } },
    [B_GLASS]       = { "Glass",        0.4f, 0, 0, B_GLASS, S, 0,                    { '[', ']' },   ATTR(LCYAN, BLACK),   { { 176, 220, 232 }, { 136, 184, 204 } } },
    [B_FURNACE]     = { "Furnace",      7,    TOOL_PICK, 1, B_FURNACE, SO | BF_USE, 9, { '[', ']' },  ATTR(LRED, DGRAY),    { { 110, 110, 112 }, { 244, 132, 40 } } },
    [B_CHEST]       = { "Chest",        2.5f, TOOL_AXE, 0, B_CHEST, S | BF_USE, 0,    { '[', ']' },   ATTR(YELLOW, BROWN),  { { 178, 118, 44 }, { 116, 74, 28 } } },
    [B_LADDER]      = { "Ladder",       0.5f, TOOL_AXE, 0, B_LADDER, BF_CLIMB, 0,     { 0xC3, 0xB4 }, ATTR(BROWN, BLACK),   { { 166, 126, 72 }, { 120, 88, 48 } } },
    [B_DOOR]        = { "Door",         2,    TOOL_AXE, 0, B_DOOR, SO | BF_USE, 0,    { 0xDE, 0xDD }, ATTR(BROWN, BLACK),   { { 158, 112, 60 }, { 126, 86, 44 } } },
    [B_DOOR_OPEN]   = { "Door",         2,    TOOL_AXE, 0, B_DOOR, BF_USE, 0,         { 0xB3, ' ' },  ATTR(BROWN, BLACK),   { { 126, 86, 44 }, { 0, 0, 0 } } },
    [B_BED]         = { "Bed",          0.6f, 0, 0, B_BED, BF_USE, 0,                 { 0xDC, 0xDC }, ATTR(LRED, BLACK),    { { 200, 48, 44 }, { 232, 228, 220 } } },
    [B_SNOW]        = { "Snowy Grass",  0.9f, TOOL_SHOVEL, 0, B_DIRT, SO, 0,          { 0xDF, 0xDF }, ATTR(WHITE, BROWN),   { { 238, 244, 250 }, { 128, 92, 62 } } },
    [B_ICE]         = { "Ice",          1.5f, TOOL_PICK, 0, 0, S, 0,                  { 0xB0, 0xB0 }, ATTR(WHITE, CYAN),    { { 160, 204, 240 }, { 138, 186, 230 } } },
    [B_CACTUS]      = { "Cactus",       0.8f, 0, 0, B_CACTUS, S, 0,                   { 0xBA, 0xBA }, ATTR(LGREEN, BLACK),  { { 62, 142, 54 }, { 44, 112, 42 } } },
    [B_TALL_GRASS]  = { "Tall Grass",   0.05f, 0, 0, 0, P, 0,                         { '"', '"' },   ATTR(GREEN, BLACK),   { { 96, 160, 62 }, { 76, 136, 50 } } },
    [B_FLOWER]      = { "Flower",       0.05f, 0, 0, B_FLOWER, P, 0,                  { '*', ' ' },   ATTR(LMAGENTA, BLACK), { { 236, 84, 120 }, { 70, 140, 56 } } },
    [B_FARMLAND]    = { "Farmland",     0.75f, TOOL_SHOVEL, 0, B_DIRT, SO, 0,         { 0xF0, 0xF0 }, ATTR(BROWN, BLACK),   { { 98, 62, 36 }, { 78, 48, 28 } } },
    [B_WHEAT]       = { "Wheat",        0.05f, 0, 0, I_SEEDS, P, 0,                   { 0xB3, 0xB3 }, ATTR(YELLOW, BLACK),  { { 214, 184, 74 }, { 110, 156, 54 } } },
    [B_OBSIDIAN]    = { "Obsidian",     40,   TOOL_PICK, 4, B_OBSIDIAN, SO, 0,        { 0xB2, 0xB2 }, ATTR(MAGENTA, BLACK), { { 40, 28, 62 }, { 24, 16, 40 } } },
    [B_BRICK]       = { "Stone Brick",  7,    TOOL_PICK, 1, B_BRICK, SO, 0,           { 0xCA, 0xCB }, ATTR(BLACK, GRAY),    { { 126, 126, 130 }, { 92, 92, 98 } } },
    [B_WOOL]        = { "Wool",         0.8f, 0, 0, B_WOOL, SO, 0,                    { 0xB2, 0xB2 }, ATTR(WHITE, BLACK),   { { 236, 236, 232 }, { 216, 216, 212 } } },
    [B_SAPLING]     = { "Sapling",      0.05f, 0, 0, B_SAPLING, P, 0,                 { 'Y', ' ' },   ATTR(LGREEN, BLACK),  { { 72, 150, 54 }, { 110, 80, 46 } } },
    [B_MUSHROOM]    = { "Mushroom",     0.05f, 0, 0, B_MUSHROOM, P, 3,                { 0xE2, ' ' },  ATTR(LRED, BLACK),    { { 214, 74, 60 }, { 232, 220, 200 } } },
    [B_CRYSTAL]     = { "Glow Crystal", 2,    TOOL_PICK, 0, B_CRYSTAL, S, 13,         { 0xFE, 0xFE }, ATTR(LMAGENTA, BLACK), { { 214, 150, 255 }, { 140, 84, 230 } } },
    [B_SANDSTONE]   = { "Sandstone",    5,    TOOL_PICK, 1, B_SANDSTONE, SO, 0,       { 0xCD, 0xB0 }, ATTR(YELLOW, BROWN),  { { 214, 196, 138 }, { 190, 170, 114 } } },
};

typedef struct { const char *name; unsigned char ch, color, stack; } Item;
static const Item ITEM[I_END - I_FIRST] = {
#define IT(id) [id - I_FIRST]
    IT(I_COAL) = { "Coal", '*', DGRAY, 64 }, IT(I_IRON) = { "Iron Ingot", 0xDC, WHITE, 64 }, IT(I_GOLD) = { "Gold Ingot", 0xDC, YELLOW, 64 },
    IT(I_DIAMOND) = { "Diamond", 0xFE, LCYAN, 64 }, IT(I_STICK) = { "Stick", '/', BROWN, 64 }, IT(I_MEAT) = { "Raw Meat", '%', LRED, 64 },
    IT(I_STEAK) = { "Cooked Meat", '%', BROWN, 64 }, IT(I_BONE) = { "Bone", '!', WHITE, 64 }, IT(I_APPLE) = { "Apple", 0xA2, LRED, 64 },
    IT(I_SEEDS) = { "Seeds", ':', LGREEN, 64 }, IT(I_WHEAT) = { "Wheat", 0xF4, YELLOW, 64 }, IT(I_BREAD) = { "Bread", 0xEF, BROWN, 64 },
    IT(I_STRING) = { "String", '~', WHITE, 64 }, IT(I_BOW) = { "Bow", ')', BROWN, 1 }, IT(I_ARROW) = { "Arrow", 0xAF, GRAY, 64 },
    IT(I_BUCKET) = { "Bucket", 'U', GRAY, 1 }, IT(I_WATER_BUCKET) = { "Water Bucket", 'U', LBLUE, 1 }, IT(I_LAVA_BUCKET) = { "Lava Bucket", 'U', LRED, 1 },
    IT(I_POWDER) = { "Blast Powder", 0xF7, GRAY, 64 }, IT(I_STEW) = { "Mushroom Stew", 'u', BROWN, 1 },
    IT(I_PICK_WOOD) = { "Wood Pickaxe", 'T', BROWN, 1 }, IT(I_PICK_STONE) = { "Stone Pickaxe", 'T', GRAY, 1 },
    IT(I_PICK_IRON) = { "Iron Pickaxe", 'T', WHITE, 1 }, IT(I_PICK_DIAMOND) = { "Diamond Pickaxe", 'T', LCYAN, 1 },
    IT(I_AXE_WOOD) = { "Wood Axe", 'P', BROWN, 1 }, IT(I_AXE_STONE) = { "Stone Axe", 'P', GRAY, 1 },
    IT(I_AXE_IRON) = { "Iron Axe", 'P', WHITE, 1 }, IT(I_AXE_DIAMOND) = { "Diamond Axe", 'P', LCYAN, 1 },
    IT(I_SHOVEL_WOOD) = { "Wood Shovel", 0xE7, BROWN, 1 }, IT(I_SHOVEL_STONE) = { "Stone Shovel", 0xE7, GRAY, 1 },
    IT(I_SHOVEL_IRON) = { "Iron Shovel", 0xE7, WHITE, 1 }, IT(I_SHOVEL_DIAMOND) = { "Diamond Shovel", 0xE7, LCYAN, 1 },
    IT(I_SWORD_WOOD) = { "Wood Sword", 0xC5, BROWN, 1 }, IT(I_SWORD_STONE) = { "Stone Sword", 0xC5, GRAY, 1 },
    IT(I_SWORD_IRON) = { "Iron Sword", 0xC5, WHITE, 1 }, IT(I_SWORD_DIAMOND) = { "Diamond Sword", 0xC5, LCYAN, 1 },
    IT(I_HOE) = { "Hoe", 0xBF, BROWN, 1 }, IT(I_ARMOR_IRON) = { "Iron Armor", 0xEA, WHITE, 1 },
    IT(I_ARMOR_GOLD) = { "Gold Armor", 0xEA, YELLOW, 1 }, IT(I_ARMOR_DIAMOND) = { "Diamond Armor", 0xEA, LCYAN, 1 },
    IT(I_TROPHY) = { "Guardian's Heart", 0xE8, LMAGENTA, 1 },
};
static const Item *item(int id) { return id >= I_FIRST && id < I_END ? &ITEM[id - I_FIRST] : 0; }

const char *item_name(int id) { const Item *i = item(id); return i ? i->name : id > 0 && id < B_COUNT ? BLOCK[id].name : "Nothing"; }
unsigned char item_char(int id) { const Item *i = item(id); return i ? i->ch : id > 0 && id < B_COUNT ? BLOCK[id].ch[0] : ' '; }
int item_color(int id)
{
    const Item *i = item(id);
    int c;
    if (i) return i->color;
    if (id <= 0 || id >= B_COUNT) return GRAY;
    c = BLOCK[id].attr & 15;
    return c == BLACK ? GRAY : c;
}
int item_stack(int id) { const Item *i = item(id); return i ? i->stack : 64; }
int item_tool(int id, int *tier)
{
    int t = 0, kind = TOOL_NONE;
    if (id >= I_PICK_WOOD && id <= I_SWORD_DIAMOND) { kind = TOOL_PICK + (id - I_PICK_WOOD) / 4; t = (id - I_PICK_WOOD) % 4 + 1; }
    if (tier) *tier = t;
    return kind;
}
int item_food(int id)
{
    return id == I_STEAK ? 8 : id == I_BREAD ? 6 : id == I_STEW ? 7 : id == I_APPLE ? 4 : id == I_MEAT ? 3 : 0;
}
int item_armor(int id) { return id == I_ARMOR_IRON ? 40 : id == I_ARMOR_GOLD ? 50 : id == I_ARMOR_DIAMOND ? 65 : 0; }
int item_damage(int id)
{
    static const int SWORD[5] = { 0, 5, 7, 9, 13 };
    int tier, kind = item_tool(id, &tier);
    return kind == TOOL_SWORD ? SWORD[tier] : kind == TOOL_AXE ? 2 + tier * 2 : kind ? 2 + tier : 2;
}
int item_is_block(int id) { return id > B_AIR && id < B_COUNT && id != B_WATER && id != B_LAVA && id != B_BEDROCK && id != B_WHEAT && id != B_DOOR_OPEN; }

float mine_seconds(int held, int block, int *gives)
{
    static const float SPEED[5] = { 1, 3, 5.5f, 9, 14 };
    const Block *b = &BLOCK[block];
    int tier, kind = item_tool(held, &tier), right = kind == b->tool && kind != TOOL_NONE;
    if (gives) *gives = b->tier == 0 || (kind == TOOL_PICK && tier >= b->tier);
    if (b->hard < 0) return -1;
    return b->hard / (right ? SPEED[tier] : 1);
}

const Recipe RECIPE[] = {
    { B_PLANKS, 4, ST_NONE, { { B_LOG, 1 } } },
    { I_STICK, 4, ST_NONE, { { B_PLANKS, 2 } } },
    { B_TABLE, 1, ST_NONE, { { B_PLANKS, 4 } } },
    { B_TORCH, 4, ST_NONE, { { I_COAL, 1 }, { I_STICK, 1 } } },
    { I_PICK_WOOD, 1, ST_TABLE, { { B_PLANKS, 3 }, { I_STICK, 2 } } },
    { I_AXE_WOOD, 1, ST_TABLE, { { B_PLANKS, 3 }, { I_STICK, 2 } } },
    { I_SHOVEL_WOOD, 1, ST_TABLE, { { B_PLANKS, 1 }, { I_STICK, 2 } } },
    { I_SWORD_WOOD, 1, ST_TABLE, { { B_PLANKS, 2 }, { I_STICK, 1 } } },
    { I_PICK_STONE, 1, ST_TABLE, { { B_COBBLE, 3 }, { I_STICK, 2 } } },
    { I_AXE_STONE, 1, ST_TABLE, { { B_COBBLE, 3 }, { I_STICK, 2 } } },
    { I_SHOVEL_STONE, 1, ST_TABLE, { { B_COBBLE, 1 }, { I_STICK, 2 } } },
    { I_SWORD_STONE, 1, ST_TABLE, { { B_COBBLE, 2 }, { I_STICK, 1 } } },
    { B_FURNACE, 1, ST_TABLE, { { B_COBBLE, 8 } } },
    { I_IRON, 4, ST_FURNACE, { { B_IRON_ORE, 4 }, { I_COAL, 1 } } },
    { I_GOLD, 4, ST_FURNACE, { { B_GOLD_ORE, 4 }, { I_COAL, 1 } } },
    { I_IRON, 1, ST_FURNACE, { { B_IRON_ORE, 1 }, { B_LOG, 1 } } },
    { I_GOLD, 1, ST_FURNACE, { { B_GOLD_ORE, 1 }, { B_LOG, 1 } } },
    { I_COAL, 1, ST_FURNACE, { { B_LOG, 2 } } },
    { I_STEAK, 2, ST_FURNACE, { { I_MEAT, 2 }, { I_COAL, 1 } } },
    { I_STEAK, 1, ST_FURNACE, { { I_MEAT, 1 }, { B_LOG, 1 } } },
    { B_GLASS, 4, ST_FURNACE, { { B_SAND, 4 }, { I_COAL, 1 } } },
    { B_STONE, 4, ST_FURNACE, { { B_COBBLE, 4 }, { I_COAL, 1 } } },
    { I_PICK_IRON, 1, ST_TABLE, { { I_IRON, 3 }, { I_STICK, 2 } } },
    { I_AXE_IRON, 1, ST_TABLE, { { I_IRON, 3 }, { I_STICK, 2 } } },
    { I_SHOVEL_IRON, 1, ST_TABLE, { { I_IRON, 1 }, { I_STICK, 2 } } },
    { I_SWORD_IRON, 1, ST_TABLE, { { I_IRON, 2 }, { I_STICK, 1 } } },
    { I_ARMOR_IRON, 1, ST_TABLE, { { I_IRON, 12 } } },
    { I_ARMOR_GOLD, 1, ST_TABLE, { { I_GOLD, 12 } } },
    { I_PICK_DIAMOND, 1, ST_TABLE, { { I_DIAMOND, 3 }, { I_STICK, 2 } } },
    { I_AXE_DIAMOND, 1, ST_TABLE, { { I_DIAMOND, 3 }, { I_STICK, 2 } } },
    { I_SHOVEL_DIAMOND, 1, ST_TABLE, { { I_DIAMOND, 1 }, { I_STICK, 2 } } },
    { I_SWORD_DIAMOND, 1, ST_TABLE, { { I_DIAMOND, 2 }, { I_STICK, 1 } } },
    { I_ARMOR_DIAMOND, 1, ST_TABLE, { { I_DIAMOND, 12 } } },
    { I_BOW, 1, ST_TABLE, { { I_STICK, 3 }, { I_STRING, 3 } } },
    { I_ARROW, 8, ST_TABLE, { { I_STICK, 1 }, { B_COBBLE, 1 } } },
    { B_LADDER, 6, ST_TABLE, { { I_STICK, 7 } } },
    { B_DOOR, 1, ST_TABLE, { { B_PLANKS, 6 } } },
    { B_CHEST, 1, ST_TABLE, { { B_PLANKS, 8 } } },
    { B_BED, 1, ST_TABLE, { { B_WOOL, 3 }, { B_PLANKS, 3 } } },
    { B_WOOL, 1, ST_TABLE, { { I_STRING, 4 } } },
    { I_BUCKET, 1, ST_TABLE, { { I_IRON, 3 } } },
    { I_HOE, 1, ST_TABLE, { { B_COBBLE, 2 }, { I_STICK, 2 } } },
    { I_BREAD, 1, ST_TABLE, { { I_WHEAT, 3 } } },
    { I_STEW, 1, ST_TABLE, { { B_MUSHROOM, 3 } } },
    { B_BRICK, 4, ST_TABLE, { { B_STONE, 4 } } },
    { B_SANDSTONE, 1, ST_TABLE, { { B_SAND, 4 } } },
};
const int RECIPES = sizeof RECIPE / sizeof RECIPE[0];
