/* Files: our own, which are texts, and CSV for others.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE)
 *
 *     FSHEET 1
 *     W 0 14                  column 0 is 14 letters wide
 *     F 2 1 3 2 0 0 0 0       row, column, and the format: kind, decimals, place, style, letters, behind
 *     C 2 1 =SUM(A1:A2)       row, column, what was typed */
#include "FSHEET.H"

typedef struct OUT
{
    char *b;
    long n, room;
    int bad;
} OUT;

static void out(OUT *o, const char *s, int n)
{
    if (o->n + n + 1 > o->room)
    {
        char *q = realloc(o->b, o->room = (o->room + n) * 3 / 2 + 2000);
        if (!q)
        {
            o->bad = 1;
            return;
        }
        o->b = q;
    }
    memcpy(o->b + o->n, s, n);
    o->n += n;
    o->b[o->n] = 0;
}

int sheet_save(SHEET *s, const char *path)
{
    static const FORMAT none;
    OUT o;
    char b[LONGEST + 80];
    int r, c, ok;
    memset(&o, 0, sizeof o);
    out(&o, "FSHEET 1\r\n", 10);
    for (c = 0; c < COLS; c++)
    {
        if (grid_width(s->grid, c) != 10)
        {
            out(&o, b, sprintf(b, "W %d %d\r\n", c, grid_width(s->grid, c)));
        }
    }
    for (r = 0; r < ROWS; r++)
    {
        for (c = 0; c < s->row[r].n; c++)
        {
            CELL *k = s->row[r].cell[c];
            if (k && memcmp(&k->f, &none, sizeof none))
            {
                out(&o, b, sprintf(b, "F %d %d %d %d %d %d %d %d\r\n", r, c, k->f.kind, k->f.places, k->f.align, k->f.style, k->f.color, k->f.paper));
            }
            if (k && k->text)
            {
                out(&o, b, sprintf(b, "C %d %d %s\r\n", r, c, k->text));
            }
        }
    }
    ok = !o.bad && file_write(path, o.b, o.n);
    free(o.b);
    return ok;
}

static int next_number(char **p)
{
    int n = strtol(*p, p, 10);
    while (**p == ' ')
    {
        ++*p;
    }
    return n;
}

int csv_load(SHEET *s, char *t)
{
    static SHEET *only;
    only = s;
    paste_text(only, 0, 0, t, 0);
    undo_free(&s->undo);
    grid_goto(s->grid, 0, 0);
    return 1;
}

int sheet_load(SHEET *s, const char *path)
{
    char *b = file_read(path, NULL), *q, *e;
    int r, c;
    if (!b)
    {
        return 0;
    }
    if (strncmp(b, "FSHEET ", 7))
    {
        csv_load(s, b);
        free(b);
        return 1;
    }
    for (q = b; *q; q = e)
    {
        int kind = *q;
        e = q + strcspn(q, "\r\n");
        while (*e == '\r' || *e == '\n')
        {
            *e++ = 0;
        }
        if (q[1] != ' ')
        {
            continue;
        }
        q += 2;
        r = next_number(&q);
        if (kind == 'W')
        {
            grid_set_width(s->grid, r, next_number(&q));
            continue;
        }
        c = strtol(q, &q, 10);
        q += *q == ' ';
        if (r < 0 || r >= ROWS || c < 0 || c >= COLS)
        {
            continue;
        }
        if (kind == 'C')
        {
            CELL *k = cell_at(s, r, c);
            FORMAT f;
            if (k)
            {
                f = k->f;
            }
            cell_enter(s, r, c, q);
            if (k)
            {
                k->f = f;
            }
        }
        else if (kind == 'F')
        {
            CELL *k = cell_make(s, r, c);
            if (k)
            {
                k->f.kind = next_number(&q);
                k->f.places = next_number(&q);
                k->f.align = next_number(&q);
                k->f.style = next_number(&q);
                k->f.color = next_number(&q);
                k->f.paper = next_number(&q);
            }
        }
    }
    free(b);
    return 1;
}

/* what the cells show; numbers without commas and signs, so that others can read them */
char *csv_make(SHEET *s, int r0, int c0, int r1, int c1, int separator, long *size)
{
    OUT o;
    char b[LONGEST + 20], sep = separator, *q;
    int r, c;
    memset(&o, 0, sizeof o);
    for (r = r0; r <= r1; r++)
    {
        for (c = c0; c <= c1; c++)
        {
            CELL *k = cell_at(s, r, c);
            if (c > c0)
            {
                out(&o, &sep, 1);
            }
            if (!k)
            {
                continue;
            }
            if (k->kind == V_NUMBER && k->f.kind != F_DATE)
            {
                sprintf(b, "%.12g", k->value);
            }
            else
            {
                cell_show(k, b);
            }
            if (separator != '\t' && (strchr(b, sep) || strchr(b, '"')))
            {
                out(&o, "\"", 1);
                for (q = b; *q; q++)
                {
                    out(&o, q, 1);
                    if (*q == '"')
                    {
                        out(&o, q, 1);
                    }
                }
                out(&o, "\"", 1);
            }
            else
            {
                out(&o, b, strlen(b));
            }
        }
        out(&o, "\r\n", 2);
    }
    *size = o.n;
    if (o.bad)
    {
        free(o.b);
        return NULL;
    }
    return o.b;
}
