
#include "engine.h"
#include "include/raylib.h"
#include <stdio.h>
int main(void) {
  World *world = create_world(60, 1920, 1080, "hello world");

  Entity *list[2];
  list[0] = create_entity(world, "obj1.glb", (b3Vec3){0.0f, 24.0f, 17.0f});
  list[1] = create_entity(world, "obj1.glb", (b3Vec3){0.0f, 24.75f, 17.5f});

  while (want_window_open()) {
    step_world(world);
    draw_entities(list, 2);
    end_world_step();
  }
  delete_world(world);
}
