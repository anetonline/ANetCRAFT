/* Block/item/recipe tables -- ported from the C# BlockDefs.cs, with
 * colors redesigned from 24-bit truecolor RGB to classic 16-color
 * ANSI (matching RDQ3/ANetCHESS convention -- see the rewrite plan's
 * "Terminal color" decision). Block IDs are small contiguous integers
 * (0-19), so this uses a flat array instead of C#'s Dictionary; item
 * IDs are sparse (30-66), looked up via ac_item_name()/ac_item_char().
 */
#ifndef ANETCRAFT_BLOCKDEFS_H
#define ANETCRAFT_BLOCKDEFS_H

#define AC_NUM_BLOCKS 20

/* SGR color: fg/bg are base ANSI codes (30-37 fg, 40-47 bg), bold
 * makes fg the bright variant. bg == -1 means "don't touch the
 * background" (used for torch/glass, which sit over whatever's
 * already drawn behind them). */
typedef struct {
    const char *name;
    char        ch;
    short       fg;
    short       bg;   /* -1 = transparent background */
    unsigned char bold;
    unsigned short hard;
    short       drop;
    unsigned char trans; /* can walk/see through -- no solid collision */
} AcBlockDef;

extern const AcBlockDef AC_BLK[AC_NUM_BLOCKS];

/* Block IDs */
#define BLK_AIR       0
#define BLK_GRASS     1
#define BLK_DIRT      2
#define BLK_STONE     3
#define BLK_COBBLE    4
#define BLK_LOG       5
#define BLK_LEAVES    6
#define BLK_PLANKS    7
#define BLK_SAND      8
#define BLK_GRAVEL    9
#define BLK_COAL_ORE  10
#define BLK_IRON_ORE  11
#define BLK_GOLD_ORE  12
#define BLK_DIA_ORE   13
#define BLK_WATER     14
#define BLK_LAVA      15
#define BLK_TORCH     16
#define BLK_CRAFT_TBL 17
#define BLK_BEDROCK   18
#define BLK_GLASS     19

/* Item IDs (not placeable as blocks) */
#define ITEM_COAL        30
#define ITEM_IRON_INGOT   31
#define ITEM_GOLD_INGOT   32
#define ITEM_DIAMOND      33
#define ITEM_WOOD_PICK    50
#define ITEM_STONE_PICK   51
#define ITEM_IRON_PICK    52
#define ITEM_DIAMOND_PICK 53
#define ITEM_WOOD_AXE     54
#define ITEM_STONE_AXE    55
#define ITEM_IRON_AXE     56
#define ITEM_WOOD_SHOVEL  57
#define ITEM_STONE_SHOVEL 58
#define ITEM_STICK        59
#define ITEM_MEAT         60
#define ITEM_BONE         61
#define ITEM_APPLE        62
#define ITEM_WOOD_SWORD   63
#define ITEM_STONE_SWORD  64
#define ITEM_IRON_SWORD   65
#define ITEM_DIAMOND_SWORD 66

const char *ac_item_name(int id);
char        ac_item_char(int id);
int         ac_block_solid(int id); /* 0/1 -- id!=air && !trans */

/* Tool speed multiplier: how many times faster than bare-hands this
 * tool mines the named material. 0 = tool has no bonus on it. */
float ac_tool_speed(int tool_id, int block_id);

/* Sword bonus damage added to the base 4/hit; 0 for bare hands. */
int ac_sword_damage(int item_id);

/* Food heal amount; 0 if not food. */
int ac_food_heal(int item_id);

/* Recipes */
typedef struct {
    int id;
    int need;
} AcIngredient;

#define AC_RECIPE_MAX_INGR 2

typedef struct {
    int result;
    int count;
    AcIngredient ingr[AC_RECIPE_MAX_INGR];
    int n_ingr;
    int bench; /* 1 = needs a crafting table nearby */
} AcRecipe;

#define AC_NUM_RECIPES 18
extern const AcRecipe AC_RECIPES[AC_NUM_RECIPES];

#endif /* ANETCRAFT_BLOCKDEFS_H */
