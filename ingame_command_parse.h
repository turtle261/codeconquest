#include "common.h"

#include "box3d/include/box3d/box3d.h"
#include "include/raylib.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef struct QueryCommand {
  uint16_t robot_id;
  uint8_t kind;
} QueryCommand;

#define STR_QUERY_GET_POSITION "POS"
#define STR_QUERY_GET_VELOCITY "VEL"
#define STR_ORDER_SET_VELOCITY "VEL"
#define STR_ORDER_MOVE_TO "POS"

unsigned short get_value_from_line(char *line, unsigned char lineidx,
                                   unsigned char *finalidx) {
  char value_word[32] = {0};
  for (unsigned char i = 0; i < (32 - lineidx); ++i) {
    if (line[i + lineidx] == ' ' || line[i + lineidx] == '\n' ||
        line[i + lineidx] == '-') {
      value_word[i] = '\0';
      if (finalidx) { /* If finalidx is not a NULL pointer then set it to this
                         value */
        *finalidx = lineidx + (i - 1);
      }
      i = 32; // leave the for loop
    } else {
      value_word[i] = line[i + lineidx];
    }
  }
  return (unsigned short)strtoull(value_word, NULL, 16);
}

QueryCommand parse_file_query(char *str, uint8_t kind) {
  QueryCommand retval = {0};
  char data[32] = {0};
  // If Kind = 0, query, if 1, order.
  if (!kind) {
    snprintf(data, 30, "%s", str);
    if (strncmp(STR_QUERY_GET_VELOCITY, data,
                sizeof(STR_QUERY_GET_VELOCITY) - 1) == 0) {
      retval.kind = QUERY_GET_VELOCITY;
      retval.robot_id =
          get_value_from_line(data, sizeof(STR_QUERY_GET_VELOCITY) - 1, NULL);
      return retval;
    } else if (strncmp(STR_QUERY_GET_POSITION, data,
                       sizeof(STR_QUERY_GET_POSITION) - 1) == 0) {
      retval.kind = QUERY_GET_POSITION;
      retval.robot_id =
          get_value_from_line(data, sizeof(STR_QUERY_GET_POSITION) - 1, NULL);
      return retval;
    } else
      return (QueryCommand){0, 0};

  } else {
    snprintf(data, 30, "%s", str);
    if (strncmp(STR_ORDER_SET_VELOCITY, data,
                sizeof(STR_ORDER_SET_VELOCITY) - 1) == 0) {
      return retval;
    } else if (strncmp(STR_ORDER_MOVE_TO, data,
                       sizeof(STR_ORDER_MOVE_TO) - 1) == 0) {
      return retval;
    } else
      return (QueryCommand){0, 0};
  }

  return retval;
}
