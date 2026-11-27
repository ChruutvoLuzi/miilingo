#include "tsv.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_FILE (1024 * 1024)

char *tsv_read(const char *path)
{
    FILE *f = fopen(path, "rb");
    long size;
    size_t n;
    char *buf;

    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size <= 0 || size > MAX_FILE) {
        fclose(f);
        return NULL;
    }
    buf = malloc((size_t)size + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    n = fread(buf, 1, (size_t)size, f);
    fclose(f);
    buf[n] = '\0';
    /* Spreadsheets and Notepad like to put a byte order mark first. */
    if (n >= 3 && (unsigned char)buf[0] == 0xEF && (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF)
        memmove(buf, buf + 3, n - 3 + 1);
    return buf;
}

char *tsv_line(char **cursor)
{
    char *p = *cursor;

    while (p && *p) {
        char *line = p, *e = p, *q;

        while (*e && *e != '\n') e++;
        p = *e ? e + 1 : e;
        *e = '\0';
        if (e > line && e[-1] == '\r')
            e[-1] = '\0';

        q = line;
        while (*q == ' ' || *q == '\t') q++;
        if (*q && *q != '#') {
            *cursor = p;
            return line;
        }
    }
    *cursor = p;
    return NULL;
}

int tsv_cells(char *line, char **cells, int max)
{
    char *p = line;
    int n = 0;

    while (n < max) {
        char *e = p, *t;
        bool last;

        while (*e && *e != '\t') e++;
        last = *e == '\0';
        *e = '\0';
        while (*p == ' ') p++;
        t = e;
        while (t > p && t[-1] == ' ') *--t = '\0';
        cells[n++] = p;
        if (last)
            break;
        p = e + 1;
    }
    return n;
}
