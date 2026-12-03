
#include <eadk.h>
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
/* Map tiles:
   0 = grass
   1 = path
   2 = water
   3 = tree
   4 = rock
*/

static int map_tile(int x, int y) {
    if (x < 0 || x >= MAP_W || y < 0 || y >= MAP_H)
        return 3;

    /* Forest boundary */
    if (x == 0 || y == 0 || x == MAP_W - 1 || y == MAP_H - 1)
        return 3;

    /* Original pond */
    if (x >= 9 && x <= 12 && y >= 3 && y <= 4)
        return 2;

    /* Trees near the original path */
    if (x == 13 && y >= 6 && y <= 7)
        return 3;

    /* Original paths */
    if (y == 11 && x >= 2 && x <= 7) return 1;
    if (x == 7 && y >= 11 && y <= 13) return 1;
    if (x == 2 && y >= 5 && y <= 11) return 1;
    if (y == 5 && x >= 2 && x <= 9) return 1;
    if (x == 9 && y >= 5 && y <= 8) return 1;
    if (y == 8 && x >= 9 && x <= 15) return 1;
    if (x == 15 && y >= 8 && y <= 13) return 1;
    if (y == 13 && x >= 7 && x <= 25) return 1;

    /* New roads leading deeper into Greenlands */
    if (x == 25 && y >= 13 && y <= 22) return 1;
    if (y == 22 && x >= 25 && x <= 35) return 1;

    /* A second pond */
    if (x >= 29 && x <= 32 && y >= 4 && y <= 6)
        return 2;

    /* Small wooded areas */
    if (x >= 20 && x <= 22 && y >= 4 && y <= 7)
        return 3;

    if (x >= 31 && x <= 34 && y >= 10 && y <= 13)
        return 3;

    /* A few rocks */
    if ((x == 18 && y == 17) ||
        (x == 19 && y == 17) ||
        (x == 34 && y == 20))
        return 4;

    return 0;
}
static color_t strip[SCREEN_W * STRIP_H];

enum { TITLE, PLAY, PAUSE };

static int state = TITLE;
static int selection = 0;
static int player_x = 48;
static int player_y = 184;


/* Check whether a position is inside a solid map tile. */
static bool blocked(int x, int y) {
    int tx = x / TILE;
    int ty = y / TILE;

    int t = map_tile(tx, ty);

    return t == 2 || t == 3 || t == 4;
}

/* Collision checks at the four corners of the player. */
static bool can_move(int x, int y) {
  return !blocked(x - 5, y - 6) &&
         !blocked(x + 5, y - 6) &&
         !blocked(x - 5, y + 6) &&
         !blocked(x + 5, y + 6);
}

static void new_game(void) {
    player_x = 48;
    player_y = 184;

    camera_x = 0;
    camera_y = 0;

    selection = 0;
    state = PLAY;
}

/* Draw an individual map tile. */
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
}

/* Temporary player artwork. We'll replace this with pixel art later. */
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

/* Draw the entire map. */
static void draw_world(void) {
  for (int y = 0; y < MAP_H; y++) {
    for (int x = 0; x < MAP_W; x++) {
      draw_tile(x * TILE, y * TILE, map[y][x]);
    }
  }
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
}
static void update_camera(void) {
    int target_x = player_x - SCREEN_W / 2;
    int target_y = player_y - 184;

    int max_x = MAP_W * TILE - SCREEN_W;
    int max_y = MAP_H * TILE - SCREEN_H;

    if (target_x < 0) target_x = 0;
    if (target_y < 0) target_y = 0;

    if (target_x > max_x) target_x = max_x;
    if (target_y > max_y) target_y = max_y;

    /* Keep camera movement aligned to the tile grid. */
    camera_x = (target_x / TILE) * TILE;
    camera_y = (target_y / TILE) * TILE;
    update_camera();
}

static void scene(void *ctx) {
  gfx_fill(0, 0, SCREEN_W, SCREEN_H, GRASS);

  if (state != TITLE) {
    draw_world();
    draw_player();

    gfx_fill(0, 0, SCREEN_W, 20, DARK);
    gfx_text(&np_font_body, 8, 15, T("GREENLANDS"), GOLD, 256);

    gfx_text_center(
      &np_font_small, 160, 235,
      T("Arrows: move   Back: pause"),
      WHITE, 256
    );
  }

  if (state == TITLE) {
    gfx_vgrad(0, 0, SCREEN_W, SCREEN_H,
              0x18243B, 0x34445C);

    gfx_rrect(45, 55, 230, 130, 15, BLUE, 256);

    gfx_text_center(
      &np_font_title, 160, 91,
      T("Fantasy RPG"), GOLD, 256
    );

    gfx_text_center(
      &np_font_body, 160, 119,
      T("A new adventure awaits"),
      WHITE, 256
    );

    menu_choice(163, T("Start game"), true);
  }

  else if (state == PAUSE) {
    gfx_fill_alpha(0, 0, SCREEN_W, SCREEN_H, 0, 150);

    gfx_rrect(70, 65, 180, 110, 14, BLUE, 256);

    gfx_text_center(
      &np_font_title, 160, 91,
      T("Paused"), GOLD, 256
    );

    menu_choice(126, T("Resume"), selection == 0);
    menu_choice(155, T("Title screen"), selection == 1);
  }
}

/* One movement update. */
static void tick(uint64_t keys) {
  int dx = (keys & KEY(eadk_key_right) ? 1 : 0)
         - (keys & KEY(eadk_key_left) ? 1 : 0);

  int dy = (keys & KEY(eadk_key_down) ? 1 : 0)
         - (keys & KEY(eadk_key_up) ? 1 : 0);

  int speed = (dx && dy) ? 1 : 2;

  int nx = player_x + dx * speed;
  int ny = player_y + dy * speed;

  if (can_move(nx, player_y))
    player_x = nx;

  if (can_move(player_x, ny))
    player_y = ny;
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

    if (state == TITLE && ok) {
      new_game();
    }

    else if (state == PLAY && back) {
      state = PAUSE;
      selection = 0;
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
      if (state == PLAY)
        tick(keys);
    }

    if ((int32_t)(now - next) > 5 * TICK_MS)
      next = now;

    gfx_render(scene, 0, 0, SCREEN_H);
    eadk_timing_msleep(1);
  }

  gfx_buf = their_strip;
  return np_app_end();
}
