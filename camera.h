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

#include "include/raylib.h"
#include "include/raymath.h"
#include "include/rcamera.h"

#define RTS_PAN_SPEED 35.0f  /* ground units per second */
#define RTS_ORBIT_SPEED 1.5f /* radians per second */
#define RTS_ZOOM_STEP 2.0f   /* units per wheel notch */
#define RTS_MIN_DIST 5.0f
#define RTS_MAX_DIST 120.0f
#define DEFAULT_CAMERA_FOV 55.0f

static inline void camera_init(Camera3D *this) {
  this->position = (Vector3){0.0f, 20.0f, 15.0f}; // Camera position
  this->target = (Vector3){0.0f, 0.0f, 0.0f};     // Camera looking at point
  this->up =
      (Vector3){0.0f, 1.0f, 0.0f}; // Camera up vector (rotation towards target)
  this->fovy = DEFAULT_CAMERA_FOV;
  this->projection = CAMERA_PERSPECTIVE;
}

static inline void camera_update(Camera3D *this) {
  float dt = GetFrameTime();
  float pan = RTS_PAN_SPEED * dt;

  Vector3 move = {(IsKeyDown(KEY_W) - IsKeyDown(KEY_S)) * pan,
                  (IsKeyDown(KEY_D) - IsKeyDown(KEY_A)) * pan, 0.0f};
  UpdateCameraPro(this, move, (Vector3){0.0f, 0.0f, 0.0f},
                  -GetMouseWheelMove() * RTS_ZOOM_STEP);

  if (IsKeyDown(KEY_Q))
    CameraYaw(this, -RTS_ORBIT_SPEED * dt, true);
  if (IsKeyDown(KEY_E))
    CameraYaw(this, RTS_ORBIT_SPEED * dt, true);

  /* Keep the zoom within limits */
  float d = Vector3Distance(this->position, this->target);
  if (d < RTS_MIN_DIST)
    CameraMoveToTarget(this, RTS_MIN_DIST - d);
  else if (d > RTS_MAX_DIST)
    CameraMoveToTarget(this, RTS_MAX_DIST - d);
}
