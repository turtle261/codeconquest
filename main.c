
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
  while (want_window_open()) {
    step_world(world);
    // b3Quat _rotation = b3Body_GetRotation(bodyId);
    DrawCube(
        to_vec3(b3Body_GetPosition(bodyId)),
        dynamicBox.base.aabb.upperBound.x - dynamicBox.base.aabb.lowerBound.x,
        dynamicBox.base.aabb.upperBound.y - dynamicBox.base.aabb.lowerBound.y,
        dynamicBox.base.aabb.upperBound.z - dynamicBox.base.aabb.lowerBound.z,
        RED);
    end_world_step();
  }
  delete_world(world);
}
