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
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-result"
#pragma GCC diagnostic ignored "-Wunused-function"
#include "include/raygui.h"
#pragma GCC diagnostic pop

#include "include/raylib.h"
#include "include/raymath.h"
#include "include/rcamera.h"
#include "include/rlgl.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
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
static inline uint64_t extra_rand(void) {
  uint64_t value = 0;
  for (unsigned short i = 0; i < 5; ++i) {
    uint64_t temp = value >> (64 - 15);
    value <<= 15;
    value += temp;
    value += (uint64_t)rand() &
             0x7FFF; // And it with 15 1s so it works also on Linux.
  }
  return value;
}

static inline char want_window_open(void) { return !WindowShouldClose(); }

typedef enum EntityKind {
  KIND_PROP = 0,
  KIND_ROCK,
  KIND_METAL,
  KIND_SILICON,
  KIND_OIL,
  KIND_BUILDING // Constructable structures like walls
} EntityKind;

typedef struct Entity Entity;

typedef struct AssetDef {
  const char *model_source;
  float scale;
  uint8_t kind;
} AssetDef;

typedef struct EntityDef {
  float scale;
  Model model;
  b3HullData *hull;
  uint8_t kind;
} EntityDef;

typedef struct Entity {
  const EntityDef *def;
  b3BodyId body_id;
  b3ShapeId shape_id;
  union {
    struct {
      uint16_t stone, metal, silicon;
    } resource_mineral;
    struct {
      uint32_t oil;
    } resource_oil;
    struct {
      float timer;
      uint8_t state : 6;
      uint8_t owner : 2; // 0 is player, 1..3 are other
      uint16_t health;
    } building;
  } as;
  uint8_t dead : 1;
} Entity;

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
  uint64_t seed;
  Entity *selected;
} World;

static inline void init_entity_specialties(Entity *e) {
  switch ((EntityKind)e->def->kind) {
  case KIND_ROCK:
    e->as.resource_mineral.stone = extra_rand() % 65535;
    e->as.resource_mineral.metal = extra_rand() % 16384;
    e->as.resource_mineral.silicon = extra_rand() % 16384;
    break;
  case KIND_METAL:
    e->as.resource_mineral.stone = extra_rand() % 32768;
    e->as.resource_mineral.metal = extra_rand() % 65535;
    e->as.resource_mineral.silicon = extra_rand() % 16384;
    break;
  case KIND_SILICON:
    e->as.resource_mineral.stone = extra_rand() % 32768;
    e->as.resource_mineral.metal = extra_rand() % 16384;
    e->as.resource_mineral.silicon = extra_rand() % 65535;
    break;
  case KIND_OIL:
    e->as.resource_oil.oil = extra_rand() % 524288;
    break;
  case KIND_BUILDING:
    e->as.building.health = 65535;
    break;
  default:
    break;
  }
}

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
static inline World *create_world(unsigned char fps,
                                  unsigned short resolution_width,
                                  unsigned short resolution_height, char *title,
                                  const AssetDef *defs,
                                  uint8_t num_asset_defs) {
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
  srand(RANDOM_SEED);
  retval->seed = extra_rand();
  srand(retval->seed);

  /* Initialize Assets: load them into memory */
  for (uint8_t i = 0; i < num_asset_defs; ++i) {
    retval->entity_definitions[i].model = LoadModel(defs[i].model_source);
    retval->entity_definitions[i].scale = defs[i].scale;
    retval->entity_definitions[i].kind = defs[i].kind;
    retval->entity_definitions[i].hull =
        hull_from_mesh(retval->entity_definitions[i].model.meshes[0],
                       (Vector3){defs[i].scale, defs[i].scale, defs[i].scale});
  }
  return retval;
}
static inline void delete_world(World *this) {
  if (this) {
    /* Unload assets first */
    for (uint8_t i = 0; i < this->defined_entity_count; ++i) {
      b3DestroyHull(this->entity_definitions[i].hull); // this is our copy
      UnloadModel(this->entity_definitions[i].model);
    }
    free(this->entity_definitions);
    for (uint32_t i = 0; i < this->num_entities; ++i) {
      free(this->array_of_entities[i]);
    }
    free(this->array_of_entities);
    b3DestroyWorld(this->world_id);
    UnloadTexture(this->ground_texture);
    free(this);
    CloseWindow();
  }
}

/* Create an entity, register it's physics, to be passed to draw_entities
 * for rendering */
static inline void create_entity(World *world, uint8_t entity_id,
                                 b3Vec3 position) {
  Entity *retval = calloc(1, sizeof(Entity));
  retval->def = &world->entity_definitions[entity_id];
  init_entity_specialties(retval);
  b3BodyDef bodyDef = b3DefaultBodyDef();
  bodyDef.type = b3_dynamicBody;
  bodyDef.position = position;
  b3ShapeDef shapeDef = b3DefaultShapeDef();
  shapeDef.density = 1.0f;
  shapeDef.baseMaterial.friction = 0.3f;
  retval->body_id = b3CreateBody(world->world_id, &bodyDef);
  /* Store the Entity pointer to be tied with the physical body id */
  b3Body_SetUserData(retval->body_id, retval);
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

static inline void update_entities(World *world) {
  for (uint32_t i = 0; i < world->num_entities; ++i) {
    /* Switch to handle each entity type */
    Entity *e = world->array_of_entities[i];
    switch ((EntityKind)e->def->kind) {
    case KIND_ROCK:
      if (e->as.resource_mineral.stone == 0 &&
          e->as.resource_mineral.metal == 0 &&
          e->as.resource_mineral.silicon == 0) {
        e->dead = 1;
      }

      break;
    case KIND_METAL:
      if (e->as.resource_mineral.stone == 0 &&
          e->as.resource_mineral.metal == 0 &&
          e->as.resource_mineral.silicon == 0) {
        e->dead = 1;
      }
      break;
    case KIND_SILICON:
      if (e->as.resource_mineral.stone == 0 &&
          e->as.resource_mineral.metal == 0 &&
          e->as.resource_mineral.silicon == 0) {
        e->dead = 1;
      }
      break;
    case KIND_OIL:
      if (e->as.resource_oil.oil == 0) {
        e->dead = 1;
      }
      break;
    case KIND_BUILDING:
      if (e->as.building.health == 0) {
        e->dead = 1;
      }
      break;
    default:
      break;
    }
  }

  /* Destroy dead entities. Mutates array indices */
  for (uint32_t i = 0; i < world->num_entities;) {
    Entity *e = world->array_of_entities[i];
    if (e->dead) {
      b3DestroyBody(e->body_id);
      if (e == world->selected) {
        world->selected = NULL;
      }
      free(e);
      world->array_of_entities[i] =
          world->array_of_entities[--world->num_entities];
    } else
      ++i;
  }
}

/* DO NOT GIVE NULL */
static inline void step_world(World *this) {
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
  update_entities(this);
}

/* Runs a void function after 3d and before ending drawing. Can be NULL. */
static inline void end_world_step(World *world,
                                  void (*draw_HUD)(World *world)) {
  EndMode3D();
  if (draw_HUD) {
    draw_HUD(world);
  }
  EndDrawing();
}

static inline void pick_entity(World *world) {
  Ray ray = GetScreenToWorldRay(GetMousePosition(), world->camera); /* raylib */
  b3RayResult r = b3World_CastRayClosest(
      world->world_id, to_b3vec3(ray.position),
      to_b3vec3(Vector3Scale(ray.direction, 1000.0f)), /* ray length */
      b3DefaultQueryFilter());
  if (!r.hit) {
    world->selected = NULL;
  } else {
    b3BodyId body = b3Shape_GetBody(r.shapeId);
    world->selected = (Entity *)b3Body_GetUserData(body);
  }
}

/* Specialized Entity types */

/* Resource Entities like Rocks and Oil Deposits, which contain resources */

struct player_resources {
  uint32_t resource_metal;
  uint32_t resource_stone;
  uint32_t resource_silicon;
  uint32_t resource_oil;
};
typedef struct Player {
  struct player_resources resources;
  uint8_t dead : 1;
} Player;

typedef struct hud {
  Player player;
  World *world;
} hud;

static inline void resource_select(const char *title, uint16_t stone,
                                   uint16_t metal, uint16_t silicon,
                                   const unsigned short width,
                                   const unsigned short height) {
  Rectangle groupbox =
      (Rectangle){GetScreenWidth() - RESOURCE_HUD_W - RESOURCE_HUD_MARGIN,
                  GetScreenHeight() - RESOURCE_HUD_H - RESOURCE_HUD_MARGIN,
                  RESOURCE_HUD_W, RESOURCE_HUD_H};
  float x = groupbox.x + 8, w = groupbox.width - 16;
  groupbox.y += 12;
  groupbox.height -= 24;
  groupbox.width -= 16;
  groupbox.x += 8;
  DrawRectangleRec(groupbox,
                   Fade(RAYWHITE, 0.95f)); /* optional, for readability */
  groupbox.y -= 12;
  groupbox.height += 24;
  groupbox.width += 16;
  groupbox.x -= 8;
  GuiGroupBox(groupbox, title);
  GuiTextBox((Rectangle){x, groupbox.y + 12, w, 24},
             (char *)TextFormat("Stone: %u", stone), 256, 0);
  GuiTextBox((Rectangle){x, groupbox.y + 36, w, 24},
             (char *)TextFormat("Metal: %u", metal), 256, 0);
  GuiTextBox((Rectangle){x, groupbox.y + 60, w, 24},
             (char *)TextFormat("Silicon: %u", silicon), 256, 0);
}

static inline void selection_hud(World *world) {
  if (!world->selected) {
    return;
  }
  const unsigned short width = world->resolution >> 12;
  const unsigned short height = (world->resolution << 12) >> 12;
  const Entity *selected = world->selected;

  /* If the selected element is not 0 (NULL/Prop) */
  switch ((EntityKind)selected->def->kind) {
  case KIND_ROCK:
    resource_select("Rock", world->selected->as.resource_mineral.stone,
                    world->selected->as.resource_mineral.metal,
                    world->selected->as.resource_mineral.silicon, width,
                    height);
    break;
  case KIND_METAL:
    resource_select("Metal Ore", world->selected->as.resource_mineral.stone,
                    world->selected->as.resource_mineral.metal,
                    world->selected->as.resource_mineral.silicon, width,
                    height);
    break;
  case KIND_SILICON:
    resource_select(
        "Silicon Deposit", world->selected->as.resource_mineral.stone,
        world->selected->as.resource_mineral.metal,
        world->selected->as.resource_mineral.silicon, width, height);
    break;
  case KIND_BUILDING:
    break;
  case KIND_OIL:
    break;

  default:
    break;
  }
}
