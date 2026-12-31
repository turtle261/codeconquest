/*
Copyright (c) 2026 Noah Cashin <noahcashin@disroot.org>

Permission to use, copy, modify, and distribute this software for any
purpose with or without fee is hereby granted, provided that the above
copyright notice and this permission notice appear in all copies.

THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
*/

#define RAYGUI_IMPLEMENTATION
#include "common.h"
#include "engine.h"
#include "include/raylib.h"
#include <stdio.h>

int temu_main(int argc, char **argv);

char *gameargv;

int main(int argc, char **argv) {

  if (strncmp("temu", argv[0], 4) == 0) {
    return temu_main(argc, argv); /* For in-game terminal */
  }
  AssetDef BASEDEFS[MAX_UNIQUE_MODEL_SOURCES] = {
      {"assets/boulder1.glb", 2.0f, KIND_ROCK},
      {"assets/boulder2.glb", 2.0f, KIND_ROCK},
      {"assets/boulder3.glb", 2.0f, KIND_ROCK},
      {"assets/boulder4.glb", 2.0f, KIND_METAL},
      {"assets/bigboulder.glb", 3.0f, KIND_SILICON},
      {"assets/computer.glb", 4.0f, KIND_COMPUTER},
      {"assets/radio.glb", 3.0f, KIND_BUILDING},
      {"assets/warehouse.glb", 5.0f, KIND_BUILDING},
      {"assets/generator.glb", 3.0f, KIND_ROBOT}};
  World *world = create_world(60, 1920, 1080, "hello world", BASEDEFS, 9);
  gameargv = argv[0];

  for (unsigned i = 0; i < 8; i++) {
    create_entity(world, 0, (b3Vec3){0.0f + (i * 4), 2.0f, 0.0f}, 0);
  }
  for (unsigned i = 8; i < 16; i++) {
    create_entity(world, 1, (b3Vec3){0.0f + (i * 8), 2.0f, 8.0f}, 0);
  }
  for (unsigned i = 16; i < 24; i++) {
    create_entity(world, 2, (b3Vec3){0.0f + (i * 8), 16.0f, 16.0f}, 0);
  }
  for (unsigned i = 24; i < 32; i++) {
    create_entity(world, 3, (b3Vec3){0.0f + (i * 8), 16.0f, 4.0f}, 0);
  }
  for (unsigned i = 32; i < 40; i++) {
    create_entity(world, 4, (b3Vec3){0.0f + (i * 8), 16.0f, 2.0f}, 0);
  }
  create_entity(world, 5, (b3Vec3){-20.0f, 10.0f, 0.0f}, 1);
  create_entity(world, 6, (b3Vec3){20.0f, 10.0f, -10.0f}, 1);
  create_entity(world, 7, (b3Vec3){-20.0f, 10.0f, -15.0f}, 1);
  create_entity(world, 7, (b3Vec3){-20.0f, 20.0f, -15.0f}, 1);
  create_entity(world, 8, (b3Vec3){0.0f, 20.0f, 2.0f}, 1);
  SetExitKey(KEY_NULL);

  while (want_window_open()) {
    step_world(world);
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
        GetMouseX() >= BUILD_MENU_W) {
      pick_entity(world); // Enable picker
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
      world->build_choice = -1; /* cancel build */
    }
    draw_entities(world);
    end_world_step(world, selection_hud);
  }
  delete_world(world);
}
