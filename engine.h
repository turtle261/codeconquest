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

/* 3D Physics Game Engine */

#pragma once
#include "box3d/include/box3d/box3d.h"

#include "box3d/include/box3d/types.h"
#include "camera.h"
#include "common.h"
#include "include/raylib.h"
#include "include/raymath.h"
#include "include/rcamera.h"
#include "include/rlgl.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define VEC3GROUND (Vector3){0.0f, 0.0f, 0.0f}

#define BACKGROUND_COLOR RAYWHITE
#define GROUND_COLOR DARKGRAY

#define GROUND_TILE_SIZE                                                       \
  4.0f /* world units covered by one copy of ground.png */

#define MAP_SQUARE_SIZE 2048.0f

static inline void draw_ground(Texture2D tex, Vector3 c, Vector2 size) {
  float hx = size.x / 2, hz = size.y / 2;
  float u = size.x / GROUND_TILE_SIZE, v = size.y / GROUND_TILE_SIZE;

  rlSetTexture(tex.id);
  rlBegin(RL_QUADS);
  rlColor4ub(255, 255, 255, 255);
  rlNormal3f(0.0f, 1.0f, 0.0f);
  rlTexCoord2f(0, 0);
  rlVertex3f(c.x - hx, c.y, c.z - hz);
  rlTexCoord2f(0, v);
  rlVertex3f(c.x - hx, c.y, c.z + hz);
  rlTexCoord2f(u, v);
  rlVertex3f(c.x + hx, c.y, c.z + hz);
  rlTexCoord2f(u, 0);
  rlVertex3f(c.x + hx, c.y, c.z - hz);
  rlEnd();
  rlSetTexture(0);
}

static inline char want_window_open(void) { return !WindowShouldClose(); }

typedef struct Entity Entity;
typedef struct AssetDef {
  const char *model_source;
  float scale;
} AssetDef;

typedef struct EntityDef {
  float scale;
  Model model;
  b3HullData *hull;
} EntityDef;

typedef struct World {
  /* Physics Componenents*/
  b3WorldId world_id;
  b3BoxHull ground_box;
  b3BodyId ground_id;
  /* Rendering Components */
  Camera camera;
  Color background_color;
  uint8_t fps; // Max 255 FPS...
  unsigned resolution
      : 24; // Left 12 bits=width, Right 12 = height; max 4095x4095
  Texture2D ground_texture;
  EntityDef *entity_definitions;
  uint8_t defined_entity_count;
  uint32_t num_entities : 20; // Max entities is (2^20)-1
  Entity **array_of_entities;
} World;

/* Once a model is loaded by Raylib, we need to convert it's shape into a
 * physical hull for the physics engine. This does that. */
static inline b3HullData *hull_from_mesh(Mesh mesh, Vector3 scale) {
  b3Vec3 *pts = malloc(mesh.vertexCount * sizeof(b3Vec3));
  for (int i = 0; i < mesh.vertexCount; i++) {
    pts[i] = (b3Vec3){mesh.vertices[i * 3 + 0] * scale.x,
                      mesh.vertices[i * 3 + 1] * scale.y,
                      mesh.vertices[i * 3 + 2] * scale.z};
  }
  b3HullData *hull = b3CreateHull(
      pts, mesh.vertexCount,
      44); // check what the 64 limit means (it means max vertex count)
  free(pts);
  return hull;
}

/* Create and begin rendering a default world (3D, 10m/s downwards gravity) */
World *create_world(unsigned char fps, unsigned short resolution_width,
                    unsigned short resolution_height, char *title,
                    const AssetDef *defs, uint8_t num_asset_defs) {
  if (resolution_width > 4095 || resolution_height > 4095) {
    return NULL;
  }
  World *retval = calloc(1, sizeof(World));
  retval->entity_definitions =
      calloc(MAX_UNIQUE_MODEL_SOURCES, sizeof(EntityDef));
  retval->array_of_entities = calloc(1048576, sizeof(Entity **));
  /* Return NULL if resolution inputs are invalid */

  retval->resolution = resolution_width;
  retval->resolution <<= 12; // Shift the width over
  retval->resolution += resolution_height;
  retval->fps = fps;

  b3WorldDef world_definition = b3DefaultWorldDef();
  retval->world_id = b3CreateWorld(&world_definition);
  b3BodyDef ground_definition = b3DefaultBodyDef();
  ground_definition.position = (b3Vec3){0.0f, -10.0f, 0.0f};
  retval->ground_id = b3CreateBody(retval->world_id, &ground_definition);
  retval->ground_box = b3MakeBoxHull(MAP_SQUARE_SIZE, 10.0f, MAP_SQUARE_SIZE);
  b3ShapeDef ground_shape_definition = b3DefaultShapeDef();
  b3CreateHullShape(retval->ground_id, &ground_shape_definition,
                    &retval->ground_box.base);

  camera_init(&retval->camera);

  retval->background_color = BACKGROUND_COLOR;
  SetConfigFlags(FLAG_VSYNC_HINT | FLAG_MSAA_4X_HINT);
  InitWindow(resolution_width, resolution_height, title);
  SetTargetFPS(retval->fps);
  // DisableCursor(); // Limit cursor to relative movement inside the window
  retval->ground_texture = LoadTexture("ground.png");
  GenTextureMipmaps(&retval->ground_texture);
  SetTextureFilter(retval->ground_texture, TEXTURE_FILTER_TRILINEAR);
  SetTextureFilter(retval->ground_texture, TEXTURE_FILTER_ANISOTROPIC_16X);
  SetTextureWrap(retval->ground_texture, TEXTURE_WRAP_REPEAT);
  retval->defined_entity_count = num_asset_defs;
  retval->num_entities = 0;

  /* Initialize Assets: load them into memory */
  for (uint8_t i = 0; i < num_asset_defs; ++i) {
    retval->entity_definitions[i].model = LoadModel(defs[i].model_source);
    retval->entity_definitions[i].scale = defs[i].scale;
    retval->entity_definitions[i].hull =
        hull_from_mesh(retval->entity_definitions[i].model.meshes[0],
                       (Vector3){defs[i].scale, defs[i].scale, defs[i].scale});
  }
  return retval;
}
void delete_world(World *this) {
  if (this) {
    /* Unload assets first */
    for (uint8_t i = 0; i < this->defined_entity_count; ++i) {
      b3DestroyHull(this->entity_definitions[i].hull); // this is our copy
      UnloadModel(this->entity_definitions[i].model);
    }
    free(this->entity_definitions);
    b3DestroyWorld(this->world_id);
    UnloadTexture(this->ground_texture);
    free(this);
    CloseWindow();
  }
}
/* DO NOT GIVE NULL */
void step_world(World *this) {
  camera_update(&this->camera);
  BeginDrawing();
  BeginMode3D(this->camera);
  ClearBackground(this->background_color);

  draw_ground(this->ground_texture, VEC3GROUND,
              (Vector2){this->ground_box.base.aabb.upperBound.x -
                            this->ground_box.base.aabb.lowerBound.x,
                        this->ground_box.base.aabb.upperBound.z -
                            this->ground_box.base.aabb.lowerBound.z});
  b3World_Step(this->world_id, TIMESTEP, SUBSTEP);
}

/* Runs a void function after 3d and before ending drawing. Can be NULL. */
void end_world_step(void (*draw_HUD)(void)) {
  EndMode3D();
  if (draw_HUD) {
    draw_HUD();
  }
  EndDrawing();
}
typedef struct Entity {
  const EntityDef *def;
  b3BodyId body_id;
  b3ShapeId shape_id;
} Entity;

/* Create an entity, register it's physics, to be passed to draw_entities
 * for rendering */
void create_entity(World *world, uint8_t entity_id, b3Vec3 position) {
  Entity *retval = calloc(1, sizeof(Entity));
  retval->def = &world->entity_definitions[entity_id];
  b3BodyDef bodyDef = b3DefaultBodyDef();
  bodyDef.type = b3_dynamicBody;
  bodyDef.position = position;
  b3ShapeDef shapeDef = b3DefaultShapeDef();
  shapeDef.density = 1.0f;
  shapeDef.baseMaterial.friction = 0.3f;
  retval->body_id = b3CreateBody(world->world_id, &bodyDef);
  retval->shape_id =
      b3CreateHullShape(retval->body_id, &shapeDef, retval->def->hull);

  world->array_of_entities[world->num_entities++] = retval;
}

/* Because once the entities are created, they are registered in the physical
 * world, they only need to be drawn. */
static inline void draw_entities(World *world) {
  uint32_t len = world->num_entities;
  for (uint32_t i = 0; i < len; ++i) {
    b3Quat q = b3Body_GetRotation(world->array_of_entities[i]->body_id);
    Vector3 axis = {0};
    float angle = 0;
    QuaternionToAxisAngle((Quaternion){q.v.x, q.v.y, q.v.z, q.s}, &axis,
                          &angle); // angle comes back in radians
    DrawModelEx(
        world->array_of_entities[i]->def->model,
        to_vec3(b3Body_GetPosition(world->array_of_entities[i]->body_id)), axis,
        angle * RAD2DEG,
        (Vector3){world->array_of_entities[i]->def->scale,
                  world->array_of_entities[i]->def->scale,
                  world->array_of_entities[i]->def->scale},
        WHITE);
  }
}

/* Specialized Entity types */

/* Resource Entities like Rocks and Oil Deposits, which contain resources */
struct resource_entity {
  Entity *base;
  uint16_t oil_amount;
  uint16_t stone_amount : 15;
  uint16_t silicon_amount : 15;
  uint16_t metal_amount : 15;
  uint8_t type : 3; // 1,2,3,4,5=ROCK, 6,7,8=OIL
};

/* Game entities include Buildings, NPCs, etc */
struct game_entity {
  Entity *base;
  uint16_t health; // Health = 65536.0f / health
  uint8_t is_enabled : 1;
  uint16_t type : 15;
};

struct player_resources {
  uint32_t resource_metal;
  uint32_t resource_stone;
  uint32_t resource_silicon;
  uint32_t resource_oil;
};
typedef struct Player {
  struct player_resources resources;
  char still_has_mainframe;   // if not, they lose.
  Entity **array_of_entities; // Entities with which the player controls
} Player;
