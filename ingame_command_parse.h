#include "common.h"

#include "box3d/include/box3d/box3d.h"
#include "include/raylib.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#define MAX_COMMANDS_PER_COMPUTER_PER_PROCESS 255

typedef struct Command {
  uint16_t robot_id;
  uint8_t kind;     /* QueryKind/OrderKind*/
  uint8_t type : 1; /* 0=query, 1=order */
  b3Vec3 order_set_data;
} Command;

typedef struct Commands {
  Command list_of_commands[MAX_COMMANDS_PER_COMPUTER_PER_PROCESS];
  uint8_t len; /* Number of commands */
} Commands;

static inline Commands parse_command_lines(int fd) {
  Commands retval = {0};
  int dupfd = dup(fd);
  if (dupfd < 0) {
    return retval;
  }

  FILE *console = fdopen(dupfd, "r");
  if (!console) {
    close(dupfd);
    return retval;
  }
  char *buf = 0;
  buf = calloc(128, (sizeof(char)));
  size_t buflen = 128;

  while (getline(&buf, &buflen, console) != -1 &&
         retval.len < MAX_COMMANDS_PER_COMPUTER_PER_PROCESS) {
    if (buf[0] == '!') {
      b3Vec3 dat;
      unsigned short id;
      if (sscanf(buf, " !VEL %hu ( %f , %f , %f ) ", &id, &dat.x, &dat.y,
                 &dat.z) == 4) {
        retval.list_of_commands[retval.len++] =
            (Command){.robot_id = id,
                      .type = 1,
                      .kind = ORDER_SET_VELOCITY,
                      .order_set_data = dat};
      } else if (sscanf(buf, " !POS %hu ( %f , %f , %f ) ", &id, &dat.x, &dat.y,
                        &dat.z) == 4) {
        retval.list_of_commands[retval.len++] =
            (Command){.robot_id = id,
                      .type = 1,
                      .kind = ORDER_MOVE_TO,
                      .order_set_data = dat};
      } else if (sscanf(buf, " !HAR %hu ( %f , %f , %f ) ", &id, &dat.x, &dat.y,
                        &dat.z) == 4) {
        retval.list_of_commands[retval.len++] =
            (Command){.robot_id = id,
                      .type = 1,
                      .kind = ORDER_HARVEST_RESOURCE,
                      .order_set_data = dat};
      }

    } else if (buf[0] == '?') {
      unsigned short id;
      if (sscanf(buf, "?VEL %hu ", &id) == 1) {
        retval.list_of_commands[retval.len++] =
            (Command){.type = 0, .kind = QUERY_GET_VELOCITY, .robot_id = id};
      } else if (sscanf(buf, "?POS %hu ", &id) == 1) {
        retval.list_of_commands[retval.len++] =
            (Command){.type = 0, .kind = QUERY_GET_POSITION, .robot_id = id};
      } else if (sscanf(buf, "?SEE %hu ", &id) == 1) {
        retval.list_of_commands[retval.len++] =
            (Command){.type = 0, .kind = QUERY_LOOK_AROUND, .robot_id = id};
      } else if (sscanf(buf, "?INV %hu ", &id) == 1) {
        retval.list_of_commands[retval.len++] =
            (Command){.type = 0, .kind = QUERY_GET_INVENTORY, .robot_id = id};
      }
    }
  }
  free(buf);
  fclose(console);
  return retval;
}

static inline FILE *file_from_fd(int fd) {
  int dupfd = dup(fd);
  if (dupfd < 0) {
    return NULL;
  }
  FILE *console = fdopen(dupfd, "w");
  if (!console) {
    close(dupfd);
    return NULL;
  }
  return console;
}
