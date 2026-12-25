/* The port for scripts, "FSHEET": what other programs can ask for, through STREX.
 *   OPEN path      SAVE [path]      EXPORT path (CSV)      NEW      WHERE: the chosen cell, or range
 *   GETCELL A1     GETFORMULA A1    SETCELL A1 text        SELECT A1:B5      IMPORT A1 path (CSV)      CHART BARS|LINES|PIE
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "FSHEET.H"
#include <strex.h>

static void new_later(char *arg)
{
    (void)arg;
    sheet_new();
}

static void chart_later(char *arg)
{
    chart_new(sheet_top(), toupper(*arg) == 'L' ? 1 : toupper(*arg) == 'P' ? 2 : 0);
}

static long command(char *cmd, char *arg)
{
    SHEET *s = sheet_top();
    char b[LONGEST + 20], a[12], e[12], *q;
    int r0, c0, r1, c1, x, rows, cols;
    const char *t;
    long size;
    if (!strcmp(cmd, "OPEN"))
    {
        if (!file_exists(arg))                  /* without an alert, which would wait for the user */
        {
            return strex_fail("There is no such file.");
        }
        return sheet_open(arg) ? STREX_OK : strex_fail("It can't be opened.");
    }
    if (!strcmp(cmd, "NEW"))
    {
        strex_later(new_later, "");
        return STREX_OK;
    }
    if (!s)
    {
        return strcmp(cmd, "GETCELL") && strcmp(cmd, "SETCELL") ? STREX_UNKNOWN : strex_fail("No sheet is open.");
    }
    if (!strcmp(cmd, "SAVE"))
    {
        if (*arg)
        {
            sprintf(s->path, "%.139s", arg);
        }
        if (!*s->path || !sheet_save(s, s->path))
        {
            return strex_fail("It can't be saved.");
        }
        s->changed = 0;
        sheet_title(s);
        return STREX_OK;
    }
    if (!strcmp(cmd, "EXPORT"))
    {
        sheet_end(s, &rows, &cols);
        q = csv_make(s, 0, 0, rows - 1, cols - 1, ',', &size);
        x = q && file_write(arg, q, size);
        free(q);
        return x ? STREX_OK : strex_fail("The file can't be written.");
    }
    if (!strcmp(cmd, "WHERE"))
    {
        grid_range(s->grid, &r0, &c0, &r1, &c1);
        sprintf(b, r0 == r1 && c0 == c1 ? "%s" : "%s:%s", cell_name(r0, c0, a), cell_name(r1, c1, e));
        strex_result(b);
        return STREX_OK;
    }
    if (!strcmp(cmd, "CHART"))
    {
        strex_later(chart_later, arg);
        return STREX_OK;
    }
    if (strcmp(cmd, "GETCELL") && strcmp(cmd, "GETFORMULA") && strcmp(cmd, "SETCELL") && strcmp(cmd, "SELECT") && strcmp(cmd, "IMPORT"))
    {
        return STREX_UNKNOWN;
    }
    t = cell_ref(arg, &r0, &c0, &x);
    if (!t || r0 >= ROWS || c0 >= COLS)
    {
        return strex_fail("There is no such cell.");
    }
    if (!strcmp(cmd, "SELECT"))
    {
        r1 = r0;
        c1 = c0;
        if (*t == ':')
        {
            cell_ref(t + 1, &r1, &c1, &x);
        }
        grid_select(s->grid, r0, c0, r1, c1);
        return STREX_OK;
    }
    t += *t == ' ';
    if (!strcmp(cmd, "SETCELL"))
    {
        if (strlen(t) >= LONGEST)
        {
            return strex_fail("This is too long.");
        }
        undo_begin(s);
        change(s, r0, c0, t);
        done(s);
        ctl_redraw(s->grid);
        return STREX_OK;
    }
    if (!strcmp(cmd, "IMPORT"))
    {
        q = file_read(t, NULL);
        if (!q)
        {
            return strex_fail("The file can't be read.");
        }
        undo_begin(s);
        paste_text(s, r0, c0, q, 0);
        free(q);
        done(s);
        ctl_redraw(s->grid);
        return STREX_OK;
    }
    {
        CELL *c = cell_at(s, r0, c0);
        *b = 0;
        if (c)
        {
            if (!strcmp(cmd, "GETCELL"))
            {
                cell_show(c, b);
            }
            else if (c->text)
            {
                strcpy(b, c->text);
            }
        }
        strex_result(b);
    }
    return STREX_OK;
}

void port_open(void)
{
    strex_open("FSHEET", command);
}
