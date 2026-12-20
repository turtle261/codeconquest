
#include "engine.h"
#include "include/raylib.h"
#include <stdio.h>
int main(void) {
  World *world = create_world(60, 1920, 1080, "hello world");
  b3BodyDef bodyDef = b3DefaultBodyDef();
  bodyDef.type = b3_dynamicBody;
  bodyDef.position = (b3Vec3){0.0f, 4.0f, 0.0f};
  b3BodyId bodyId = b3CreateBody(world->world_id, &bodyDef);

  b3BoxHull dynamicBox = b3MakeCubeHull(1.0f);

  b3ShapeDef shapeDef = b3DefaultShapeDef();
  shapeDef.density = 1.0f;
  shapeDef.baseMaterial.friction = 0.3f;

  b3CreateHullShape(bodyId, &shapeDef, &dynamicBox.base);
  b3BodyDef bodyDef2 = b3DefaultBodyDef();
  bodyDef2.type = b3_dynamicBody;
  bodyDef2.position = (b3Vec3){0.0f, 1.0f, 2.0f};
  b3BodyId bodyId2 = b3CreateBody(world->world_id, &bodyDef2);

  b3BoxHull dynamicBox2 = b3MakeCubeHull(1.0f);

  b3ShapeDef shapeDef2 = b3DefaultShapeDef();
  shapeDef2.density = 1.0f;
  shapeDef2.baseMaterial.friction = 0.3f;
  Entity *list[2];
  list[0] = create_entity(world, "obj1.glb", (b3Vec3){0.0f, 24.0f, 17.0f});
  list[1] = create_entity(world, "obj1.glb", (b3Vec3){0.0f, 24.0f, 0.0f});

  b3CreateHullShape(bodyId2, &shapeDef2, &dynamicBox2.base);
  while (want_window_open()) {
    step_world(world);
    // b3Quat _rotation = b3Body_GetRotation(bodyId);
    DrawCube(
        to_vec3(b3Body_GetPosition(bodyId)),
        dynamicBox.base.aabb.upperBound.x - dynamicBox.base.aabb.lowerBound.x,
        dynamicBox.base.aabb.upperBound.y - dynamicBox.base.aabb.lowerBound.y,
        dynamicBox.base.aabb.upperBound.z - dynamicBox.base.aabb.lowerBound.z,
        RED);
    DrawCube(
        to_vec3(b3Body_GetPosition(bodyId2)),
        dynamicBox2.base.aabb.upperBound.x - dynamicBox2.base.aabb.lowerBound.x,
        dynamicBox2.base.aabb.upperBound.y - dynamicBox2.base.aabb.lowerBound.y,
        dynamicBox2.base.aabb.upperBound.z - dynamicBox2.base.aabb.lowerBound.z,
        RED);
    draw_entities(list, 2);
    end_world_step();
  }
  delete_world(world);
}
