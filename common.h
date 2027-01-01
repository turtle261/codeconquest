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
#pragma once
#include "box3d/include/box3d/box3d.h"
#include "include/raylib.h"
#include "include/rcamera.h"
#include "include/rlgl.h"

#define TIMESTEP (1.0f / 60.0f)
#define SUBSTEP 4

#define GROUND_TILE_SIZE                                                       \
  4.0f /* world units covered by one copy of ground.png */

/* Maximum size: (2^8)=255 */
#define MAX_UNIQUE_MODEL_SOURCES 64
#define MAP_SQUARE_SIZE 2048.0f
#define RANDOM_SEED 26

/* General helper functions */
// static inline Vector3 to_vec3(b3Vec3 v) { return (Vector3){v.x, v.y, v.z}; }

// static inline b3Vec3 to_b3vec3(Vector3 v) { return (b3Vec3){v.x, v.y, v.z}; }

#define to_vec3(v)                                                             \
  (Vector3) { v.x, v.y, v.z }

#define to_b3vec3(v)                                                           \
  (b3Vec3) { v.x, v.y, v.z }
/* UI */

#define RESOURCE_HUD_W 208
#define RESOURCE_HUD_H 96
#define RESOURCE_HUD_MARGIN 16
#define MAX_COMPUTERS 8
#define MAX_HVC1_LINE_SIZE 128

/* Orders for KIND_ROBOT entities */
typedef enum OrderKind {
  ORDER_NONE = 0,
  ORDER_MOVE_TO,      // Move to coordinates
  ORDER_SET_VELOCITY, // 3D vector relative to current position. FLT_MAX means
                      // maximum speed.
  ORDER_HARVEST_RESOURCE
} OrderKind;
/* Orders for KIND_ROBOT entities */
typedef enum QueryKind {
  QUERY_NONE = 0,
  QUERY_GET_VELOCITY,
  QUERY_GET_POSITION,
  QUERY_LOOK_AROUND,
  QUERY_GET_INVENTORY
} QueryKind;

typedef struct Order {
  uint8_t kind; // OrderKind
  b3Vec3 set_data;
} Order;

#define BUILD_MENU_W 128
#define THUMBNAIL_SIZE 200
