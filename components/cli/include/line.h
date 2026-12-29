#pragma once
#include <stdbool.h>
#include <stddef.h>

enum { LINE_LENGTH = 192, ARG_COUNT = 12 };
typedef struct {
    char text[LINE_LENGTH];
    size_t used;
    bool discard;
} line_t;

// 1 complete, 0 incomplete/empty, -1 rejected. Consume before the next byte.
int line_feed(line_t *line, unsigned char c);
int line_split(char *text, const char **argv);
