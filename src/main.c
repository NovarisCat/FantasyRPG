#include <eadk.h>
#include <stdio.h>
#include "../../../launcher/src/gfx.h"
#include "../../../games/common/np_text.h"

#if NP_MODULE
#define np_app_begin()
#define np_app_end() 0
#else
#include "../../../games/common/epsilon_app.h"

#ifndef HOST
const char eadk_app_name[] __attribute__((section(".rodata.eadk_app_name"))) = "Fantasy RPG";
const uint32_t eadk_api_level __attribute__((section(".rodata.eadk_api_level"))) = 0;
#endif

void np_push(int x, int y, int w, int h, const color_t *px) {
    eadk_display_push_rect(
        (eadk_rect_t){(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h},
        px
    );
}
#endif

#define KEY(k) (1ull << (k))
#define TICK_MS 20
#define BAG_CAPACITY 20

#define GRASS  HEX(0x52734A)
#define GRASS2 HEX(0x45643E)
#define PATH   HEX(0xA58A59)
#define WATER  HEX(0x397A9B)
#define TREE   HEX(0x294C35)
#define LEAF   HEX(0x527C43)
#define ROCK   HEX(0x777C80)
#define GOLD   HEX(0xFFD34E)
#define WHITE  0xFFFF
#define DARK   HEX(0x18243B)
#define BLUE   HEX(0x263D69)

#define TILE 16
#define MAP_W 40
#define MAP_H 30

static color_t strip[SCREEN_W * STRIP_H];

enum { TITLE, PLAY, PAUSE, HOUSE, CHEST, INVENTORY, INN, STORE };
enum { POTION, HERB, WOOD, ORE, BREAD, ITEM_COUNT };

static const char *item_names[ITEM_COUNT] = {
    "Health potion", "Herbs", "Wood", "Ore", "Bread"
};

static const char *item_descriptions[ITEM_COUNT] = {
    "Restores your health.",
    "Useful plants and ingredients.",
    "Material for crafting and upgrades.",
    "A useful metal resource.",
    "Food gathered on your travels."
};

static int state = TITLE;
static int inventory_return_state = PLAY;
static int selection = 0;
static int inventory_selection = 0;

static int player_x = 136;
static int player_y = 128;

static int camera_x = 0;
static int camera_y = 0;

static int outside_x = 136;
static int outside_y = 128;

static int health = 100;
static int day_count = 1;

static const char *status_message = "";
static int message_timer = 0;
static const char *chest_notice = "";

static int inventory[ITEM_COUNT] = {0, 0, 0, 0, 0};
static int chest_items[ITEM_COUNT] = {3, 4, 5, 0, 2};

static int chest_side = 0;
static int chest_selection = 0;

static bool fire_lit = true;
static int fire_frame = 0;

/* Dialogue system. */
static bool dialogue_active = false;
static const char *dialogue_name = "";
static const char *dialogue_line1 = "";
static const char *dialogue_line2 = "";
static int dialogue_page = 0;
static int dialogue_villager = -1;

/* Village NPC positions and dialogue. */
typedef struct {
    int x;
    int y;
    color_t clothes;
    const char *name;
    const char *line1;
    const char *line2;
} VillageNPC;

static VillageNPC villagers[5] = {
    {
        23 * TILE + 8, 18 * TILE + 8,
        HEX(0x416B9A),
        "Farmer",
        "The fields have been",
        "growing well this year."
    },
    {
        29 * TILE + 8, 18 * TILE + 8,
        HEX(0x8B6945),
        "Villager",
        "The village has been",
        "quiet lately."
    },
    {
        34 * TILE + 8, 19 * TILE + 8,
        HEX(0x777C80),
        "Guard",
        "Keep your eyes open",
        "when travelling."
    },
    {
        28 * TILE + 8, 20 * TILE + 8,
        HEX(0x8065A5),
        "Villager",
        "I hope things return",
        "to normal soon."
    },
    {
        24 * TILE + 8, 21 * TILE + 8,
        HEX(0x527C43),
        "Gardener",
        "There is plenty to do",
        "around the village."
    }
};

static int inventory_count(void) {
    int total = 0;

    for (int i = 0; i < ITEM_COUNT; i++)
        total += inventory[i];

    return total;
}

static int bag_space_left(void) {
    return BAG_CAPACITY - inventory_count();
}

static int first_inventory_item(void) {
    for (int i = 0; i < ITEM_COUNT; i++)
        if (inventory[i] > 0)
            return i;

    return 0;
}

static void move_inventory_selection(int direction) {
    if (inventory_count() == 0) {
        inventory_selection = 0;
        return;
    }

    int next = inventory_selection;

    for (int i = 0; i < ITEM_COUNT; i++) {
        next += direction;

        if (next < 0) next = ITEM_COUNT - 1;
        if (next >= ITEM_COUNT) next = 0;

        if (inventory[next] > 0) {
            inventory_selection = next;
            return;
        }
    }
}

static int building_tile(int x, int y) {
    /* Inn */
    if (x >= 22 && x <= 24) {
        if (y == 15) return 14;
        if (y == 16) return 15;
        if (y == 17) return x == 23 ? 16 : 15;
    }

    /* General store */
    if (x >= 28 && x <= 30) {
        if (y == 15) return 14;
        if (y == 16) return 15;
        if (y == 17) return x == 29 ? 16 : 15;
    }

    /* Blacksmith */
    if (x >= 33 && x <= 35) {
        if (y == 15) return 14;
        if (y == 16) return 15;
        if (y == 17) return x == 34 ? 16 : 15;
    }

    /* Village hall */
    if (x >= 22 && x <= 24) {
        if (y == 23) return 14;
        if (y == 24) return 15;
        if (y == 25) return x == 23 ? 16 : 15;
    }

    /* Cottage 1 */
    if (x >= 28 && x <= 30) {
        if (y == 23) return 14;
        if (y == 24) return 15;
        if (y == 25) return x == 29 ? 16 : 15;
    }

    /* Cottage 2 */
    if (x >= 33 && x <= 35) {
        if (y == 23) return 14;
        if (y == 24) return 15;
        if (y == 25) return x == 34 ? 16 : 15;
    }

    return -1;
}

static int map_tile(int x, int y) {
    if (x < 0 || x >= MAP_W || y < 0 || y >= MAP_H)
        return 3;

    if (x == 0 || y == 0 || x == MAP_W - 1 || y == MAP_H - 1)
        return 3;

    if (x == 25 && y >= 13 && y <= 22)
        return 1;

    if (y == 20 && x >= 25 && x <= 36)
        return 1;

    if ((x == 28 || x == 34) && y >= 17 && y <= 20)
        return 1;

    if (x == 25 && y >= 22 && y <= 27)
        return 1;

    if (y == 26 && x >= 22 && x <= 36)
        return 1;

    if ((x == 23 || x == 29 || x == 34) && y >= 25 && y <= 26)
        return 1;

    if (x >= 27 && x <= 32 && y >= 19 && y <= 22)
        return 1;

    /* Farmhouse */
    if (x >= 4 && x <= 7 && y == 4) return 5;
    if (x >= 4 && x <= 7 && y == 5) return 6;
    if (x == 5 && y == 6) return 7;
    if ((x == 4 || x == 6 || x == 7) && y == 6) return 6;

    /* Barn */
    if (x >= 11 && x <= 14 && y == 4) return 8;
    if (x >= 11 && x <= 14 && y == 5) return 9;
    if (x == 12 && y == 6) return 10;
    if ((x == 11 || x == 13 || x == 14) && y == 6) return 9;

    if (x >= 3 && x <= 6 && y >= 9 && y <= 11) return 11;
    if (x >= 10 && x <= 13 && y >= 9 && y <= 11) return 12;
    if (x == 16 && y == 8) return 13;

    if (x == 8 && y >= 6 && y <= 13) return 1;
    if (y == 13 && x >= 7 && x <= 25) return 1;

    if (x >= 29 && x <= 32 && y >= 4 && y <= 6) return 2;
    if (x >= 20 && x <= 22 && y >= 4 && y <= 7) return 3;
    if (x >= 31 && x <= 34 && y >= 10 && y <= 13) return 3;

    if (x == 25 && y >= 13 && y <= 22) return 1;
    if (y == 22 && x >= 25 && x <= 35) return 1;

    int building = building_tile(x, y);
    if (building >= 0) return building;

    if ((x == 18 && y == 17) ||
        (x == 19 && y == 17) ||
        (x == 34 && y == 20))
        return 4;

    return 0;
}

static bool blocked(int x, int y) {
    int tx = x / TILE;
    int ty = y / TILE;
    int t = map_tile(tx, ty);

    return t == 2 || t == 3 || t == 4 ||
           t == 5 || t == 6 || t == 8 ||
           t == 9 || t == 13 || t == 14 ||
           t == 15;
}

static bool can_move(int x, int y) {
    return !blocked(x - 5, y - 6) &&
           !blocked(x + 5, y - 6) &&
           !blocked(x - 5, y + 6) &&
           !blocked(x + 5, y + 6);
}

static bool house_blocked(int x, int y) {
    if (x < 44 || x > 276 || y < 34 || y > 220)
        return true;

    if (x >= 50 && x <= 104 && y >= 49 && y <= 114)
        return true;
    if (x >= 51 && x <= 79 && y >= 119 && y <= 141)
        return true;
    if (x >= 126 && x <= 207 && y >= 44 && y <= 76)
        return true;
    if (x >= 222 && x <= 270 && y >= 42 && y <= 84)
        return true;
    if (x >= 128 && x <= 174 && y >= 103 && y <= 140)
        return true;
    if (x >= 105 && x <= 126 && y >= 112 && y <= 136)
        return true;
    if (x >= 178 && x <= 199 && y >= 112 && y <= 136)
        return true;
    if (x >= 226 && x <= 268 && y >= 151 && y <= 192)
        return true;

    return false;
}

static bool house_can_move(int x, int y) {
    return !house_blocked(x - 5, y - 6) &&
           !house_blocked(x + 5, y - 6) &&
           !house_blocked(x - 5, y + 6) &&
           !house_blocked(x + 5, y + 6);
}

/* Collision for the inn interior. */
static bool inn_blocked(int x, int y) {
    if (x < 35 || x > 285 || y < 34 || y > 220)
        return true;

    if (x >= 105 && x <= 215 && y >= 55 && y <= 91)
        return true;

    if (x >= 43 && x <= 105 && y >= 116 && y <= 157)
        return true;

    if (x >= 215 && x <= 277 && y >= 116 && y <= 157)
        return true;

    if (x >= 235 && x <= 275 && y >= 43 && y <= 91)
        return true;

    if (x >= 45 && x <= 67 && y >= 52 && y <= 82)
        return true;

    return false;
}

static bool inn_can_move(int x, int y) {
    return !inn_blocked(x - 5, y - 6) &&
           !inn_blocked(x + 5, y - 6) &&
           !inn_blocked(x - 5, y + 6) &&
           !inn_blocked(x + 5, y + 6);
}

/* Collision for the general store interior. */
static bool store_blocked(int x, int y) {
    if (x < 35 || x > 285 || y < 34 || y > 220)
        return true;

    if (x >= 43 && x <= 277 && y >= 45 && y <= 78)
        return true;

    if (x >= 43 && x <= 75 && y >= 90 && y <= 145)
        return true;

    if (x >= 245 && x <= 277 && y >= 90 && y <= 145)
        return true;

    if (x >= 91 && x <= 229 && y >= 91 && y <= 119)
        return true;

    return false;
}

static bool store_can_move(int x, int y) {
    return !store_blocked(x - 5, y - 6) &&
           !store_blocked(x + 5, y - 6) &&
           !store_blocked(x - 5, y + 6) &&
           !store_blocked(x + 5, y + 6);
}

static void update_camera(void) {
    int target_x = player_x - SCREEN_W / 2;
    int target_y = player_y - 160;

    int max_x = MAP_W * TILE - SCREEN_W;
    int max_y = MAP_H * TILE - SCREEN_H;

    if (target_x < 0) target_x = 0;
    if (target_y < 0) target_y = 0;
    if (target_x > max_x) target_x = max_x;
    if (target_y > max_y) target_y = max_y;

    camera_x = (target_x / TILE) * TILE;
    camera_y = (target_y / TILE) * TILE;
}

static void new_game(void) {
    player_x = 136;
    player_y = 128;
    outside_x = player_x;
    outside_y = player_y;

    camera_x = 0;
    camera_y = 0;

    health = 100;
    day_count = 1;

    status_message = "";
    message_timer = 0;
    chest_notice = "";

    dialogue_active = false;
    dialogue_page = 0;
    dialogue_villager = -1;

    for (int i = 0; i < ITEM_COUNT; i++)
        inventory[i] = 0;

    chest_items[POTION] = 3;
    chest_items[HERB] = 4;
    chest_items[WOOD] = 5;
    chest_items[ORE] = 0;
    chest_items[BREAD] = 2;

    fire_lit = true;
    fire_frame = 0;

    selection = 0;
    inventory_selection = 0;
    state = PLAY;

    update_camera();
}

static void enter_house(void) {
    outside_x = player_x;
    outside_y = player_y;
    player_x = 160;
    player_y = 184;
    camera_x = 0;
    camera_y = 0;
    state = HOUSE;
}

static void leave_house(void) {
    player_x = outside_x;
    player_y = outside_y;
    state = PLAY;
    update_camera();
}

static void enter_inn(void) {
    outside_x = player_x;
    outside_y = player_y;
    player_x = 160;
    player_y = 184;
    camera_x = 0;
    camera_y = 0;
    state = INN;
}

static void leave_inn(void) {
    player_x = outside_x;
    player_y = outside_y;
    state = PLAY;
    update_camera();
}

static void enter_store(void) {
    outside_x = player_x;
    outside_y = player_y;
    player_x = 160;
    player_y = 184;
    camera_x = 0;
    camera_y = 0;
    state = STORE;
}

static void leave_store(void) {
    player_x = outside_x;
    player_y = outside_y;
    state = PLAY;
    update_camera();
}

static void open_inventory(void) {
    inventory_return_state = state;
    inventory_selection = first_inventory_item();
    state = INVENTORY;
}

static void close_inventory(void) {
    state = inventory_return_state;
}

static void transfer_item(void) {
    chest_notice = "";

    if (chest_side == 0) {
        if (inventory[chest_selection] > 0) {
            inventory[chest_selection]--;
            chest_items[chest_selection]++;
        }
    }
    else if (chest_items[chest_selection] > 0) {
        if (inventory_count() >= BAG_CAPACITY) {
            chest_notice = T("Your bag is full!");
            return;
        }

        chest_items[chest_selection]--;
        inventory[chest_selection]++;
    }

    if (inventory_count() == 0)
        inventory_selection = 0;
    else if (inventory[inventory_selection] == 0)
        inventory_selection = first_inventory_item();
}

/* Find the nearest villager close enough to talk to. */
static int nearby_villager(void) {
    for (int i = 0; i < 5; i++) {
        int dx = player_x - villagers[i].x;
        int dy = player_y - villagers[i].y;

        if (dx < 0) dx = -dx;
        if (dy < 0) dy = -dy;

        if (dx <= 22 && dy <= 22)
            return i;
    }

    return -1;
}

static bool near_shopkeeper(void) {
    return player_x >= 130 && player_x <= 190 &&
           player_y >= 120 && player_y <= 150;
}

static void start_villager_dialogue(int index) {
    if (index < 0 || index >= 5)
        return;

    dialogue_name = villagers[index].name;
    dialogue_line1 = villagers[index].line1;
    dialogue_line2 = "";
    dialogue_page = 0;
    dialogue_villager = index;
    dialogue_active = true;
}

static void start_shopkeeper_dialogue(void) {
    dialogue_name = "Shopkeeper";
    dialogue_line1 = "Welcome! I'm afraid we're";
    dialogue_line2 = "out of stock of everything.";
    dialogue_page = 0;
    dialogue_villager = -1;
    dialogue_active = true;
}

static void close_dialogue(void) {
    dialogue_active = false;
    dialogue_page = 0;
    dialogue_villager = -1;
}

static void advance_dialogue(void) {
    if (!dialogue_active)
        return;

    if (dialogue_page == 0) {
        dialogue_page = 1;

        if (dialogue_villager >= 0 && dialogue_villager < 5) {
            dialogue_line1 = villagers[dialogue_villager].line2;
            dialogue_line2 = "";
        }
        else {
            dialogue_line1 = "Sorry for the inconvenience!";
            dialogue_line2 = "";
        }
    }
    else {
        close_dialogue();
    }
}

static void draw_tile(int x, int y, int type) {
    gfx_fill(x, y, TILE, TILE, GRASS);

    if (type == 0) {
        gfx_fill(x + 3, y + 4, 2, 2, GRASS2);
        gfx_fill(x + 11, y + 11, 2, 2, GRASS2);
    }
    else if (type == 1) {
        gfx_fill(x, y, TILE, TILE, PATH);
        gfx_fill(x + 4, y + 5, 2, 1, HEX(0xB69B69));
        gfx_fill(x + 11, y + 12, 2, 1, HEX(0x927749));
    }
    else if (type == 2) {
        gfx_fill(x, y, TILE, TILE, WATER);
        gfx_fill(x + 3, y + 4, 7, 1, HEX(0x69A9BE));
        gfx_fill(x + 8, y + 11, 5, 1, HEX(0x69A9BE));
    }
    else if (type == 3) {
        gfx_fill(x + 6, y + 9, 4, 7, HEX(0x795337));
        gfx_circle(x + 8, y + 7, 7, TREE, 256);
        gfx_circle(x + 6, y + 6, 4, LEAF, 256);
    }
    else if (type == 4) {
        gfx_circle(x + 8, y + 9, 6, ROCK, 256);
    }
    else if (type == 5 || type == 8 || type == 14) {
        gfx_fill(x, y, TILE, TILE,
                 type == 8 ? HEX(0x753C32) : HEX(0x75452F));
        gfx_fill(x + 1, y + 3, 14, 3,
                 type == 8 ? HEX(0xB34B35) : HEX(0xA65335));
        gfx_fill(x + 3, y + 9, 10, 2, HEX(0x8D4932));
        gfx_fill(x + 1, y + 14, 14, 2, HEX(0x633A2B));
    }
    else if (type == 6 || type == 9 || type == 15) {
        gfx_fill(x, y, TILE, TILE,
                 type == 9 ? HEX(0xB99B68) : HEX(0xD5B77D));
        gfx_fill(x + 2, y + 3, 3, 4, HEX(0x75452F));
        gfx_fill(x + 10, y + 3, 4, 4, HEX(0x75452F));
        gfx_fill(x, y + 13, TILE, 3, HEX(0x795337));
    }
    else if (type == 7 || type == 10 || type == 16) {
        gfx_fill(x, y, TILE, TILE, HEX(0xB99B68));
        gfx_fill(x + 3, y + 2, 10, 14, HEX(0x633A2B));
        gfx_fill(x + 7, y + 2, 1, 14, HEX(0xB99B68));
        gfx_fill(x + 10, y + 9, 1, 1, GOLD);
    }
    else if (type == 11) {
        gfx_fill(x, y, TILE, TILE, HEX(0x80663D));
        gfx_fill(x + 3, y + 3, 2, 10, GOLD);
        gfx_fill(x + 8, y + 2, 2, 11, GOLD);
        gfx_fill(x + 12, y + 4, 2, 9, GOLD);
    }
    else if (type == 12) {
        gfx_fill(x, y, TILE, TILE, HEX(0x705B38));
        gfx_fill(x + 3, y + 4, 3, 7, HEX(0x4B8A42));
        gfx_fill(x + 9, y + 3, 3, 8, HEX(0x6BA64B));
        gfx_fill(x + 4, y + 5, 1, 1, HEX(0xD5B77D));
        gfx_fill(x + 10, y + 7, 1, 1, HEX(0xD5B77D));
    }
    else if (type == 13) {
        gfx_circle(x + 8, y + 8, 7, ROCK, 256);
        gfx_circle(x + 8, y + 8, 4, HEX(0x397A9B), 256);
        gfx_fill(x + 6, y + 1, 4, 2, HEX(0x795337));
    }
}

static void draw_player(void) {
    int sx = player_x - camera_x;
    int sy = player_y - camera_y;

    gfx_rrect(sx - 6, sy - 5, 12, 13, 3, DARK, 256);
    gfx_rrect(sx - 5, sy - 4, 10, 11, 3, HEX(0x397A9B), 256);
    gfx_circle(sx, sy - 8, 5, HEX(0xE6B98B), 256);
    gfx_fill(sx - 3, sy - 12, 6, 2, HEX(0x60442F));
    gfx_fill(sx - 4, sy + 7, 3, 3, DARK);
    gfx_fill(sx + 1, sy + 7, 3, 3, DARK);
}

static void draw_npc(int world_x, int world_y, color_t clothes) {
    int x = world_x - camera_x;
    int y = world_y - camera_y;

    if (x < -15 || x > SCREEN_W + 15 ||
        y < -20 || y > SCREEN_H + 15)
        return;

    gfx_fill(x - 4, y + 5, 3, 4, DARK);
    gfx_fill(x + 1, y + 5, 3, 4, DARK);
    gfx_rrect(x - 5, y - 3, 10, 10, 2, clothes, 256);
    gfx_circle(x, y - 8, 5, HEX(0xE6B98B), 256);
    gfx_fill(x - 4, y - 12, 8, 3, HEX(0x60442F));
}

static void draw_villagers(void) {
    for (int i = 0; i < 5; i++)
        draw_npc(villagers[i].x, villagers[i].y,
                 villagers[i].clothes);
}

static void draw_world(void) {
    int start_x = camera_x / TILE;
    int start_y = camera_y / TILE;
    int end_x = (camera_x + SCREEN_W) / TILE + 1;
    int end_y = (camera_y + SCREEN_H) / TILE + 1;

    if (end_x >= MAP_W) end_x = MAP_W - 1;
    if (end_y >= MAP_H) end_y = MAP_H - 1;

    for (int y = start_y; y <= end_y; y++) {
        for (int x = start_x; x <= end_x; x++) {
            int screen_x = x * TILE - camera_x;
            int screen_y = y * TILE - camera_y;
            draw_tile(screen_x, screen_y, map_tile(x, y));
        }
    }

    int well_x = 30 * TILE - camera_x;
    int well_y = 21 * TILE - camera_y;

    gfx_circle(well_x, well_y, 10, HEX(0x777C80), 256);
    gfx_circle(well_x, well_y, 6, WATER, 256);
    gfx_fill(well_x - 12, well_y - 12, 24, 3, HEX(0x795337));

    draw_villagers();
}

static void draw_health(void) {
    char health_text[16];
    snprintf(health_text, sizeof(health_text), "HP %d", health);

    gfx_text(&np_font_small, 158, 15, health_text, WHITE, 256);
    gfx_fill(199, 7, 52, 7, HEX(0x40312B));

    int bar_width = health * 48 / 100;
    if (bar_width < 0) bar_width = 0;
    if (bar_width > 48) bar_width = 48;

    if (bar_width > 0)
        gfx_fill(201, 9, bar_width, 3, HEX(0x65C66B));
}

/* Farmhouse interior. */
static void draw_house(void) {
    gfx_fill(0, 0, SCREEN_W, SCREEN_H, HEX(0x9A704B));

    for (int y = 28; y < 224; y += 16) {
        gfx_fill(0, y, SCREEN_W, 1, HEX(0x765337));

        for (int x = (y % 32 == 28 ? 0 : 16);
             x < SCREEN_W; x += 32)
            gfx_fill(x, y, 1, 16, HEX(0x765337));
    }

    gfx_fill(32, 24, 256, 16, HEX(0xD5B77D));
    gfx_fill(32, 40, 12, 176, HEX(0xC6A66D));
    gfx_fill(276, 40, 12, 176, HEX(0xC6A66D));
    gfx_fill(32, 216, 112, 12, HEX(0xC6A66D));
    gfx_fill(176, 216, 112, 12, HEX(0xC6A66D));

    gfx_fill(32, 38, 256, 3, HEX(0x795337));
    gfx_fill(32, 211, 256, 3, HEX(0x795337));

    gfx_fill(112, 26, 34, 12, HEX(0x795337));
    gfx_fill(116, 29, 26, 6, HEX(0x78B5C5));
    gfx_fill(128, 29, 2, 6, WHITE);
    gfx_fill(116, 31, 26, 1, WHITE);

    gfx_fill(163, 26, 30, 12, HEX(0x795337));
    gfx_fill(167, 29, 22, 6, HEX(0x78B5C5));
    gfx_fill(177, 29, 2, 6, WHITE);
    gfx_fill(167, 31, 22, 1, WHITE);

    gfx_circle(76, 32, 8, HEX(0x795337), 256);
    gfx_circle(76, 32, 6, HEX(0xE7D6AA), 256);
    gfx_fill(75, 27, 2, 6, DARK);
    gfx_fill(76, 32, 5, 2, DARK);

    gfx_fill(207, 27, 24, 12, HEX(0x795337));
    gfx_fill(210, 29, 18, 8, HEX(0x78A16A));
    gfx_fill(211, 34, 16, 3, HEX(0x45643E));
    gfx_fill(218, 30, 3, 3, GOLD);

    gfx_rrect(50, 48, 54, 66, 4, HEX(0x69442F), 256);
    gfx_rrect(54, 52, 46, 58, 4, HEX(0xD6C6A2), 256);
    gfx_fill(56, 55, 42, 16, HEX(0x6D8CA0));
    gfx_rrect(59, 57, 17, 12, 3, WHITE, 256);
    gfx_fill(56, 74, 42, 3, HEX(0xB69B69));
    gfx_fill(56, 106, 42, 4, HEX(0x795337));

    gfx_fill(52, 120, 26, 18, HEX(0x795337));
    gfx_fill(50, 118, 30, 4, HEX(0xA8794C));
    gfx_fill(63, 125, 3, 3, GOLD);

    gfx_fill(126, 48, 81, 25, HEX(0x795337));
    gfx_fill(123, 45, 87, 6, HEX(0xA8794C));
    gfx_fill(132, 54, 69, 14, HEX(0xB99B68));

    gfx_fill(134, 56, 17, 11, HEX(0x795337));
    gfx_fill(155, 56, 17, 11, HEX(0x795337));
    gfx_fill(176, 56, 17, 11, HEX(0x795337));
    gfx_fill(148, 60, 2, 2, GOLD);
    gfx_fill(169, 60, 2, 2, GOLD);
    gfx_fill(190, 60, 2, 2, GOLD);

    gfx_fill(137, 39, 9, 6, HEX(0x777C80));
    gfx_fill(139, 36, 5, 3, HEX(0x777C80));
    gfx_fill(179, 40, 9, 5, HEX(0xB34B35));
    gfx_fill(182, 37, 2, 3, HEX(0x795337));

    gfx_fill(224, 47, 44, 36, HEX(0x795337));
    gfx_fill(230, 53, 32, 24, HEX(0x40312B));

    if (fire_lit) {
        int flicker = fire_frame % 3;
        gfx_fill(235 + flicker, 65, 6, 9, HEX(0xD45D32));
        gfx_fill(244 - flicker, 58 + flicker, 7, 16 - flicker, GOLD);
        gfx_fill(253 - flicker, 65, 5, 9, HEX(0xD45D32));
        gfx_fill(240, 72, 3, 3, GOLD);
    }
    else {
        gfx_fill(238, 68, 17, 5, HEX(0x777C80));
    }

    gfx_fill(220, 44, 52, 5, HEX(0xA8794C));
    gfx_fill(231, 36, 4, 8, HEX(0x795337));
    gfx_fill(228, 33, 10, 4, HEX(0xA8794C));

    gfx_rrect(130, 104, 42, 34, 4, HEX(0x795337), 256);
    gfx_fill(134, 108, 34, 26, HEX(0xA8794C));
    gfx_fill(149, 110, 3, 22, HEX(0x795337));

    gfx_fill(146, 115, 9, 6, HEX(0xD5B77D));
    gfx_fill(149, 112, 4, 4, HEX(0x4B8A42));
    gfx_circle(151, 110, 3, HEX(0x6BA64B), 256);

    gfx_fill(108, 115, 16, 17, HEX(0x795337));
    gfx_fill(111, 118, 10, 11, HEX(0xA8794C));

    gfx_fill(178, 115, 16, 17, HEX(0x795337));
    gfx_fill(181, 118, 10, 11, HEX(0xA8794C));

    gfx_rrect(229, 154, 39, 36, 4, HEX(0x69442F), 256);
    gfx_fill(233, 158, 31, 12, HEX(0xA8794C));
    gfx_fill(233, 172, 31, 14, HEX(0x795337));
    gfx_fill(247, 158, 3, 28, GOLD);
    gfx_fill(244, 170, 9, 6, GOLD);

    gfx_rrect(104, 151, 105, 43, 5, HEX(0x8A3F35), 256);
    gfx_rrect(110, 157, 93, 31, 3, HEX(0xC08B53), 256);
    gfx_fill(154, 159, 5, 27, HEX(0x8A3F35));
    gfx_fill(116, 171, 81, 2, HEX(0x8A3F35));

    gfx_fill(144, 200, 32, 28, HEX(0x795337));
    gfx_fill(148, 201, 24, 15, HEX(0xA65335));
    gfx_fill(148, 216, 24, 12, HEX(0x75452F));
    gfx_fill(165, 208, 3, 3, GOLD);
}

/* Inn interior. */
static void draw_inn(void) {
    gfx_fill(0, 0, SCREEN_W, SCREEN_H, HEX(0x68452F));

    for (int y = 28; y < 224; y += 16) {
        gfx_fill(0, y, SCREEN_W, 1, HEX(0x4F3528));

        for (int x = (y % 32 == 28 ? 0 : 16);
             x < SCREEN_W; x += 32)
            gfx_fill(x, y, 1, 16, HEX(0x4F3528));
    }

    gfx_fill(24, 24, 272, 18, HEX(0xA8794C));
    gfx_fill(24, 40, 12, 176, HEX(0x8B6240));
    gfx_fill(284, 40, 12, 176, HEX(0x8B6240));
    gfx_fill(24, 216, 112, 12, HEX(0x8B6240));
    gfx_fill(184, 216, 112, 12, HEX(0x8B6240));
    gfx_fill(24, 40, 272, 3, HEX(0x493126));
    gfx_fill(24, 211, 272, 3, HEX(0x493126));

    gfx_fill(24, 75, 272, 3, HEX(0x795337));
    gfx_fill(24, 145, 12, 3, HEX(0x795337));
    gfx_fill(284, 145, 12, 3, HEX(0x795337));

    gfx_fill(42, 45, 38, 24, HEX(0x795337));
    gfx_fill(46, 49, 30, 16, HEX(0x78B5C5));
    gfx_fill(60, 49, 2, 16, WHITE);
    gfx_fill(46, 56, 30, 2, WHITE);

    gfx_fill(225, 45, 38, 24, HEX(0x795337));
    gfx_fill(229, 49, 30, 16, HEX(0x78B5C5));
    gfx_fill(243, 49, 2, 16, WHITE);
    gfx_fill(229, 56, 30, 2, WHITE);

    gfx_fill(123, 28, 74, 20, HEX(0x795337));
    gfx_fill(127, 31, 66, 14, HEX(0xD5B77D));
    gfx_text_center(&np_font_body, 160, 42, T("THE INN"), DARK, 256);

    gfx_fill(103, 78, 114, 17, HEX(0x493126));
    gfx_fill(100, 73, 120, 9, HEX(0xA8794C));
    gfx_fill(106, 82, 108, 10, HEX(0x795337));
    gfx_fill(110, 92, 5, 8, HEX(0x493126));
    gfx_fill(201, 92, 5, 8, HEX(0x493126));

    gfx_fill(151, 66, 18, 8, HEX(0x60442F));
    gfx_rrect(153, 62, 14, 12, 3, HEX(0x416B9A), 256);
    gfx_circle(160, 56, 6, HEX(0xE6B98B), 256);
    gfx_fill(154, 50, 12, 4, HEX(0x60442F));
    gfx_fill(155, 57, 2, 2, DARK);
    gfx_fill(163, 57, 2, 2, DARK);

    gfx_fill(87, 49, 20, 21, HEX(0x795337));
    gfx_fill(87, 58, 20, 3, HEX(0xA8794C));
    gfx_fill(90, 52, 5, 5, HEX(0x397A9B));
    gfx_fill(98, 52, 5, 5, GOLD);
    gfx_fill(90, 63, 5, 5, HEX(0x6BA64B));
    gfx_fill(98, 63, 5, 5, HEX(0xB34B35));

    gfx_fill(213, 49, 20, 21, HEX(0x795337));
    gfx_fill(213, 58, 20, 3, HEX(0xA8794C));
    gfx_fill(216, 52, 5, 5, HEX(0x397A9B));
    gfx_fill(224, 52, 5, 5, GOLD);
    gfx_fill(216, 63, 5, 5, HEX(0x6BA64B));
    gfx_fill(224, 63, 5, 5, HEX(0xB34B35));

    gfx_fill(49, 118, 55, 8, HEX(0xA8794C));
    gfx_fill(54, 126, 45, 20, HEX(0x795337));
    gfx_fill(55, 145, 7, 8, HEX(0x493126));
    gfx_fill(91, 145, 7, 8, HEX(0x493126));
    gfx_fill(44, 126, 8, 13, HEX(0xA8794C));
    gfx_fill(100, 126, 8, 13, HEX(0xA8794C));

    gfx_fill(216, 118, 55, 8, HEX(0xA8794C));
    gfx_fill(221, 126, 45, 20, HEX(0x795337));
    gfx_fill(222, 145, 7, 8, HEX(0x493126));
    gfx_fill(258, 145, 7, 8, HEX(0x493126));
    gfx_fill(211, 126, 8, 13, HEX(0xA8794C));
    gfx_fill(267, 126, 8, 13, HEX(0xA8794C));

    gfx_circle(72, 116, 5, HEX(0xD5B77D), 256);
    gfx_circle(238, 116, 5, HEX(0xB34B35), 256);
    gfx_fill(83, 115, 5, 7, HEX(0x397A9B));
    gfx_fill(249, 115, 5, 7, HEX(0x397A9B));

    gfx_fill(245, 43, 36, 45, HEX(0x795337));
    gfx_fill(250, 49, 26, 33, HEX(0x40312B));
    gfx_fill(252, 70, 22, 7, HEX(0x777C80));
    gfx_fill(254, 61, 7, 11, HEX(0xD45D32));
    gfx_fill(263, 56, 7, 16, GOLD);
    gfx_fill(270, 63, 4, 9, HEX(0xD45D32));
    gfx_fill(248, 85, 31, 5, HEX(0xA8794C));

    gfx_rrect(111, 119, 98, 65, 5, HEX(0x8A3F35), 256);
    gfx_rrect(117, 125, 86, 53, 4, HEX(0xB8794D), 256);
    gfx_fill(157, 127, 5, 49, HEX(0x8A3F35));
    gfx_fill(120, 150, 80, 3, HEX(0x8A3F35));

    gfx_fill(42, 91, 12, 12, HEX(0x795337));
    gfx_fill(45, 84, 7, 9, HEX(0x4B8A42));
    gfx_circle(48, 83, 5, HEX(0x6BA64B), 256);

    gfx_fill(267, 91, 12, 12, HEX(0x795337));
    gfx_fill(270, 84, 7, 9, HEX(0x4B8A42));
    gfx_circle(273, 83, 5, HEX(0x6BA64B), 256);

    gfx_fill(136, 192, 48, 22, HEX(0x8A3F35));
    gfx_fill(142, 196, 36, 14, HEX(0xC08B53));
    gfx_fill(136, 214, 48, 14, HEX(0x795337));
    gfx_fill(142, 215, 36, 13, HEX(0xA8794C));
}

/* General store interior. */
static void draw_store(void) {
    gfx_fill(0, 0, SCREEN_W, SCREEN_H, HEX(0x806044));

    for (int y = 28; y < 224; y += 16) {
        gfx_fill(0, y, SCREEN_W, 1, HEX(0x60452F));

        for (int x = (y % 32 == 28 ? 0 : 16);
             x < SCREEN_W; x += 32)
            gfx_fill(x, y, 1, 16, HEX(0x60452F));
    }

    gfx_fill(24, 24, 272, 18, HEX(0xB99B68));
    gfx_fill(24, 40, 12, 176, HEX(0xA8794C));
    gfx_fill(284, 40, 12, 176, HEX(0xA8794C));
    gfx_fill(24, 216, 112, 12, HEX(0xA8794C));
    gfx_fill(184, 216, 112, 12, HEX(0xA8794C));

    gfx_fill(24, 40, 272, 3, HEX(0x60452F));
    gfx_fill(24, 211, 272, 3, HEX(0x60452F));

    gfx_fill(91, 27, 138, 22, HEX(0x795337));
    gfx_fill(96, 31, 128, 14, HEX(0xD5B77D));
    gfx_text_center(&np_font_body, 160, 42,
                    T("GENERAL STORE"), DARK, 256);

    gfx_fill(43, 49, 234, 29, HEX(0x795337));
    gfx_fill(43, 60, 234, 4, HEX(0xA8794C));

    gfx_fill(51, 52, 12, 7, HEX(0x397A9B));
    gfx_fill(70, 52, 12, 7, GOLD);
    gfx_fill(91, 52, 12, 7, HEX(0x6BA64B));
    gfx_fill(112, 52, 12, 7, HEX(0xB34B35));
    gfx_fill(135, 52, 12, 7, HEX(0x397A9B));
    gfx_fill(158, 52, 12, 7, GOLD);
    gfx_fill(181, 52, 12, 7, HEX(0x6BA64B));
    gfx_fill(204, 52, 12, 7, HEX(0xB34B35));
    gfx_fill(227, 52, 12, 7, HEX(0x397A9B));
    gfx_fill(250, 52, 12, 7, GOLD);

    gfx_fill(51, 67, 12, 7, HEX(0xB34B35));
    gfx_fill(75, 67, 12, 7, HEX(0x397A9B));
    gfx_fill(99, 67, 12, 7, GOLD);
    gfx_fill(123, 67, 12, 7, HEX(0x6BA64B));
    gfx_fill(147, 67, 12, 7, HEX(0xB34B35));
    gfx_fill(171, 67, 12, 7, HEX(0x397A9B));
    gfx_fill(195, 67, 12, 7, GOLD);
    gfx_fill(219, 67, 12, 7, HEX(0x6BA64B));
    gfx_fill(243, 67, 12, 7, HEX(0xB34B35));

    gfx_fill(43, 91, 31, 54, HEX(0x795337));
    gfx_fill(43, 110, 31, 4, HEX(0xA8794C));
    gfx_fill(48, 96, 8, 10, HEX(0x397A9B));
    gfx_fill(61, 96, 8, 10, GOLD);
    gfx_fill(48, 117, 8, 10, HEX(0x6BA64B));
    gfx_fill(61, 117, 8, 10, HEX(0xB34B35));

    gfx_fill(246, 91, 31, 54, HEX(0x795337));
    gfx_fill(246, 110, 31, 4, HEX(0xA8794C));
    gfx_fill(251, 96, 8, 10, GOLD);
    gfx_fill(264, 96, 8, 10, HEX(0x397A9B));
    gfx_fill(251, 117, 8, 10, HEX(0xB34B35));
    gfx_fill(264, 117, 8, 10, HEX(0x6BA64B));

    gfx_fill(91, 95, 138, 25, HEX(0x60452F));
    gfx_fill(87, 89, 146, 9, HEX(0xB88752));
    gfx_fill(97, 100, 126, 15, HEX(0x795337));

    /* Shopkeeper behind the counter. */
    gfx_fill(151, 82, 18, 8, HEX(0x60442F));
    gfx_rrect(153, 77, 14, 12, 3, HEX(0x8B6945), 256);
    gfx_circle(160, 71, 6, HEX(0xE6B98B), 256);
    gfx_fill(154, 65, 12, 4, HEX(0x60442F));
    gfx_fill(155, 72, 2, 2, DARK);
    gfx_fill(163, 72, 2, 2, DARK);

    gfx_fill(105, 145, 110, 8, HEX(0xA8794C));
    gfx_fill(112, 153, 96, 24, HEX(0x795337));
    gfx_fill(117, 141, 12, 5, GOLD);
    gfx_fill(143, 141, 12, 5, HEX(0x6BA64B));
    gfx_fill(170, 141, 12, 5, HEX(0x397A9B));
    gfx_fill(197, 141, 12, 5, HEX(0xB34B35));

    gfx_fill(136, 192, 48, 22, HEX(0x8A3F35));
    gfx_fill(142, 196, 36, 14, HEX(0xC08B53));
    gfx_fill(136, 214, 48, 14, HEX(0x795337));
    gfx_fill(142, 215, 36, 13, HEX(0xA8794C));
}

static void draw_prompt(const char *message) {
    gfx_fill(35, 202, 250, 22, DARK);
    gfx_text_center(&np_font_small, 160, 216, message, WHITE, 256);
}

/* Draw the conversation box over the current scene. */
static void draw_dialogue(void) {
    if (!dialogue_active)
        return;

    gfx_fill_alpha(0, 0, SCREEN_W, SCREEN_H, 0, 150);
    gfx_rrect(18, 151, 284, 76, 8, BLUE, 256);

    gfx_text(&np_font_body, 32, 170, dialogue_name, GOLD, 256);
    gfx_text(&np_font_small, 32, 190, dialogue_line1, WHITE, 256);
    gfx_text(&np_font_small, 32, 207, dialogue_line2, WHITE, 256);

    gfx_text_center(&np_font_small, 224, 219,
                    T("OK: Next  Back: Close"), GOLD, 256);
}

static void draw_chest_menu(void) {
    gfx_fill_alpha(0, 0, SCREEN_W, SCREEN_H, 0, 180);
    gfx_rrect(20, 25, 280, 190, 10, BLUE, 256);

    gfx_text_center(&np_font_title, 160, 45, T("Storage chest"), GOLD, 256);
    gfx_text_center(&np_font_body, 180, 70, T("Your bag"), GOLD, 256);
    gfx_text_center(&np_font_body, 260, 70, T("Chest"), GOLD, 256);

    char space_text[20];
    snprintf(space_text, sizeof(space_text), "%d/%d",
             bag_space_left(), BAG_CAPACITY);

    gfx_text_center(&np_font_small, 180, 87, space_text, WHITE, 256);
    gfx_text(&np_font_small, 37, 73, T("Item"), WHITE, 256);

    for (int i = 0; i < ITEM_COUNT; i++) {
        int y = 101 + i * 17;

        if (i == chest_selection)
            gfx_rrect(30, y - 9, 260, 17, 4,
                      HEX(0x536783), 256);

        gfx_text(&np_font_small, 37, y, item_names[i], WHITE, 256);

        char bag_text[8], chest_text[8];
        snprintf(bag_text, sizeof(bag_text), "x%d", inventory[i]);
        snprintf(chest_text, sizeof(chest_text), "x%d", chest_items[i]);

        gfx_text(&np_font_small, 174, y, bag_text, GOLD, 256);
        gfx_text(&np_font_small, 254, y, chest_text, GOLD, 256);
    }

    gfx_fill(30, 188, 260, 1, HEX(0x8797AA));

    gfx_text_center(
        &np_font_small, 160, 201,
        chest_notice[0] ? chest_notice :
        T("Up/Down: select  Left/Right: side"),
        chest_notice[0] ? GOLD : WHITE, 256
    );
}

static void draw_inventory(void) {
    gfx_fill_alpha(0, 0, SCREEN_W, SCREEN_H, 0, 190);
    gfx_rrect(24, 18, 272, 204, 10, BLUE, 256);

    gfx_text_center(&np_font_title, 160, 39, T("Inventory"), GOLD, 256);

    char space_text[32];
    snprintf(space_text, sizeof(space_text), "Bag space: %d/%d",
             bag_space_left(), BAG_CAPACITY);

    gfx_text_center(&np_font_body, 160, 67, space_text, WHITE, 256);

    if (inventory_count() == 0) {
        gfx_text_center(&np_font_body, 160, 119,
                        T("Your bag is empty."), HEX(0xD5DFEA), 256);
        gfx_text_center(&np_font_small, 160, 147,
                        T("Visit your storage chest"), HEX(0xB9C9DD), 256);
        gfx_text_center(&np_font_small, 160, 205,
                        T("Back: close"), HEX(0xD5DFEA), 256);
        return;
    }

    gfx_text(&np_font_small, 42, 87, T("ITEM"), HEX(0xB9C9DD), 256);
    gfx_text(&np_font_small, 250, 87, T("QTY"), HEX(0xB9C9DD), 256);

    int row = 0;

    for (int i = 0; i < ITEM_COUNT; i++) {
        if (inventory[i] <= 0)
            continue;

        int y = 111 + row * 19;

        if (i == inventory_selection)
            gfx_rrect(34, y - 11, 252, 19, 4,
                      HEX(0x536783), 256);

        gfx_text(&np_font_small, 45, y, item_names[i], WHITE, 256);

        char quantity[12];
        snprintf(quantity, sizeof(quantity), "x%d", inventory[i]);

        gfx_text(&np_font_small, 254, y, quantity, GOLD, 256);
        row++;
    }

    gfx_fill(36, 169, 248, 1, HEX(0x8797AA));
    gfx_text_center(&np_font_small, 160, 185,
                    item_descriptions[inventory_selection], WHITE, 256);
    gfx_text_center(&np_font_small, 160, 205,
                    T("Up/Down: browse   Back: close"),
                    HEX(0xD5DFEA), 256);
}

static void draw_house_scene(void) {
    draw_house();

    camera_x = 0;
    camera_y = 0;

    draw_player();

    gfx_fill(0, 0, SCREEN_W, 20, DARK);
    gfx_text(&np_font_body, 8, 15, T("FAMILY FARMHOUSE"), GOLD, 256);

    char day_text[16];
    snprintf(day_text, sizeof(day_text), "DAY %d", day_count);
    gfx_text(&np_font_small, 265, 15, day_text, WHITE, 256);

    draw_health();

    if (state == CHEST) {
        draw_chest_menu();
        return;
    }

    gfx_fill(0, 224, SCREEN_W, 16, DARK);
    gfx_text_center(&np_font_small, 160, 235,
                    T("Arrows: move   Back: leave"), WHITE, 256);

    if (player_x >= 105 && player_x <= 125 &&
        player_y >= 55 && player_y <= 116)
        draw_prompt(T("OK: Rest in bed"));
    else if (player_x >= 204 && player_x <= 224 &&
             player_y >= 150 && player_y <= 196)
        draw_prompt(T("OK: Open storage chest"));
    else if (player_x >= 204 && player_x <= 221 &&
             player_y >= 48 && player_y <= 100)
        draw_prompt(fire_lit ? T("OK: Extinguish fireplace") :
                               T("OK: Light fireplace"));
    else if (player_x >= 136 && player_x <= 184 &&
             player_y >= 176 && player_y <= 205)
        draw_prompt(T("OK: Leave farmhouse"));

    if (message_timer > 0) {
        gfx_fill(25, 176, 270, 23, DARK);
        gfx_text_center(&np_font_small, 160, 190,
                        status_message, GOLD, 256);
    }
}

static void draw_inn_scene(void) {
    draw_inn();

    camera_x = 0;
    camera_y = 0;

    draw_player();

    gfx_fill(0, 0, SCREEN_W, 20, DARK);
    gfx_text(&np_font_body, 8, 15, T("GREENLANDS INN"), GOLD, 256);

    draw_health();

    gfx_fill(0, 224, SCREEN_W, 16, DARK);
    gfx_text_center(&np_font_small, 160, 235,
                    T("Arrows: move   Back: leave"), WHITE, 256);

    if (player_x >= 136 && player_x <= 184 &&
        player_y >= 176 && player_y <= 205)
        draw_prompt(T("OK: Leave the inn"));
}

static void draw_store_scene(void) {
    draw_store();

    camera_x = 0;
    camera_y = 0;

    draw_player();

    gfx_fill(0, 0, SCREEN_W, 20, DARK);
    gfx_text(&np_font_body, 8, 15, T("GENERAL STORE"), GOLD, 256);

    draw_health();

    gfx_fill(0, 224, SCREEN_W, 16, DARK);
    gfx_text_center(&np_font_small, 160, 235,
                    T("Arrows: move   Back: leave"), WHITE, 256);

    if (near_shopkeeper())
        draw_prompt(T("OK: Talk to shopkeeper"));
    else if (player_x >= 136 && player_x <= 184 &&
             player_y >= 176 && player_y <= 205)
        draw_prompt(T("OK: Leave the store"));
}

static void menu_choice(int y, const char *label, bool selected) {
    if (selected)
        gfx_rrect(100, y - 12, 120, 25, 8, GOLD, 256);

    gfx_text_center(&np_font_body, 160, y, label,
                    selected ? DARK : WHITE, 256);
}

static void scene(void *ctx) {
    gfx_fill(0, 0, SCREEN_W, SCREEN_H, GRASS);

    if (state == HOUSE || state == CHEST) {
        draw_house_scene();
    }
    else if (state == INN) {
        draw_inn_scene();
    }
    else if (state == STORE) {
        draw_store_scene();
    }
    else if (state == PLAY || state == PAUSE) {
        draw_world();
        draw_player();

        gfx_fill(0, 0, SCREEN_W, 20, DARK);
        gfx_text(&np_font_body, 8, 15, T("GREENLANDS"), GOLD, 256);

        draw_health();

        gfx_text_center(&np_font_small, 160, 235,
                        T("Arrows: move   Back: pause"), WHITE, 256);

        if (player_x >= 72 && player_x <= 104 &&
            player_y >= 88 && player_y <= 132) {
            gfx_fill(55, 202, 210, 25, DARK);
            gfx_text_center(&np_font_small, 160, 219,
                            T("OK: Enter farmhouse"), WHITE, 256);
        }
        else if (player_x >= 360 && player_x <= 392 &&
                 player_y >= 264 && player_y <= 296) {
            gfx_fill(55, 202, 210, 25, DARK);
            gfx_text_center(&np_font_small, 160, 219,
                            T("OK: Enter the inn"), WHITE, 256);
        }
        else if (player_x >= 456 && player_x <= 488 &&
                 player_y >= 264 && player_y <= 296) {
            gfx_fill(55, 202, 210, 25, DARK);
            gfx_text_center(&np_font_small, 160, 219,
                            T("OK: Enter general store"), WHITE, 256);
        }
        else if (nearby_villager() >= 0) {
            gfx_fill(55, 202, 210, 25, DARK);
            gfx_text_center(&np_font_small, 160, 219,
                            T("OK: Talk"), WHITE, 256);
        }
    }

    if (state == TITLE) {
        gfx_vgrad(0, 0, SCREEN_W, SCREEN_H,
                  0x18243B, 0x34445C);

        gfx_rrect(45, 55, 230, 130, 15, BLUE, 256);

        gfx_text_center(&np_font_title, 160, 91,
                        T("Fantasy RPG"), GOLD, 256);

        gfx_text_center(&np_font_body, 160, 119,
                        T("A new adventure awaits"), WHITE, 256);

        menu_choice(163, T("Start game"), true);
    }
    else if (state == PAUSE) {
        gfx_fill_alpha(0, 0, SCREEN_W, SCREEN_H, 0, 150);
        gfx_rrect(70, 65, 180, 110, 14, BLUE, 256);

        gfx_text_center(&np_font_title, 160, 91,
                        T("Paused"), GOLD, 256);

        menu_choice(126, T("Resume"), selection == 0);
        menu_choice(155, T("Title screen"), selection == 1);
    }
    else if (state == INVENTORY) {
        draw_inventory();
    }

    /* Draw dialogue last so it appears above the game scene. */
    if (dialogue_active)
        draw_dialogue();
}

static void tick_outside(uint64_t keys) {
    int dx = (keys & KEY(eadk_key_right) ? 1 : 0)
           - (keys & KEY(eadk_key_left) ? 1 : 0);

    int dy = (keys & KEY(eadk_key_down) ? 1 : 0)
           - (keys & KEY(eadk_key_up) ? 1 : 0);

    int speed = (dx && dy) ? 1 : 2;

    int nx = player_x + dx * speed;
    int ny = player_y + dy * speed;

    if (can_move(nx, player_y)) player_x = nx;
    if (can_move(player_x, ny)) player_y = ny;

    update_camera();
}

static void tick_house(uint64_t keys) {
    int dx = (keys & KEY(eadk_key_right) ? 1 : 0)
           - (keys & KEY(eadk_key_left) ? 1 : 0);

    int dy = (keys & KEY(eadk_key_down) ? 1 : 0)
           - (keys & KEY(eadk_key_up) ? 1 : 0);

    int speed = (dx && dy) ? 1 : 2;

    int nx = player_x + dx * speed;
    int ny = player_y + dy * speed;

    if (house_can_move(nx, player_y)) player_x = nx;
    if (house_can_move(player_x, ny)) player_y = ny;

    if (fire_lit)
        fire_frame = (fire_frame + 1) % 12;

    if (message_timer > 0)
        message_timer--;
}

static void tick_inn(uint64_t keys) {
    int dx = (keys & KEY(eadk_key_right) ? 1 : 0)
           - (keys & KEY(eadk_key_left) ? 1 : 0);

    int dy = (keys & KEY(eadk_key_down) ? 1 : 0)
           - (keys & KEY(eadk_key_up) ? 1 : 0);

    int speed = (dx && dy) ? 1 : 2;

    int nx = player_x + dx * speed;
    int ny = player_y + dy * speed;

    if (inn_can_move(nx, player_y)) player_x = nx;
    if (inn_can_move(player_x, ny)) player_y = ny;
}

static void tick_store(uint64_t keys) {
    int dx = (keys & KEY(eadk_key_right) ? 1 : 0)
           - (keys & KEY(eadk_key_left) ? 1 : 0);

    int dy = (keys & KEY(eadk_key_down) ? 1 : 0)
           - (keys & KEY(eadk_key_up) ? 1 : 0);

    int speed = (dx && dy) ? 1 : 2;

    int nx = player_x + dx * speed;
    int ny = player_y + dy * speed;

    if (store_can_move(nx, player_y)) player_x = nx;
    if (store_can_move(player_x, ny)) player_y = ny;
}

int main(void) {
    np_app_begin();

    color_t *their_strip = gfx_buf;
    gfx_buf = strip;

    uint64_t held = eadk_keyboard_scan();
    uint32_t next = (uint32_t)eadk_timing_millis();

    for (;;) {
        uint64_t keys = eadk_keyboard_scan();
        uint64_t hit = keys & ~held;

        held = keys;

        if (hit & (KEY(eadk_key_home) | KEY(eadk_key_on_off)))
            break;

        bool ok = hit & (KEY(eadk_key_ok) | KEY(eadk_key_exe));
        bool back = hit & KEY(eadk_key_back);

        /* Dialogue takes priority over all other controls. */
        if (dialogue_active) {
            if (back)
                close_dialogue();
            else if (ok)
                advance_dialogue();
        }
        else if ((state == PLAY || state == HOUSE ||
                  state == INN || state == STORE) &&
                 (hit & KEY(eadk_key_var))) {
            open_inventory();
        }
        else if (state == INVENTORY) {
            if (back)
                close_inventory();
            else if (hit & KEY(eadk_key_up))
                move_inventory_selection(-1);
            else if (hit & KEY(eadk_key_down))
                move_inventory_selection(1);
        }
        else if (state == TITLE && ok) {
            new_game();
        }
        else if (state == PLAY && back) {
            state = PAUSE;
            selection = 0;
        }
        else if (state == PLAY && ok) {
            if (player_x >= 72 && player_x <= 104 &&
                player_y >= 88 && player_y <= 132) {
                enter_house();
            }
            else if (player_x >= 360 && player_x <= 392 &&
                     player_y >= 264 && player_y <= 296) {
                enter_inn();
            }
            else if (player_x >= 456 && player_x <= 488 &&
                     player_y >= 264 && player_y <= 296) {
                enter_store();
            }
            else {
                int npc = nearby_villager();

                if (npc >= 0)
                    start_villager_dialogue(npc);
            }
        }
        else if (state == HOUSE && ok) {
            if (player_x >= 105 && player_x <= 125 &&
                player_y >= 55 && player_y <= 116) {
                health = 100;
                day_count++;
                status_message = T("You rested. A new day begins!");
                message_timer = 120;
            }
            else if (player_x >= 204 && player_x <= 224 &&
                     player_y >= 150 && player_y <= 196) {
                chest_side = 0;
                chest_selection = 0;
                chest_notice = "";
                state = CHEST;
            }
            else if (player_x >= 204 && player_x <= 221 &&
                     player_y >= 48 && player_y <= 100) {
                fire_lit = !fire_lit;

                status_message = fire_lit ?
                    T("The fireplace is lit!") :
                    T("The fireplace is extinguished!");

                message_timer = 120;
            }
            else if (player_x >= 136 && player_x <= 184 &&
                     player_y >= 176 && player_y <= 205) {
                leave_house();
            }
        }
        else if (state == HOUSE && back) {
            leave_house();
        }
        else if (state == INN && ok) {
            if (player_x >= 136 && player_x <= 184 &&
                player_y >= 176 && player_y <= 205)
                leave_inn();
        }
        else if (state == INN && back) {
            leave_inn();
        }
        else if (state == STORE && ok) {
            if (near_shopkeeper()) {
                start_shopkeeper_dialogue();
            }
            else if (player_x >= 136 && player_x <= 184 &&
                     player_y >= 176 && player_y <= 205) {
                leave_store();
            }
        }
        else if (state == STORE && back) {
            leave_store();
        }
        else if (state == CHEST) {
            if (back) {
                state = HOUSE;
                chest_notice = "";
            }
            else if (hit & KEY(eadk_key_left)) {
                chest_side = 0;
                chest_notice = "";
            }
            else if (hit & KEY(eadk_key_right)) {
                chest_side = 1;
                chest_notice = "";
            }
            else if (hit & KEY(eadk_key_up)) {
                chest_selection =
                    (chest_selection + ITEM_COUNT - 1) % ITEM_COUNT;
                chest_notice = "";
            }
            else if (hit & KEY(eadk_key_down)) {
                chest_selection =
                    (chest_selection + 1) % ITEM_COUNT;
                chest_notice = "";
            }
            else if (ok) {
                transfer_item();
            }
        }
        else if (state == PAUSE) {
            if (hit & KEY(eadk_key_up))
                selection = (selection + 1) % 2;

            if (hit & KEY(eadk_key_down))
                selection = (selection + 1) % 2;

            if (back || (ok && selection == 0))
                state = PLAY;
            else if (ok && selection == 1)
                state = TITLE;
        }

        uint32_t now = (uint32_t)eadk_timing_millis();

        for (int i = 0; i < 5 && (int32_t)(now - next) >= 0;
             i++, next += TICK_MS) {

            if (!dialogue_active) {
                if (state == PLAY)
                    tick_outside(keys);
                else if (state == HOUSE)
                    tick_house(keys);
                else if (state == INN)
                    tick_inn(keys);
                else if (state == STORE)
                    tick_store(keys);
            }
        }

        if ((int32_t)(now - next) > 5 * TICK_MS)
            next = now;

        gfx_render(scene, 0, 0, SCREEN_H);
        eadk_timing_msleep(1);
    }

    gfx_buf = their_strip;
    return np_app_end();
}