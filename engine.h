/* 3D Physics Game Engine */

#include "box3d/include/box3d/box3d.h"

#include "camera.h"
#include "include/raylib.h"
#include "include/rcamera.h"
#include "include/rlgl.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define TIMESTEP (1.0f / 60.0f)
#define SUBSTEP 4
#define VEC3GROUND                                                             \
  (Vector3) {                                                                  \
    this->ground_definition.position.x,                                        \
        this->ground_box.base.aabb.upperBound.y +                              \
            this->ground_definition.position.y,                                \
        this->ground_definition.position.z                                     \
  }

#define BACKGROUND_COLOR RAYWHITE
#define GROUND_COLOR DARKGRAY

#define GROUND_TILE_SIZE                                                       \
  4.0f /* world units covered by one copy of ground.png */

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

static inline Vector3 to_vec3(b3Vec3 v) { return (Vector3){v.x, v.y, v.z}; }

static inline b3Vec3 to_b3vec3(Vector3 v) { return (b3Vec3){v.x, v.y, v.z}; }

static inline char want_window_open(void) { return !WindowShouldClose(); }

typedef struct World {
  /* Physics Componenents*/
  b3WorldDef world_definition;
  b3BodyDef ground_definition;
  b3BoxHull ground_box;
  b3ShapeDef ground_shape_definition;
  b3BodyId ground_id;
  b3WorldId world_id;
  /* Rendering Components */
  Camera camera;
  Color background_color;
  unsigned char fps; // Max 255 FPS...
  unsigned resolution
      : 24; // Left 12 bits=width, Right 12 = height; max 4095x4095
  Texture2D ground_texture;
} World;

/* Create and begin rendering a default world (3D, 10m/s downwards gravity) */
World *create_world(unsigned char fps, unsigned short resolution_width,
                    unsigned short resolution_height, char *title) {
  World *retval = calloc(1, sizeof(World));
  /* Return NULL if resolution inputs are invalid */
  if (resolution_width > 4095 || resolution_height > 4095) {
    return NULL;
  }
  retval->resolution = resolution_width;
  retval->resolution <<= 12; // Shift the width over
  retval->resolution += resolution_height;
  retval->fps = fps;

  retval->world_definition = b3DefaultWorldDef();
  retval->world_id = b3CreateWorld(&retval->world_definition);
  retval->ground_definition = b3DefaultBodyDef();
  retval->ground_definition.position = (b3Vec3){0.0f, -10.0f, 0.0f};
  retval->ground_id =
      b3CreateBody(retval->world_id, &retval->ground_definition);
  retval->ground_box = b3MakeBoxHull(90000.0f, 10.0f, 90000.0f);
  retval->ground_shape_definition = b3DefaultShapeDef();
  b3CreateHullShape(retval->ground_id, &retval->ground_shape_definition,
                    &retval->ground_box.base);

  /*
  Camera camera = {0};
  camera.position = (Vector3){0.0f, 2.0f, 4.0f}; // Camera position
  camera.target = (Vector3){0.0f, 2.0f, 0.0f};   // Camera looking at point
  camera.up =
      (Vector3){0.0f, 1.0f, 0.0f}; // Camera up vector (rotation towards target)
  camera.fovy = CAMERA_FOV;
  retval->camera = camera;
  */
  camera_init(&retval->camera);

  retval->background_color = BACKGROUND_COLOR;
  InitWindow(resolution_width, resolution_height, title);
  SetTargetFPS(retval->fps);
  Vector3 ground = {retval->ground_definition.position.x,
                    retval->ground_box.base.aabb.upperBound.y +
                        retval->ground_definition.position.y,
                    retval->ground_definition.position.z};

  // DisableCursor(); // Limit cursor to relative movement inside the window
  retval->ground_texture = LoadTexture("ground.png");
  GenTextureMipmaps(&retval->ground_texture);
  SetTextureFilter(retval->ground_texture, TEXTURE_FILTER_TRILINEAR);
  SetTextureFilter(retval->ground_texture, TEXTURE_FILTER_ANISOTROPIC_16X);
  SetTextureWrap(retval->ground_texture, TEXTURE_WRAP_REPEAT);

  BeginDrawing();

  BeginMode3D(retval->camera);
  DrawPlane(ground, (Vector2){32.0f, 32.0f}, GROUND_COLOR); // Draw ground
  ClearBackground(retval->background_color);
  return retval;
}
void delete_world(World *this) {
  if (this) {
    EndMode3D();
    EndDrawing();
    b3DestroyWorld(this->world_id);
    UnloadTexture(this->ground_texture);
    free(this);
    CloseWindow();
  }
}
void step_world(World *this) {
  if (this) {
    camera_update(&this->camera);
    BeginDrawing();
    BeginMode3D(this->camera);
    // UpdateCamera(&this->camera, CAMERA_FREE);
    ClearBackground(this->background_color);
    b3World_Step(this->world_id, TIMESTEP, SUBSTEP);
    draw_ground(this->ground_texture, VEC3GROUND,
                (Vector2){this->ground_box.base.aabb.upperBound.x -
                              this->ground_box.base.aabb.lowerBound.x,
                          this->ground_box.base.aabb.upperBound.z -
                              this->ground_box.base.aabb.lowerBound.z});
    /*DrawPlane(VEC3GROUND,
              (Vector2){(this->ground_box.base.aabb.upperBound.x -
                         this->ground_box.base.aabb.lowerBound.x),
                        (this->ground_box.base.aabb.upperBound.z -
                         this->ground_box.base.aabb.lowerBound.z)},
              GROUND_COLOR); // Draw ground
  */
  }
}

void end_world_step(void) {
  EndMode3D();
  EndDrawing();
}
