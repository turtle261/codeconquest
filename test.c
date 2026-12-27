#include "include/raylib.h"
#include "vtty.h"
#include <string.h>
#include <unistd.h>
#include <vterm.h>

int temu_main(int argc, char **argv);

int main(int argc, char **argv) {
  if (strncmp("temu", argv[0], 4) == 0) {
    printf("Called as temu\n");
    return temu_main(argc, argv);
  }
  InitWindow(1920, 1080, "vtty");
  SetTargetFPS(60);
  SetExitKey(KEY_NULL);
  const char *args[3] = {
      "temu", "/tmp/diskimage-linux-riscv-2018-09-23/root-riscv64.cfg", NULL};
  Terminal *term = init_terminal("assets/PixelOperatorMono.ttf", argv[0], args);
  char buf[4] = {0};

  while (!WindowShouldClose()) {
    BeginDrawing();
    update_vterm(term);
    update_grid(term);
    draw_grid(term);
    EndDrawing();
    read(term->fds[0], &buf, 3);
    printf("buf: %s\n", buf);
    if (buf[0] == '*') {
      write(term->fds[0], "!!", 4);
    }
    buf[0] = '0';
    buf[1] = '0';
    buf[2] = '0';
    buf[3] = '0';
  }
  free_terminal(term);
  CloseWindow();
  return 0;
}
