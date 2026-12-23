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
#include "tinyvm.h"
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
  KIND_BUILDING, // Constructable structures like walls
  KIND_COMPUTER,
  KIND_RADIO,
  KIND_GENERATOR,
  KIND_ROBOT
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

/* Orders for KIND_ROBOT entities */
typedef enum OrderKind {
  ORDER_NONE = 0,
  ORDER_MOVE_TO,      // Move to coordinates
  ORDER_SET_VELOCITY, // 3D vector relative to current position. FLT_MAX means
                      // maximum speed.
} OrderKind;
/* Orders for KIND_ROBOT entities */
typedef enum QueryKind {
  QUERY_NONE = 0,
  QUERY_GET_VELOCITY,
  QUERY_GET_POSITION
} QueryKind;
typedef struct Order {
  uint8_t kind; // OrderKind
  b3Vec3 set_data;
} Order;
typedef enum RobotKind {
  KIND_ROVER,
  KIND_DRONE,
  ROBOT_KIND_COUNT,
} RobotKind;

static const float ROBOT_TOP_SPEED[ROBOT_KIND_COUNT] = {
    [KIND_ROVER] = 0.015f,
    [KIND_DRONE] = 0.03f,
};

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
      uint16_t health;
    } building;
    struct {
      tvm *vm;
    } computer;
    struct {
      uint16_t health;
      uint16_t robot_id;
      uint8_t network_id
          : 3; // If 0, is disconnected. Else matches player ID's network.
      uint8_t robot_kind : 4;
      uint8_t query_kind : 4;
      Order order;
    } robot;
  } as;
  uint8_t dead : 1;
  uint8_t owner : 3; // 0 is no player; 1..7=players; 1 = main player;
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
  Entity *computers[MAX_COMPUTERS];
  uint8_t num_computers;
  Entity *robot_by_id[65536];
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
  case KIND_COMPUTER:
    e->as.computer.vm = tvm_create(
        "/tmp/diskimage-linux-riscv-2018-09-23/root-riscv64.bin", 128);
    /* Initialize the computer at creation so  computers made prior the games
     * starting don't slow down the game.*/
    for (unsigned char i = 0; i < 240; ++i) {
      tvm_step(e->as.computer.vm); /* Init */
    }
    break;
  case KIND_ROBOT: {
    static unsigned tmprobotids = 0;
    e->as.robot.robot_kind = KIND_ROVER;
    e->as.robot.order.kind = ORDER_SET_VELOCITY;
    e->as.robot.order.set_data = (b3Vec3){100.0f, 0.0f, 10.0f};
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
        tvm_destroy(this->array_of_entities[i]->as.computer.vm);
      }
    }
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
  if (world->entity_definitions[entity_id].kind == KIND_COMPUTER &&
      world->num_computers == MAX_COMPUTERS) {
    return; /* Don't make a new computer if limit is hit */
  }
  Entity *retval = calloc(1, sizeof(Entity));
  retval->def = &world->entity_definitions[entity_id];
  retval->owner = 1; // stub. TODO: Fix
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
    world->computers[world->num_computers++] = retval;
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

static inline void step_robot(Entity *e) {
  if (e->as.robot.health == 0) {
    e->dead = 1;
    return;
  }
  if (e->as.robot.query_kind == QUERY_NONE &&
      e->as.robot.order.kind == ORDER_NONE) {
    return;
  }
  if (e->as.robot.query_kind) {
    switch ((QueryKind)e->as.robot.query_kind) {
    case QUERY_GET_POSITION: {
      b3Vec3 pos = b3Body_GetPosition(e->body_id);
      printf("Positions: %f, %f, %f\n", pos.x, pos.y,
             pos.z); // Replace with write to shared file
      e->as.robot.query_kind = QUERY_NONE;
    } break;
    case QUERY_GET_VELOCITY:
      break;
    default:
      break;
    }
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
    case ORDER_MOVE_TO:
      break;

    default:
      break;
    }
  }
}
static inline void step_computers(World *world) {
  uint8_t len = world->num_computers;
  for (uint8_t i = 0; i < len; ++i) {
    if (world->computers[i]) {
      tvm_step(world->computers[i]->as.computer.vm);
    }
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
      break;
    case KIND_COMPUTER:
      /* Handled on it's own before this function */
      // tvm_step(e->as.computer.vm);
      break;
    case KIND_ROBOT:
      step_robot(e);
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
          for (uint8_t j = 0; j < world->num_computers; ++j) {
            if (e == world->computers[j]) {
              world->computers[j] =
                  world->computers[--world->num_computers]; // Overwrite it with
                                                            // the last computer
                                                            // in list
              world->computers[world->num_computers] =
                  NULL; // Remove the duplicate.
            }
          }
          tvm_destroy(e->as.computer.vm);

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
  uint8_t len = world->num_computers;
  for (unsigned short i = 0; i < len; i++) {
    Entity *e = world->computers[i];
    char data[MAX_SHARED_FS_FILE_SIZE + 1] = {0};
    long query_file_size = tvm_file_read(e->as.computer.vm, "get", data, 128);
    long order_file_size = tvm_file_read(e->as.computer.vm, "order", data, 128);
    if (query_file_size <= 0 && order_file_size <= 0) {
      continue; // Don't do anything if the computer hasn't done anything for
                // us to act on yet. Take Empty file as nothing also (size as
                // 0).
    }
    if (query_file_size > 0) { /* Robot Query Logic goes here. */
      /* If successful, delete the get file since we instantly return
       * something to the query file*/
      tvm_file_remove(e->as.computer.vm, "get");
    }
    if (order_file_size > 0) { /* Robot Order Logic goes here */
    }
  }
  /*
  for (uint32_t i = 0; i < world->num_entities; ++i) {
    Entity *e = world->array_of_entities[i];
    if (e->def->kind == KIND_COMPUTER) {
      char data[256] = {0};
      if (tvm_file_read(e->as.computer.vm, "get", (void *)data, 255) >= 1) {
        if (data[0] == 'P' && data[1] == 'O' && data[2] == 'S' &&
            data[8] == '\n') {
          char substr[6] = {0};
          for (unsigned j = 0; j < 5 && (data[i] != '\n' && data[i] != '\0');
               ++j) {
            substr[j] = data[j + 3];
          }
          unsigned short result = strtoul(substr, NULL, 10);
          for (unsigned short j = 0; j < robot_amount; ++j) {
            if (result == robot_ids[j]) {
              robot_list[j]->as.robot.query_kind = QUERY_GET_POSITION;
            };
          }
        }
      }
    }
  }*/
}

static inline void computer_terminal_user_input_to_machine(tvm *vm) {
  static const struct {
    int key;
    const char *seq;
  } map[] = {
      {KEY_ENTER, "\r"},    {KEY_KP_ENTER, "\r"},  {KEY_BACKSPACE, "\x7f"},
      {KEY_TAB, "\t"},      {KEY_ESCAPE, "\x1b"},  {KEY_UP, "\x1b[A"},
      {KEY_DOWN, "\x1b[B"}, {KEY_RIGHT, "\x1b[C"}, {KEY_LEFT, "\x1b[D"},
      {KEY_HOME, "\x1b[H"}, {KEY_END, "\x1b[F"},   {KEY_DELETE, "\x1b[3~"}};

  bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
  bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
  for (int c; (c = GetCharPressed()) > 0;) {
    int n;
    const char *u = CodepointToUTF8(c, &n);
    tvm_console_write(vm, u, n);
  }
  for (unsigned i = 0; i < sizeof map / sizeof map[0]; i++)
    if (IsKeyPressed(map[i].key) || IsKeyPressedRepeat(map[i].key)) {
      tvm_console_write(vm, map[i].seq, strlen(map[i].seq));
    }
  if (ctrl && !shift)
    for (int k = KEY_A; k <= KEY_Z; k++)
      if (IsKeyPressed(k) || IsKeyPressedRepeat(k)) {
        char b = (char)(k - KEY_A + 1); /* Ctrl+C = 3, ... */
        tvm_console_write(vm, &b, 1);
      }
  if (ctrl && shift && IsKeyPressed(KEY_V)) {
    const char *s = GetClipboardText();
    if (s) {
      tvm_console_write(vm, s, strlen(s));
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
    computer_terminal_user_input_to_machine(selected->as.computer.vm);
  }
  step_computers(this);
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

static inline void computer_terminal(tvm *vm) {
  /* One screen per computer, kept while it isn't selected */
  static struct term {
    struct term *next;
    tvm *vm;
    char cell[TVM_COLS * TVM_ROWS];
    int x, y, esc, n, par[2];
  } *list;
  static Font font;
  const int end = TVM_COLS * TVM_ROWS;

  if (!vm)
    return;
  if (!font.texture.id) { /* first use */
    font = LoadFontEx("assets/PixelOperatorMono.ttf", 32, NULL, 0);
    GenTextureMipmaps(&font.texture);
    SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
    if (!IsFontValid(font))
      font = GetFontDefault();
    SetExitKey(KEY_NULL); /* Esc goes to the guest, not "quit game" */
  }
  struct term *t = list;
  while (t && t->vm != vm)
    t = t->next;
  if (!t) {
    if (!(t = calloc(1, sizeof *t)))
      return;
    memset(t->cell, ' ', end);
    t->vm = vm;
    t->next = list;
    list = t;
  }

  /* 3. read */
  unsigned char buf[1024];
  size_t len;
  while ((len = tvm_console_read(vm, buf, sizeof buf)) > 0)
    for (size_t i = 0; i < len; i++) {
      unsigned char c = buf[i];
      if (t->esc == 1) {
        t->esc = (c == '[') ? 2 : 0;
        t->n = t->par[0] = t->par[1] = 0;
      } else if (t->esc == 2) {
        if (c >= '0' && c <= '9') {
          if (t->n < 2)
            t->par[t->n] = t->par[t->n] * 10 + c - '0';
          continue;
        }
        if (c == ';')
          t->n++;
        if (c < 0x40)
          continue;
        t->esc = 0;
        int p = t->par[0], by = p ? p : 1;
        int line = t->y * TVM_COLS;
        int at = line + (t->x < TVM_COLS ? t->x : TVM_COLS - 1);
        if (c == 'A')
          t->y -= by;
        if (c == 'B')
          t->y += by;
        if (c == 'C')
          t->x += by;
        if (c == 'D')
          t->x -= by;
        if (c == 'H')
          t->y = by - 1, t->x = t->par[1] ? t->par[1] - 1 : 0;
        if (c == 'J' || c == 'K') { /* erase screen / line */
          int from = p == 0 ? at : c == 'J' ? 0 : line;
          int to = p == 1 ? at + 1 : c == 'J' ? end : line + TVM_COLS;
          memset(t->cell + from, ' ', to - from);
        }
        if (c == 'n' && p == 6) { /* where is the cursor? */
          char r[32];
          int n = snprintf(r, sizeof r, "\x1b[%d;%dR", t->y + 1, t->x + 1);
          tvm_console_write(vm, r, n);
        }
        t->x = t->x < 0 ? 0 : t->x >= TVM_COLS ? TVM_COLS - 1 : t->x;
        t->y = t->y < 0 ? 0 : t->y >= TVM_ROWS ? TVM_ROWS - 1 : t->y;
      } else if (c == 0x1b) {
        t->esc = 1;
      } else if (c == '\r') {
        t->x = 0;
      } else if (c == '\b') {
        if (t->x > 0)
          t->x--;
      } else if (c == '\t') {
        t->x = (t->x + 8) & ~7;
        if (t->x >= TVM_COLS)
          t->x = TVM_COLS - 1;
      } else {
        bool print = c >= 32 && (c & 0xC0) != 0x80;
        bool down = c == '\n';
        if (print && t->x >= TVM_COLS)
          t->x = 0, down = true;
        if (down) {
          if (t->y < TVM_ROWS - 1) {
            t->y++;
          } else {
            memmove(t->cell, t->cell + TVM_COLS, end - TVM_COLS);
            memset(t->cell + end - TVM_COLS, ' ', TVM_COLS);
          }
        }
        if (print)
          t->cell[t->y * TVM_COLS + t->x++] = c < 127 ? (char)c : '?';
      }
    }

  /* 4. draw, bottom right like the resource HUD */
  float w = TVM_COLS * 10 + 8, h = TVM_ROWS * 20 + 8;
  float x = GetScreenWidth() - w - RESOURCE_HUD_MARGIN;
  float y = GetScreenHeight() - h - RESOURCE_HUD_MARGIN;
  GuiPanel((Rectangle){x, y - 24, w, h + 24}, "Computer");
  DrawRectangle(x, y, w, h, BLACK);
  int cur = t->x < TVM_COLS ? t->x : TVM_COLS - 1;
  DrawRectangle(x + 4 + cur * 10, y + 4 + t->y * 20, 10, 20, DARKGRAY);
  for (int i = 0; i < end; i++)
    if (t->cell[i] != ' ')
      DrawTextCodepoint(
          font, t->cell[i],
          (Vector2){x + 4 + (i % TVM_COLS) * 10, y + 4 + (i / TVM_COLS) * 20},
          18, LIGHTGRAY);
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
  case KIND_COMPUTER:
    computer_terminal(world->selected->as.computer.vm);
    break;
  case KIND_ROBOT:
    world->selected->as.robot.query_kind = QUERY_GET_POSITION;
    break;

  default:
    break;
  }
}
