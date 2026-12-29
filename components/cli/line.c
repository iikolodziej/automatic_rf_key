#include "line.h"
#include <string.h>

int line_feed(line_t *line, unsigned char c)
{
    if (c == '\r' || c == '\n') {
        line->text[line->used] = 0;
        int result = line->discard ? -1 : (line->used != 0);
        line->used = 0;
        line->discard = false;
        return result;
    }
    if (c == 8 || c == 127) {
        if (line->used) --line->used;
    } else if (line->used == LINE_LENGTH - 1 || (c < 32 && c != '\t') || c > 126) {
        // Reject the entire line, including any command after an invalid prefix.
        line->discard = true;
    } else {
        line->text[line->used++] = (char)c;
    }
    return 0;
}

int line_split(char *text, const char **argv)
{
    int argc = 0;
    while (*text) {
        text += strspn(text, " \t");
        if (!*text) break;
        if (argc == ARG_COUNT) return -1;
        argv[argc++] = text;
        text += strcspn(text, " \t");
        if (*text) *text++ = 0;
    }
    return argc;
}
