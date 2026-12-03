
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
#define MAP_W 20
#define MAP_H 15

/* Map tiles:
   0 = grass
   1 = path
   2 = water
   3 = tree
   4 = rock
*/

static const uint8_t map[MAP_H][MAP_W] = {
  {3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3},
  {3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3},
  {3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3},
  {3,0,0,0,0,0,0,0,0,2,2,2,2,0,0,0,0,0,0,3},
  {3,0,0,0,0,0,0,0,0,2,2,2,2,0,0,0,0,0,0,3},
  {3,0,1,1,1,1,1,1,1,1,0,0,0,0,0,0,0,0,0,3},
  {3,0,1,0,0,0,0,0,0,1,0,0,0,3,0,0,0,0,0,3},
  {3,0,1,0,0,0,0,0,0,1,0,0,0,3,0,0,0,0,0,3},
  {3,0,1,0,0,0,0,0,0,1,1,1,1,1,1,1,0,0,0,3},
  {3,0,1,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,3},
  {3,0,1,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,3},
  {3,0,1,1,1,1,1,1,0,0,0,0,0,0,0,1,0,0,0,3},
  {3,0,0,0,0,0,0,1,0,0,0,0,0,0,0,1,0,0,0,3},
  {3,0,0,0,0,0,0,1,1,1,1,1,1,1,1,1,0,0,0,3},
  {3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3,3}
};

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

  if (tx < 0 || tx >= MAP_W || ty < 0 || ty >= MAP_H)
    return true;

  int t = map[ty][tx];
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
  gfx_rrect(player_x - 6, player_y - 5, 12, 13, 3, DARK, 256);
  gfx_rrect(player_x - 5, player_y - 4, 10, 11, 3, HEX(0x397A9B), 256);
  gfx_circle(player_x, player_y - 8, 5, HEX(0xE6B98B), 256);
  gfx_fill(player_x - 3, player_y - 12, 6, 2, HEX(0x60442F));
  gfx_fill(player_x - 4, player_y + 7, 3, 3, DARK);
  gfx_fill(player_x + 1, player_y + 7, 3, 3, DARK);
}

/* Draw the entire map. */
static void draw_world(void) {
  for (int y = 0; y < MAP_H; y++) {
    for (int x = 0; x < MAP_W; x++) {
      draw_tile(x * TILE, y * TILE, map[y][x]);
    }
  }
}

static void menu_choice(int y, const char *label, bool selected) {
  if (selected)
    gfx_rrect(100, y - 12, 120, 25, 8, GOLD, 256);

  gfx_text_center(
    &np_font_body, 160, y, label,
    selected ? DARK : WHITE, 256
  );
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
