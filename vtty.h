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

/* Tiny Terminal Emulator */
/* Usage:
 */
#include "include/raylib.h"
#include <fcntl.h>
#include <pty.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vterm.h>
#include <vterm_keycodes.h>

#define TERM_COLUMNS 80
#define TERM_ROWS 30
#define TERM_CHAR_HEIGHT 20
#define TERM_CHAR_WIDTH 10
#define TERM_WIDTH 800
#define TERM_HEIGHT 600

static const VTermKey keymap[KEY_KP_EQUAL + 1] = {
    [KEY_ENTER] = VTERM_KEY_ENTER,
    [KEY_TAB] = VTERM_KEY_TAB,
    [KEY_BACKSPACE] = VTERM_KEY_BACKSPACE,
    [KEY_ESCAPE] = VTERM_KEY_ESCAPE,
    [KEY_UP] = VTERM_KEY_UP,
    [KEY_DOWN] = VTERM_KEY_DOWN,
    [KEY_LEFT] = VTERM_KEY_LEFT,
    [KEY_RIGHT] = VTERM_KEY_RIGHT,
    [KEY_INSERT] = VTERM_KEY_INS,
    [KEY_DELETE] = VTERM_KEY_DEL,
    [KEY_HOME] = VTERM_KEY_HOME,
    [KEY_END] = VTERM_KEY_END,
    [KEY_PAGE_UP] = VTERM_KEY_PAGEUP,
    [KEY_PAGE_DOWN] = VTERM_KEY_PAGEDOWN,
    [KEY_F1] = VTERM_KEY_FUNCTION(1),
    [KEY_F2] = VTERM_KEY_FUNCTION(2),
    [KEY_F3] = VTERM_KEY_FUNCTION(3),
    [KEY_F4] = VTERM_KEY_FUNCTION(4),
    [KEY_F5] = VTERM_KEY_FUNCTION(5),
    [KEY_F6] = VTERM_KEY_FUNCTION(6),
    [KEY_F7] = VTERM_KEY_FUNCTION(7),
    [KEY_F8] = VTERM_KEY_FUNCTION(8),
    [KEY_F9] = VTERM_KEY_FUNCTION(9),
    [KEY_F10] = VTERM_KEY_FUNCTION(10),
    [KEY_F11] = VTERM_KEY_FUNCTION(11),
    [KEY_F12] = VTERM_KEY_FUNCTION(12),
    [KEY_KP_0] = VTERM_KEY_KP_0,
    [KEY_KP_1] = VTERM_KEY_KP_1,
    [KEY_KP_2] = VTERM_KEY_KP_2,
    [KEY_KP_3] = VTERM_KEY_KP_3,
    [KEY_KP_4] = VTERM_KEY_KP_4,
    [KEY_KP_5] = VTERM_KEY_KP_5,
    [KEY_KP_6] = VTERM_KEY_KP_6,
    [KEY_KP_7] = VTERM_KEY_KP_7,
    [KEY_KP_8] = VTERM_KEY_KP_8,
    [KEY_KP_9] = VTERM_KEY_KP_9,
    [KEY_KP_DECIMAL] = VTERM_KEY_KP_PERIOD,
    [KEY_KP_DIVIDE] = VTERM_KEY_KP_DIVIDE,
    [KEY_KP_MULTIPLY] = VTERM_KEY_KP_MULT,
    [KEY_KP_SUBTRACT] = VTERM_KEY_KP_MINUS,
    [KEY_KP_ADD] = VTERM_KEY_KP_PLUS,
    [KEY_KP_ENTER] = VTERM_KEY_KP_ENTER,
    [KEY_KP_EQUAL] = VTERM_KEY_KP_EQUAL,
};

/* Convert uppercase Raylib key to lowercase vterm character key */
static inline uint32_t to_lower(KeyboardKey key) { return key + 32; }

typedef struct Terminal {
  char *grid;    /* The character grid that is maintained to print via raylib */
  Color *colors; /* The color grid */
  Font font;     /* Font to render with in raylib; should be monospace*/
  VTermScreen *screen;
  VTerm *term;
  int fd; /* The forkpty file descriptor */
  pid_t pid;
  char buf[4096];
  int fds[2]; /* socketpair: 0 is parent, 1 child */
} Terminal;

/* Forwards 2, but runs three program args -- third must be fd */
static inline Terminal *init_terminal(const char *font_path,
                                      const char *program_path,
                                      const char **program_arg) {
  Terminal *terminal = calloc(1, sizeof(Terminal));
  if (!terminal) {
    goto fail;
  }
  terminal->grid = calloc(TERM_ROWS * TERM_COLUMNS, sizeof(*terminal->grid));
  if (!terminal->grid) {
    goto fail;
  }
  terminal->colors =
      calloc(TERM_ROWS * TERM_COLUMNS, sizeof(*terminal->colors));
  if (!terminal->colors) {
    goto fail;
  }
  terminal->term = vterm_new(TERM_ROWS, TERM_COLUMNS);
  if (!terminal->term) {
    goto fail;
  }
  terminal->screen = vterm_obtain_screen(terminal->term);
  if (!terminal->screen) {
    goto fail;
  }
  vterm_set_utf8(terminal->term, 1);

  /* This will set the preferred font but fallback to something ugly */
  terminal->font = LoadFontEx(font_path, TERM_CHAR_HEIGHT, NULL, 0);

  /* We should have our damn data structure now. Now actually initialize. */

  /* Initialize opacity to be opaque because we calloc'd */
  for (unsigned short i = 0; i < TERM_ROWS * TERM_COLUMNS; ++i) {
    terminal->colors[i].a = 255; /* Everything else already zeroed, so the list
                          is uniform opaque black now*/
  }

  vterm_screen_reset(terminal->screen, 1); /* init screen to blank state */

  if (socketpair(AF_UNIX, SOCK_STREAM, 0, terminal->fds) == -1) {
    perror("socketpair");
    exit(1);
  }
  fcntl(terminal->fds[0], F_SETFL, O_NONBLOCK);
  fcntl(terminal->fds[1], F_SETFL, O_NONBLOCK);

  struct winsize terminal_size = {.ws_row = TERM_ROWS, .ws_col = TERM_COLUMNS};

  pid_t pid = forkpty(&terminal->fd, NULL, NULL, &terminal_size);
  if (pid < 0) { /*Ugh */
    goto fail;
  }
  char fdstr[16] = {0};
  sprintf(fdstr, "%d", terminal->fds[1]);
  /* If the current pid==0, then it's executing in the previously forked pty. */
  if (pid == 0 &&
      execl(program_path, program_arg[0], program_arg[1], fdstr, NULL) == -1) {
    perror("execl");
    _exit(127); /* Exit with command not found error code if execl failed
                   because then that process wasn't swallowed by program_path */
  }

  terminal->pid = pid; /* So it can be deleted later */

  /* Make read and write return immediately */
  fcntl(terminal->fd, F_SETFL, O_NONBLOCK);
  return terminal;
fail:
  if (terminal) {
    free(terminal->grid);
    free(terminal->colors);
    if (terminal->term) {
      vterm_free(terminal->term);
    }

    free(terminal);
  }
  return NULL;
}

static inline void pump_vterm(Terminal *terminal) {
  ssize_t n = 0;
  size_t len = 0;
  while ((n = read(terminal->fd, terminal->buf, sizeof(terminal->buf))) >
         0) { /* Get chars from program, write into vterm*/
    vterm_input_write(terminal->term, terminal->buf, n);
  }
  while ((len = vterm_output_read(terminal->term, terminal->buf,
                                  sizeof(terminal->buf))) >
         0) { /* Send keys entered into vterm over to the program */
    n = write(terminal->fd, terminal->buf, len);
  }
}

static inline void update_vterm(Terminal *terminal) {
  /* Handle Raylib Keyboard input being passed into the VTerm */
  int c;

  VTermModifier mod = VTERM_MOD_NONE;
  if (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) {
    mod |= VTERM_MOD_CTRL;
  }
  if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) {
    mod |= VTERM_MOD_SHIFT;
  }
  if (IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)) {
    mod |= VTERM_MOD_ALT;
  }
  while ((c = GetCharPressed()) > 0) {

    vterm_keyboard_unichar(terminal->term, c, mod);
  }
  KeyboardKey key;
  while ((key = (KeyboardKey)GetKeyPressed()) != 0) {
    if ((mod & VTERM_MOD_CTRL) && key >= KEY_A && key <= KEY_Z) {
      vterm_keyboard_unichar(terminal->term, to_lower(key), mod);
    } else if (key > 0 && key <= KEY_KP_EQUAL) {
      vterm_keyboard_key(terminal->term, keymap[key], mod);
    }
  }

  pump_vterm(terminal);
}

/* Updates the character and colors grids based on the VTermScreen */
static inline void update_grid(Terminal *terminal) {
  VTermScreenCell cell;
  for (unsigned short i = 0; i < TERM_ROWS; ++i) {
    for (unsigned short j = 0; j < TERM_COLUMNS; ++j) {
      vterm_screen_get_cell(terminal->screen, (VTermPos){i, j}, &cell);
      vterm_screen_convert_color_to_rgb(
          terminal->screen,
          &cell.fg); /* Necessary to make colors RGB accessible. */
      if (cell.width > 1 || cell.width <= 0) { /* Anomolous characters*/
        terminal->grid[i * TERM_COLUMNS + j] = '?';
        terminal->colors[i * TERM_COLUMNS + j] = BLACK;
      } else { /* Good characters */
        terminal->grid[i * TERM_COLUMNS + j] =
            cell.chars[0] < 128 ? cell.chars[0] : '?';
        terminal->colors[i * TERM_COLUMNS + j] =
            (Color){cell.fg.rgb.red, cell.fg.rgb.green, cell.fg.rgb.blue, 255};
      }
    }
  }
}

/* Draws the terminal centered on the screen with a 800x600 size */
static inline void draw_grid(Terminal *terminal) {
  uint16_t xp = (GetScreenWidth() - TERM_WIDTH) / 2;
  uint16_t yp = (GetScreenHeight() - TERM_HEIGHT) / 2;
  DrawRectangle(xp, yp, TERM_WIDTH, TERM_HEIGHT, BLACK);

  xp -= TERM_CHAR_WIDTH;
  for (unsigned i = 0; i < TERM_ROWS; ++i) {
    for (unsigned j = 0, col = 0; j < TERM_COLUMNS; ++j) {
      char cstr[2] = {terminal->grid[i * TERM_COLUMNS + j], 0};
      DrawTextEx(terminal->font, &cstr[0],
                 (Vector2){(xp + (col += TERM_CHAR_WIDTH)),
                           yp + (i * TERM_CHAR_HEIGHT)},
                 TERM_CHAR_HEIGHT, 0, terminal->colors[i * TERM_COLUMNS + j]);
    }
  }
}

void free_terminal(Terminal *terminal) {
  if (terminal) {
    free(terminal->grid);
    free(terminal->colors);
    if (terminal->term) {
      vterm_free(terminal->term);
    }
    kill(terminal->pid, SIGTERM);    /* Kill execl'd process */
    waitpid(terminal->pid, NULL, 0); /* Wait for the execl'd process to end*/

    close(terminal->fd); /* Close forkpty's file descriptor */
    close(terminal->fds[0]);
    close(terminal->fds[1]);
    UnloadFont(
        terminal->font); /* TODO: Fix. Each terminal loads it's own font */
    free(terminal);
  }
}
