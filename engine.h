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

#include "box3d/include/box3d/math_functions.h"
#include "box3d/include/box3d/types.h"
#include "camera.h"
#include "common.h"
#include "ingame_command_parse.h"
#include <unistd.h>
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

#include "vtty.h"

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
  KIND_BUILDING, // Constructable structures like walls
  KIND_COMPUTER,
  KIND_RADIO,
  KIND_GENERATOR,
  KIND_ROBOT
} EntityKind;
static const char *entity_kind_names[] = {
    "Prop",     "Rock",     "Metal Ore", "Silicon Deposit", "Oil Field",
    "Building", "Computer", "Radio",     "Generator",       "Robot"};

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
  uint8_t kind;              /* EntityKind*/
  RenderTexture2D thumbnail; /* For in-game build menu */
} EntityDef;

typedef enum RobotKind {
  KIND_ROVER,
  KIND_DRONE,
  ROBOT_KIND_COUNT,
} RobotKind;
static const char *robot_kind_names[] = {"Rover", "Drone", ""};

static const float ROBOT_TOP_SPEED[ROBOT_KIND_COUNT] = {
    [KIND_ROVER] = 0.015f,
    [KIND_DRONE] = 0.03f,
};

static const unsigned short ROBOT_RESOURCE_CAPACITY[] = {[KIND_ROVER] = 32768,
                                                         [KIND_DRONE] = 8192};

struct robot_resources {
  uint16_t resource_stone;
  uint16_t resource_metal;
  uint16_t resource_silicon;
  uint16_t resource_oil;
};
static inline uint16_t sum_robot_inventory(struct robot_resources r) {
  return r.resource_metal + r.resource_oil + r.resource_silicon +
         r.resource_stone;
}

typedef enum BuildingKind {
  BUILDING_KIND_WAREHOUSE,
  BUILDING_KIND_STRUCTURE
} BuildingKind;

struct player_resources {
  uint32_t resource_stone;
  uint32_t resource_metal;
  uint32_t resource_silicon;
  uint32_t resource_oil;
};

static const struct player_resources robot_kind_costs[] = {
    {16384, 16384, 16384, 0},
    {0, 16384, 16384, 0},
};
static const struct player_resources building_kind_costs[] = {
    {32768, 16384, 16384, 0}, {16384, 16384, 16384, 0}};

/* Give a b3Vec3 and speed multiplier based on the type of robot. Returns a
 * valid speed */
#define ORDER_VELOCITY(v, speed)                                               \
  b3MulSV((speed), b3Clamp((v), (b3Vec3){-100.0f, -100.0f, -100.0f},           \
                           (b3Vec3){100.0f, 100.0f, 100.0f}))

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
      uint8_t state;
      uint8_t kind;
      uint16_t health;
    } building;
    struct {
      Terminal *vm;
    } computer;
    struct {
      uint16_t health;
      uint16_t robot_id;
      uint8_t network_id
          : 3; // If 0, is disconnected. Else matches player ID's network.
      uint8_t robot_kind : 4;
      uint8_t query_kind : 4;
      Order order;
      struct robot_resources inventory;
    } robot;
  } as;
  uint8_t dead : 1;
  uint8_t owner : 3; // 0 is no player; 1..7=players; 1 = main player;
} Entity;

typedef struct Player {
  struct player_resources resources;
} Player;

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
  Entity *computers[MAX_COMPUTERS];
  uint8_t num_computers; /* Also number of alive players */
  Entity *robot_by_id[65536];
  Player players[MAX_COMPUTERS];
  int8_t build_choice;
} World;

/* Returns true if the player was charged, otherwise false if they can't afford
 */
static inline bool charge_player_entity(struct player_resources *res,
                                        uint8_t choice, World *world) {

  switch ((EntityKind)world->entity_definitions[choice].kind) {
  case KIND_BUILDING:
    if (res->resource_metal >=
            building_kind_costs[world->entity_definitions[choice].kind]
                .resource_metal &&
        res->resource_stone >=
            building_kind_costs[world->entity_definitions[choice].kind]
                .resource_stone &&
        res->resource_silicon >=
            building_kind_costs[world->entity_definitions[choice].kind]
                .resource_silicon &&
        res->resource_oil >=
            building_kind_costs[world->entity_definitions[choice].kind]
                .resource_oil) {
      res->resource_metal -=
          building_kind_costs[world->entity_definitions[choice].kind]
              .resource_metal;
      res->resource_stone -=
          building_kind_costs[world->entity_definitions[choice].kind]
              .resource_stone;
      res->resource_silicon -=
          building_kind_costs[world->entity_definitions[choice].kind]
              .resource_silicon;
      res->resource_oil -=
          building_kind_costs[world->entity_definitions[choice].kind]
              .resource_oil;
      return true;
    }

    break;
  case KIND_ROBOT:
    if (res->resource_metal >=
            robot_kind_costs[world->entity_definitions[choice].kind]
                .resource_metal &&
        res->resource_stone >=
            robot_kind_costs[world->entity_definitions[choice].kind]
                .resource_stone &&
        res->resource_silicon >=
            robot_kind_costs[world->entity_definitions[choice].kind]
                .resource_silicon &&
        res->resource_oil >=
            robot_kind_costs[world->entity_definitions[choice].kind]
                .resource_oil) {
      res->resource_metal -=
          robot_kind_costs[world->entity_definitions[choice].kind]
              .resource_metal;
      res->resource_stone -=
          robot_kind_costs[world->entity_definitions[choice].kind]
              .resource_stone;
      res->resource_silicon -=
          robot_kind_costs[world->entity_definitions[choice].kind]
              .resource_silicon;
      res->resource_oil -=
          robot_kind_costs[world->entity_definitions[choice].kind].resource_oil;
      return true;
    }
    break;
  default:
    break;
  }

  return false;
}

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
    e->as.building.kind = BUILDING_KIND_WAREHOUSE;
    break;
  case KIND_COMPUTER: {
    extern char *gameargv;
    /* Running this program as temu should invoke temu */
    const char *args[2] = {
        "temu", "/tmp/diskimage-linux-riscv-2018-09-23/root-riscv64.cfg"};
    /* The emulator runs as a new process */
    e->as.computer.vm =
        init_terminal("assets/PixelOperatorMono.ttf", gameargv, args);

  } break;
  case KIND_ROBOT: {
    static unsigned tmprobotids = 0;
    e->as.robot.robot_kind = KIND_ROVER;
    e->as.robot.health = 65535;
    e->as.robot.network_id = e->owner;
    e->as.robot.robot_id = ++tmprobotids;
  } break;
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

/* Render the entity model and make a thumbnail to store in EntityDef */
static inline RenderTexture2D make_thumbnail(Model model) {
  BoundingBox box = GetModelBoundingBox(model);
  Vector3 center = Vector3Lerp(box.min, box.max, 0.5f);
  float size = Vector3Distance(box.min, box.max);
  Camera3D cam = {.position = Vector3AddValue(center, size),
                  .target = center,
                  .up = {0, 1, 0},
                  .fovy = size,
                  .projection = CAMERA_ORTHOGRAPHIC};
  RenderTexture2D rt = LoadRenderTexture(THUMBNAIL_SIZE, THUMBNAIL_SIZE);
  BeginTextureMode(rt);
  ClearBackground(BLANK);
  BeginMode3D(cam);
  DrawModel(model, (Vector3){0}, 1.0f, WHITE);
  EndMode3D();
  EndTextureMode();
  SetTextureFilter(rt.texture, TEXTURE_FILTER_BILINEAR);
  return rt;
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

  retval->build_choice = -1;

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
  retval->ground_texture = LoadTexture("assets/ground.png");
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
    retval->entity_definitions[i].thumbnail =
        make_thumbnail(retval->entity_definitions[i].model);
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
    /* First, turn off all computers -- destroy them */
    for (uint32_t i = 0; i < this->num_entities; ++i) {
      if ((EntityKind)this->array_of_entities[i]->def->kind == KIND_COMPUTER) {
        free_terminal(this->array_of_entities[i]->as.computer.vm);
      }
    }
    /* Unload assets first */
    for (uint8_t i = 0; i < this->defined_entity_count; ++i) {
      b3DestroyHull(this->entity_definitions[i].hull); // this is our copy
      UnloadModel(this->entity_definitions[i].model);
      UnloadRenderTexture(this->entity_definitions[i].thumbnail);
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
                                 b3Vec3 position, uint8_t owner) {
  if (owner >= MAX_COMPUTERS ||
      (world->entity_definitions[entity_id].kind == KIND_COMPUTER &&
       (world->num_computers == MAX_COMPUTERS || world->computers[owner]))) {
    return; /* Don't make a new computer if limit is hit or if owner has one
               already */
  }
  Entity *retval = calloc(1, sizeof(Entity));
  if (!retval) {
    return;
  }
  retval->def = &world->entity_definitions[entity_id];
  retval->owner = owner;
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
  switch ((EntityKind)retval->def->kind) {
  case KIND_COMPUTER:
    world->computers[retval->owner] =
        retval; /* Users computer will exist at its number index in list */
    world->num_computers++;
    break;
  case KIND_ROBOT:
    world->robot_by_id[retval->as.robot.robot_id] = retval;
    break;
  default:
    break;
  }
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

#define DNT1                                                                   \
  if (++val >= inv) {                                                          \
    return false;                                                              \
  }

static inline bool harvest_resource(b3ShapeId shapeid, void *context) {
  struct combinedtmp {
    World *world;
    Entity *robot;
  };

  struct combinedtmp *lol = context;
  if ((B3_ID_EQUALS(b3Shape_GetBody(shapeid), lol->world->ground_id)) ||
      B3_ID_EQUALS(shapeid, lol->robot->shape_id)) {
    return true; /* The ground or self... */
  }

  Entity *entity = b3Body_GetUserData(b3Shape_GetBody(shapeid));

  if (!(entity->def->kind == KIND_ROCK || entity->def->kind == KIND_METAL ||
        entity->def->kind == KIND_SILICON || entity->def->kind == KIND_OIL)) {
    return false;
  }
  uint16_t inv = 0;
  if ((inv = sum_robot_inventory(lol->robot->as.robot.inventory)) <
      ROBOT_RESOURCE_CAPACITY[lol->robot->as.robot.robot_kind]) {
    inv = ROBOT_RESOURCE_CAPACITY[lol->robot->as.robot.robot_kind] - inv;
    if (entity->def->kind == KIND_OIL) {
      if (entity->as.resource_oil.oil) {
        entity->as.resource_oil.oil--;
        lol->robot->as.robot.inventory.resource_oil++;
      }
    } else {
      unsigned char val = 0;
      if (entity->as.resource_mineral.stone) {
        entity->as.resource_mineral.stone--;
        lol->robot->as.robot.inventory.resource_stone++;
        DNT1;
      }

      if (entity->as.resource_mineral.metal) {
        entity->as.resource_mineral.metal--;
        lol->robot->as.robot.inventory.resource_metal++;
        DNT1;
      }
      if (entity->as.resource_mineral.silicon) {
        entity->as.resource_mineral.silicon--;
        lol->robot->as.robot.inventory.resource_silicon++;
        DNT1;
      }
    }
  } else {
    lol->robot->as.robot.order.kind =
        ORDER_NONE; /* Done harvesting when inv full */
    return false;
  }
  return false;
}
static inline bool handle_robot_lookaround(b3ShapeId shapeid, void *context) {
  struct combinedtmp {
    World *world;
    FILE *console;
    unsigned short robot_id;
  };
  struct combinedtmp *lol = context;
  if ((B3_ID_EQUALS(b3Shape_GetBody(shapeid), lol->world->ground_id))) {
    return true; /* The ground... */
  }

  Entity *entity = b3Body_GetUserData(b3Shape_GetBody(shapeid));

  if (!entity) {
    return true;
  }
  char name[32] = {0};
  strncpy(name, entity_kind_names[entity->def->kind],
          strlen(entity_kind_names[entity->def->kind]));
  if (entity->def->kind == KIND_ROBOT) {
    strncpy(&name[strlen(entity_kind_names[entity->def->kind])],
            robot_kind_names[entity->as.robot.robot_kind],
            strlen(robot_kind_names[entity->as.robot.robot_kind]));
  }
  b3Vec3 pos = b3Body_GetPosition(entity->body_id);
  fprintf(lol->console, "%hu SEE: %s @ (%f,%f,%f)\n", lol->robot_id, name,
          pos.x, pos.y, pos.z);

  return true;
}
static inline void step_robot(Entity *e, World *world) {
  if (e->as.robot.health == 0) {
    e->dead = 1;
    return;
  }
  if (e->as.robot.query_kind == QUERY_NONE &&
      e->as.robot.order.kind == ORDER_NONE) {
    return;
  }

  if (e->as.robot.query_kind) {
    FILE *console =
        file_from_fd(world->computers[e->owner]->as.computer.vm->fds[0]);
    if (console) {
      switch ((QueryKind)e->as.robot.query_kind) {
      case QUERY_GET_POSITION: {
        b3Vec3 pos = b3Body_GetPosition(e->body_id);

        fprintf(console, "%hu POS: x: %f, y: %f, z: %f\n", e->as.robot.robot_id,
                pos.x, pos.y,
                pos.z); // Replace with write to shared file
      } break;
      case QUERY_GET_VELOCITY: {
        b3Vec3 vel = b3Body_GetLinearVelocity(e->body_id);
        fprintf(console, "%hu VEL: x: %f, y: %f, z: %f\n", e->as.robot.robot_id,
                vel.x, vel.y,
                vel.z); // Replace with write to shared file
      } break;
      case QUERY_LOOK_AROUND: {
        b3Vec3 pos = b3Body_GetPosition(e->body_id);
        b3AABB region_around_robot = b3MakeAABB(&pos, 1, 120.0f);
        struct combinedtmp {
          World *world;
          FILE *console;
          unsigned short robot_id;
        };
        struct combinedtmp new = {world, console, e->as.robot.robot_id};

        b3World_OverlapAABB(world->world_id, region_around_robot,
                            b3DefaultQueryFilter(), handle_robot_lookaround,
                            &new);
      } break;
      case QUERY_GET_INVENTORY:
        fprintf(console,
                "%hu INV: Stone: %hu, Metal: %hu, Silicon: %hu, Oil: %hu\n",
                e->as.robot.robot_id, e->as.robot.inventory.resource_stone,
                e->as.robot.inventory.resource_metal,
                e->as.robot.inventory.resource_silicon,
                e->as.robot.inventory.resource_oil);
        break;
      default:
        break;
      }
      fclose(console);
    }

    e->as.robot.query_kind = QUERY_NONE;
  }
  if (e->as.robot.order.kind) {
    switch ((OrderKind)e->as.robot.order.kind) {
    case ORDER_SET_VELOCITY: {
      float downward = (b3Body_GetLinearVelocity(e->body_id)).y;
      b3Vec3 val = ORDER_VELOCITY(e->as.robot.order.set_data,
                                  ROBOT_TOP_SPEED[e->as.robot.robot_kind]);
      if (e->as.robot.robot_kind ==
          KIND_ROVER) { // Add any ground type vehicles here
        val.y = downward;
      }
      b3Body_SetLinearVelocity(e->body_id, val);
    } break;
    case ORDER_MOVE_TO: {

      b3Vec3 pos = b3Body_GetPosition(e->body_id);
      b3Vec3 diff = {e->as.robot.order.set_data.x - pos.x,
                     e->as.robot.order.set_data.y - pos.y,
                     e->as.robot.order.set_data.z - pos.z};

      float dist3d = sqrtf(diff.x * diff.x + diff.y * diff.y + diff.z * diff.z);
      float dist2d = sqrtf(diff.x * diff.x + diff.z * diff.z);

      if (!(dist3d < 1e-5f) && dist2d > 10.0f) {
        b3Body_SetLinearVelocity(
            e->body_id,
            ORDER_VELOCITY(diff, ROBOT_TOP_SPEED[e->as.robot.robot_kind]));
      } else {
        e->as.robot.order.kind = ORDER_NONE;
      }
    } break;
    case ORDER_HARVEST_RESOURCE: {
      b3Vec3 pos = b3Body_GetPosition(e->body_id);
      b3Vec3 diff = {e->as.robot.order.set_data.x - pos.x,
                     e->as.robot.order.set_data.y - pos.y,
                     e->as.robot.order.set_data.z - pos.z};
      if (sqrtf(diff.x * diff.x + diff.y * diff.y + diff.z * diff.z) > 20.0f) {
        e->as.robot.order.kind = 0;
      } else {
        b3AABB region_around_resource =
            b3MakeAABB(&e->as.robot.order.set_data, 1, 1.0f);
        struct combinedtmp {
          World *world;
          Entity *robot;
        };
        struct combinedtmp val = {world, e};
        b3World_OverlapAABB(world->world_id, region_around_resource,
                            b3DefaultQueryFilter(), harvest_resource, &val);
      }
    } break;

    default:
      break;
    }
  }
}

bool robot_near_building(b3ShapeId shapeid, void *context) {
  struct context {
    Entity *e;
    World *world;
  };
  struct context *lol = context;
  if ((B3_ID_EQUALS(b3Shape_GetBody(shapeid), lol->world->ground_id)) ||
      B3_ID_EQUALS(shapeid, lol->e->shape_id)) {
    return true; /* The ground or self... */
  }
  Entity *e = b3Body_GetUserData(b3Shape_GetBody(shapeid));

  if (!e) {
    return true;
  }

  /* If warehouse owner matches robot owner */
  if (e->def->kind == KIND_ROBOT && lol->e->owner == e->owner) {
    if (e->as.robot.inventory.resource_metal) {
      lol->world->players[e->owner].resources.resource_metal +=
          e->as.robot.inventory.resource_metal;
      e->as.robot.inventory.resource_metal = 0;
    }
    if (e->as.robot.inventory.resource_stone) {
      lol->world->players[e->owner].resources.resource_stone +=
          e->as.robot.inventory.resource_stone;
      e->as.robot.inventory.resource_stone = 0;
    }
    if (e->as.robot.inventory.resource_silicon) {
      lol->world->players[e->owner].resources.resource_silicon +=
          e->as.robot.inventory.resource_silicon;
      e->as.robot.inventory.resource_silicon = 0;
    }
    if (e->as.robot.inventory.resource_oil) {
      lol->world->players[e->owner].resources.resource_oil +=
          e->as.robot.inventory.resource_oil;
      e->as.robot.inventory.resource_oil = 0;
    }
  }
  return true;
}

static inline void update_building(Entity *e, World *world) {
  switch ((BuildingKind)e->as.building.kind) {
  case BUILDING_KIND_WAREHOUSE:

    b3Vec3 pos = b3Body_GetPosition(e->body_id);
    b3AABB region_around_warehouse = b3MakeAABB(&pos, 1, 10.0f);
    struct context {
      Entity *e;
      World *world;
    };
    struct context val = {e, world};
    b3World_OverlapAABB(world->world_id, region_around_warehouse,
                        b3DefaultQueryFilter(), robot_near_building, &val);
    break;
  case BUILDING_KIND_STRUCTURE:
    break;
  }
}

static inline void update_entities(World *world) {
  uint32_t len = world->num_entities;
  for (uint32_t i = 0; i < len; ++i) {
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
      update_building(e, world);
      break;
    case KIND_COMPUTER:
      /* Update the vterm buffer so when the user returns it is accurate */
      pump_vterm(e->as.computer.vm);
      break;
    case KIND_ROBOT:
      step_robot(e, world);
      break;
    default:
      break;
    }
  }

  /* Destroy dead entities. Mutates array indices */

  for (uint32_t i = 0; i < world->num_entities;) {
    Entity *e = world->array_of_entities[i];
    if (e->dead) {
      { /* Entity Type Specific Cleanup */
        switch ((EntityKind)e->def->kind) {
        case KIND_COMPUTER:
          world->computers[world->num_computers] = NULL; // Remove computer
          free_terminal(e->as.computer.vm);
          break;
        case KIND_ROBOT:
          world->robot_by_id[e->as.robot.robot_id] = NULL;
          break;
        default:
          break;
        }
      }
      { /* Free the entity */

        b3DestroyBody(e->body_id);
        if (e == world->selected) {
          world->selected = NULL;
        }
        free(e);
      }
      world->array_of_entities[i] =
          world->array_of_entities[--world->num_entities];
    } else
      ++i;
  }
}

static inline void step_ingame_computer_to_robot_actions(World *world) {
  /* Iterate through Computers */
  uint8_t len = MAX_COMPUTERS;
  for (unsigned short i = 0; i < len; i++) {
    Entity *e = world->computers[i];
    if (!e) {
      continue;
    }
    Commands result = parse_command_lines(e->as.computer.vm->fds[0]);
    for (uint8_t j = 0; j < result.len; ++j) {
      if (result.list_of_commands[j].kind != 0 &&
          world->robot_by_id[result.list_of_commands[j].robot_id]) {
        switch (result.list_of_commands[j].type) {
        case 0:
          world->robot_by_id[result.list_of_commands[j].robot_id]
              ->as.robot.query_kind = result.list_of_commands[j].kind;
          break;
        case 1:
          world->robot_by_id[result.list_of_commands[j].robot_id]
              ->as.robot.order.kind = result.list_of_commands[j].kind;
          world->robot_by_id[result.list_of_commands[j].robot_id]
              ->as.robot.order.set_data =
              result.list_of_commands[j].order_set_data;
          break;
        }
      }
    }
  }
}

/* DO NOT GIVE NULL */
static inline void step_world(World *this) {
  /* Lock Camera on computer */
  Entity *selected = this->selected;
  if (!selected || selected->def->kind != KIND_COMPUTER) {
    camera_update(&this->camera);
  }
  BeginDrawing();
  BeginMode3D(this->camera);
  ClearBackground(this->background_color);

  draw_ground(this->ground_texture, VEC3GROUND,
              (Vector2){this->ground_box.base.aabb.upperBound.x -
                            this->ground_box.base.aabb.lowerBound.x,
                        this->ground_box.base.aabb.upperBound.z -
                            this->ground_box.base.aabb.lowerBound.z});
  /* Send input first so response is possible to be recieved on same frame */
  if (selected && selected->def->kind == KIND_COMPUTER &&
      selected->owner == 1) {
    update_vterm(selected->as.computer.vm);
  }
  step_ingame_computer_to_robot_actions(this);
  update_entities(this);
  b3World_Step(this->world_id, TIMESTEP, SUBSTEP);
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
  b3Vec3 ground;
  b3RayResult r = b3World_CastRayClosest(
      world->world_id, to_b3vec3(ray.position),
      to_b3vec3(Vector3Scale(ray.direction, 1000.0f)), /* ray length */
      b3DefaultQueryFilter());
  if (ray.direction.y < 0.0f) {
    float t = -ray.position.y / ray.direction.y;
    ground =
        to_b3vec3(Vector3Add(ray.position, Vector3Scale(ray.direction, t)));
  }
  ground.y += 1;
  if (!r.hit) {
    world->selected = NULL;

  } else {

    b3BodyId body = b3Shape_GetBody(r.shapeId);
    world->selected = (Entity *)b3Body_GetUserData(body);
    if (!world->selected && world->build_choice != -1 &&
        charge_player_entity(&world->players[1].resources, world->build_choice,
                             world)) {
      create_entity(world, world->build_choice, ground, 1);
    }
  }
}

/* Specialized Entity types */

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
  DrawRectangleRec(groupbox, Fade(RAYWHITE, 0.95f));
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
static inline void robot_select(const char *title, uint16_t stone,
                                uint16_t metal, uint16_t silicon, uint16_t oil,
                                uint16_t max_capacity,
                                const unsigned short width,
                                const unsigned short height) {
  Rectangle groupbox =
      (Rectangle){GetScreenWidth() - RESOURCE_HUD_W - RESOURCE_HUD_MARGIN,
                  GetScreenHeight() - RESOURCE_HUD_H - 48 - RESOURCE_HUD_MARGIN,
                  RESOURCE_HUD_W, RESOURCE_HUD_H + 48};
  float x = groupbox.x + 8, w = groupbox.width - 16;
  groupbox.y += 12;
  groupbox.height -= 24;
  groupbox.width -= 16;
  groupbox.x += 8;
  DrawRectangleRec(groupbox, Fade(RAYWHITE, 0.95f));
  groupbox.y -= 12;
  groupbox.height += 24;
  groupbox.width += 16;
  groupbox.x -= 8;
  GuiGroupBox(groupbox, title);
  GuiTextBox((Rectangle){x, groupbox.y + 12, w, 24},
             (char *)TextFormat("Stone: %hu", stone), 256, 0);
  GuiTextBox((Rectangle){x, groupbox.y + 36, w, 24},
             (char *)TextFormat("Metal: %hu", metal), 256, 0);
  GuiTextBox((Rectangle){x, groupbox.y + 60, w, 24},
             (char *)TextFormat("Silicon: %hu", silicon), 256, 0);
  GuiTextBox((Rectangle){x, groupbox.y + 84, w, 24},
             (char *)TextFormat("Oil: %hu", oil), 256, 0);
  GuiTextBox((Rectangle){x, groupbox.y + 108, w, 24},
             (char *)TextFormat("Capacity: %hu/%hu",
                                sum_robot_inventory((struct robot_resources){
                                    stone, metal, silicon, oil}),
                                max_capacity),
             256, 0);
}

static inline void build_menu(World *world) {
  GuiPanel((Rectangle){0, 0, BUILD_MENU_W, GetScreenHeight()}, "Build");
  float y = 32;

  for (int i = 0; i < world->defined_entity_count; i++) {
    EntityDef *def = &world->entity_definitions[i];
    if (def->kind != KIND_BUILDING && def->kind != KIND_ROBOT) {
      continue;
    }

    Rectangle button = {8, y, 112, 112};
    if (GuiButton(button, "")) {
      world->build_choice = i; /* respond to click on the button here*/
    }

    /* negative height because render textures are upside down */
    DrawTexturePro(def->thumbnail.texture,
                   (Rectangle){0, 0, THUMBNAIL_SIZE, -THUMBNAIL_SIZE},
                   (Rectangle){button.x + 6, button.y + 6, 100, 100},
                   (Vector2){0}, 0, WHITE);
    if (world->build_choice == i) {
      DrawRectangleLinesEx(button, 3, ORANGE);
    }
    y += 120;
  }
}

static inline void player_hud(World *world) {
  Rectangle groupbox = (Rectangle){RESOURCE_HUD_W - RESOURCE_HUD_MARGIN,
                                   RESOURCE_HUD_H - 48 - RESOURCE_HUD_MARGIN,
                                   RESOURCE_HUD_W, RESOURCE_HUD_H + 48};
  float x = groupbox.x + 8, w = groupbox.width - 16;
  groupbox.y += 12;
  groupbox.height -= 24;
  groupbox.width -= 16;
  groupbox.x += 8;
  DrawRectangleRec(groupbox, Fade(RAYWHITE, 0.95f));
  groupbox.y -= 12;
  groupbox.height += 24;
  groupbox.width += 16;
  groupbox.x -= 8;
  GuiGroupBox(groupbox, "Player Info:");
  GuiTextBox((Rectangle){x, groupbox.y + 12, w, 24},
             (char *)TextFormat("Stone: %u",
                                world->players[1].resources.resource_stone),
             256, 0);
  GuiTextBox((Rectangle){x, groupbox.y + 36, w, 24},
             (char *)TextFormat("Metal: %u",
                                world->players[1].resources.resource_metal),
             256, 0);
  GuiTextBox((Rectangle){x, groupbox.y + 60, w, 24},
             (char *)TextFormat("Silicon: %u",
                                world->players[1].resources.resource_silicon),
             256, 0);
  GuiTextBox(
      (Rectangle){x, groupbox.y + 84, w, 24},
      (char *)TextFormat("Oil: %u", world->players[1].resources.resource_oil),
      256, 0);
  build_menu(world);
}

static inline void selection_hud(World *world) {
  player_hud(world);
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
  case KIND_COMPUTER:
    if (selected->owner == 1) {
      update_grid(world->selected->as.computer.vm);
      draw_grid(world->selected->as.computer.vm);
    }
    break;
  case KIND_ROBOT: {
    char name[32] = {0};
    strncpy(name, entity_kind_names[selected->def->kind],
            strlen(entity_kind_names[selected->def->kind]));
    strncpy(&name[strlen(entity_kind_names[selected->def->kind])],
            robot_kind_names[selected->as.robot.robot_kind],
            strlen(robot_kind_names[selected->as.robot.robot_kind]));
    robot_select(name, selected->as.robot.inventory.resource_stone,
                 selected->as.robot.inventory.resource_metal,
                 selected->as.robot.inventory.resource_silicon,
                 selected->as.robot.inventory.resource_oil,
                 ROBOT_RESOURCE_CAPACITY[selected->as.robot.robot_kind], width,
                 height);
  } break;

  default:
    break;
  }
}
