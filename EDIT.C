/* Changes: Undo, and what comes from the clipboard.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "FSHEET.H"
#include <contact.h>

/* ---- Undo ---- a list for each direction: how the cells were. A group belongs together */

void undo_free(STEP **list)
{
    while (*list)
    {
        STEP *t = *list;
        *list = t->next;
        free(t->text);
        free(t);
    }
}

void undo_begin(SHEET *s)
{
    s->group++;
    undo_free(&s->redo);
}

static void note(SHEET *s, STEP **list, int group, int op, int row, int col)
{
    STEP *t = calloc(1, sizeof *t);
    CELL *c = op ? NULL : cell_at(s, row, col);
    if (!t)
    {
        undo_free(list);                        /* no memory: then no Undo, rather than a wrong one */
        return;
    }
    t->group = group;
    t->op = op;
    t->row = row;
    t->col = col;
    if (c)
    {
        t->text = c->text ? strdup(c->text) : NULL;
        t->f = c->f;
    }
    t->next = *list;
    *list = t;
}

void undo_cell(SHEET *s, int row, int col)
{
    note(s, &s->undo, s->group, 0, row, col);
}

static void set_format(SHEET *s, int row, int col, const FORMAT *f)
{
    static const FORMAT none;
    CELL *c = memcmp(f, &none, sizeof none) ? cell_make(s, row, col) : cell_at(s, row, col);
    if (c)
    {
        c->f = *f;
    }
}

static void back(SHEET *s, STEP **from, STEP **to)
{
    STEP *t = *from;
    int group = t ? t->group : 0, row = -1, col = 0;
    if (!t)
    {
        return;
    }
    s->group++;
    while ((t = *from) != NULL && t->group == group)
    {
        if (t->op)
        {
            int rows = toupper(t->op) == 'R', in = t->op == 'R' || t->op == 'C';
            note(s, to, s->group, in ? tolower(t->op) : toupper(t->op), t->row, t->col);
            shift(s, t->row, in ? -t->col : t->col, rows);
        }
        else
        {
            note(s, to, s->group, 0, t->row, t->col);
            cell_enter(s, t->row, t->col, t->text ? t->text : "");
            set_format(s, t->row, t->col, &t->f);
            row = t->row;
            col = t->col;
        }
        *from = t->next;
        free(t->text);
        free(t);
    }
    done(s);
    ctl_redraw(s->grid);
    if (row >= 0)
    {
        grid_goto(s->grid, row, col);
    }
}

void m_undo(FORM *f, CONTROL *c)
{
    SHEET *s = sheet_top();
    (void)f;
    (void)c;
    if (s && !grid_typed(s->grid))
    {
        back(s, &s->undo, &s->redo);
    }
}

void m_redo(FORM *f, CONTROL *c)
{
    SHEET *s = sheet_top();
    (void)f;
    (void)c;
    if (s && !grid_typed(s->grid))
    {
        back(s, &s->redo, &s->undo);
    }
}

/* ---- changes ---- */

void change(SHEET *s, int row, int col, const char *text)
{
    CELL *c = cell_at(s, row, col);
    if (strcmp(c && c->text ? c->text : "", text))
    {
        undo_cell(s, row, col);
        cell_enter(s, row, col, text);
        s->changed = 1;
    }
}

void change_format(SHEET *s, int row, int col, const FORMAT *f)
{
    undo_cell(s, row, col);
    set_format(s, row, col, f);
    s->changed = 1;
}

void done(SHEET *s)
{
    int r0, c0, r1, c1;
    s->changed = 1;
    grid_range(s->grid, &r0, &c0, &r1, &c1);
    if (sheet_calculate(s))
    {
        ctl_redraw(s->grid);
    }
    else
    {
        grid_redraw(s->grid, r0, c0, r1, COLS - 1);         /* a long text can reach into others */
    }
    sheet_changed(s);
}

int store(CONTROL *c, int row, int col, const char *text)
{
    SHEET *s = SHEET_OF(c->form);
    char b[LONGEST + 4];
    int open = 0, i;
    strcpy(b, text);
    if (*b == '=')                              /* brackets that were forgotten at the end */
    {
        for (i = 0; b[i]; i++)
        {
            open += b[i] == '(' ? 1 : b[i] == ')' ? -1 : 0;
        }
        while (open-- > 0 && i < LONGEST)
        {
            b[i++] = ')';
            b[i] = 0;
        }
        for (i = 0; b[i]; i++)                  /* names in capitals, but not texts */
        {
            if (b[i] == '"')
            {
                for (i++; b[i] && b[i] != '"'; i++)
                {
                }
                if (!b[i])
                {
                    break;
                }
            }
            b[i] = toupper(b[i]);
        }
    }
    undo_begin(s);
    change(s, row, col, b);
    done(s);
    return 1;
}

/* ---- the clipboard ---- as a table for others; with the formulas and formats for ourselves */

static struct
{
    char *text, *plain;                         /* lines with tabs: what was typed */
    FORMAT *f;
    int rows, cols, row, col, cut;
    SHEET *from;
    long size;
} own;

static char *lines(SHEET *s, int r0, int c0, int r1, int c1, long *size)
{
    long n = 1;
    char *b, *q;
    int r, c;
    for (r = r0; r <= r1; r++)
    {
        for (c = c0; c <= c1; c++)
        {
            CELL *k = cell_at(s, r, c);
            n += 2 + (k && k->text ? strlen(k->text) : 0);
        }
    }
    b = q = malloc(n);
    if (!b)
    {
        return NULL;
    }
    for (r = r0; r <= r1; r++)
    {
        for (c = c0; c <= c1; c++)
        {
            CELL *k = cell_at(s, r, c);
            if (k && k->text)
            {
                strcpy(q, k->text);
                q += strlen(q);
            }
            *q++ = c < c1 ? '\t' : '\n';
        }
    }
    *q = 0;
    *size = q - b;
    return b;
}

static void take(int cut)
{
    SHEET *s = sheet_top();
    int r0, c0, r1, c1, r, c, rows, cols;
    long size;
    char *b;
    if (!s || !grid_stop(s->grid, 1))
    {
        return;
    }
    grid_range(s->grid, &r0, &c0, &r1, &c1);
    sheet_end(s, &rows, &cols);
    if (r1 - r0 > 60 && r1 >= rows)             /* whole columns: not all the empty ones */
    {
        r1 = rows > r0 ? rows - 1 : r0;
    }
    if (c1 - c0 > 30 && c1 >= cols)
    {
        c1 = cols > c0 ? cols - 1 : c0;
    }
    clip_clear();
    b = csv_make(s, r0, c0, r1, c1, ',', &size);
    if (b)
    {
        clip_put("CSV", b, size);
        free(b);
    }
    b = csv_make(s, r0, c0, r1, c1, '\t', &size);
    free(own.text);
    free(own.plain);
    free(own.f);
    own.plain = b;
    own.size = size;
    if (b)
    {
        clip_put("TXT", b, size);
    }
    own.text = lines(s, r0, c0, r1, c1, &size);
    own.rows = r1 - r0 + 1;
    own.cols = c1 - c0 + 1;
    own.row = r0;
    own.col = c0;
    own.cut = cut;
    own.from = s;
    own.f = calloc((long)own.rows * own.cols, sizeof(FORMAT));
    for (r = 0; own.f && r < own.rows; r++)
    {
        for (c = 0; c < own.cols; c++)
        {
            CELL *k = cell_at(s, r0 + r, c0 + c);
            if (k)
            {
                own.f[(long)r * own.cols + c] = k->f;
            }
        }
    }
    if (cut)
    {
        undo_begin(s);
        for (r = r0; r <= r1; r++)
        {
            for (c = c0; c <= c1; c++)
            {
                if (cell_at(s, r, c))
                {
                    change(s, r, c, "");
                }
            }
        }
        done(s);
    }
}

void m_cut(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    take(1);
}

void m_copy(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    take(0);
}

/* t is changed. separator 0: found out */
void paste_text(SHEET *s, int row, int col, char *t, int separator)
{
    char b[LONGEST + 4];
    int r = row, c = col, n, quoted, most = col;
    if (!separator)
    {
        n = strcspn(t, "\r\n");
        separator = memchr(t, '\t', n) ? '\t' : memchr(t, ';', n) ? ';' : ',';
    }
    while (*t && r < ROWS)
    {
        n = 0;
        quoted = *t == '"' && separator != '\t';
        t += quoted;
        while (*t && (quoted || (*t != separator && *t != '\n' && *t != '\r')))
        {
            if (quoted && *t == '"')
            {
                t++;
                if (*t != '"')
                {
                    quoted = 0;
                    continue;
                }
            }
            if (n < LONGEST - 1)
            {
                b[n++] = *t == '\n' || *t == '\r' || *t == '\t' ? ' ' : *t;
            }
            t++;
        }
        b[n] = 0;
        if (c < COLS && (n || cell_at(s, r, c)))
        {
            change(s, r, c, b);
        }
        most = c > most ? c : most;
        if (*t == separator)
        {
            t++;
            c++;
            continue;
        }
        t += *t == '\r';
        t += *t == '\n';
        r++;
        c = col;
    }
    grid_select(s->grid, row, col, r > row ? r - 1 : row, most < COLS ? most : COLS - 1);
}

void m_paste(FORM *f, CONTROL *c)
{
    SHEET *s = sheet_top();
    int r0, c0, r1, c1, r, k, i, j, down, across;
    char *t, *q, b[LONGEST + 20];
    long size;
    (void)f;
    (void)c;
    if (!s)
    {
        return;
    }
    if (grid_typed(s->grid))                    /* into the text that is typed */
    {
        return;
    }
    t = clip_get("TXT", &size);
    grid_range(s->grid, &r0, &c0, &r1, &c1);
    undo_begin(s);
    if (own.text && (!t || (own.plain && !strcmp(t, own.plain))))           /* it is still ours: with formulas */
    {
        down = (r1 - r0 + 1) / own.rows;
        across = (c1 - c0 + 1) / own.cols;
        down = down < 1 ? 1 : down;
        across = across < 1 ? 1 : across;
        graf_mouse(BUSYBEE, NULL);
        for (i = 0; i < down; i++)
        {
            for (j = 0; j < across; j++)
            {
                q = own.text;
                for (r = 0; r < own.rows; r++)
                {
                    for (k = 0; k < own.cols; k++)
                    {
                        int n = strcspn(q, "\t\n"), row = r0 + i * own.rows + r, col = c0 + j * own.cols + k;
                        if (row < ROWS && col < COLS)
                        {
                            sprintf(b, "%.*s", n, q);
                            if (*b == '=' && !own.cut)
                            {
                                char m[LONGEST + 20];
                                formula_moved(b, m, row - own.row - r, col - own.col - k);
                                strcpy(b, m);
                            }
                            if (*b || cell_at(s, row, col))
                            {
                                change(s, row, col, b);
                            }
                            if (own.f)
                            {
                                FORMAT *w = &own.f[(long)r * own.cols + k];
                                CELL *there = cell_at(s, row, col);
                                static const FORMAT none;
                                if (memcmp(w, there ? &there->f : &none, sizeof *w))
                                {
                                    change_format(s, row, col, w);
                                }
                            }
                        }
                        q += n + 1;
                    }
                }
            }
        }
        graf_mouse(ARROW, NULL);
        grid_select(s->grid, r0, c0, r0 + down * own.rows - 1, c0 + across * own.cols - 1);
    }
    else if (clip_has("CSV") && (q = clip_get("CSV", &size)) != NULL)
    {
        paste_text(s, r0, c0, q, 0);
        free(q);
    }
    else if (t)
    {
        paste_text(s, r0, c0, t, 0);
    }
    free(t);
    done(s);
}

/* one from FContact, in the cells below each other */
void m_address(FORM *f, CONTROL *c)
{
    SHEET *s = sheet_top();
    int r0, c0, r1, c1;
    char *t;
    (void)f;
    (void)c;
    if (!s || grid_typed(s->grid) || (t = contact_address()) == NULL)
    {
        return;
    }
    grid_range(s->grid, &r0, &c0, &r1, &c1);
    undo_begin(s);
    paste_text(s, r0, c0, t, '\t');
    free(t);
    done(s);
}

/* ---- filling, rows and columns, sorting ---- */

void m_clear(FORM *f, CONTROL *c)
{
    SHEET *s = sheet_top();
    int r0, c0, r1, c1, r, k;
    (void)f;
    (void)c;
    if (!s || grid_typed(s->grid))
    {
        return;
    }
    grid_range(s->grid, &r0, &c0, &r1, &c1);
    undo_begin(s);
    for (r = r0; r <= r1; r++)
    {
        for (k = c0; k <= c1 && k < s->row[r].n; k++)
        {
            if (cell_at(s, r, k))
            {
                change(s, r, k, "");
            }
        }
    }
    done(s);
}

static void fill(int right)
{
    SHEET *s = sheet_top();
    int r0, c0, r1, c1, r, k;
    char b[LONGEST + 20];
    if (!s || !grid_stop(s->grid, 1))
    {
        return;
    }
    grid_range(s->grid, &r0, &c0, &r1, &c1);
    if ((right ? c0 == c1 : r0 == r1))
    {
        app_say(right ? "Choose the cells to fill, with the first one at the left." : "Choose the cells to fill, with the first one at the top.");
        return;
    }
    undo_begin(s);
    for (r = r0 + !right; r <= r1; r++)
    {
        for (k = c0 + (right != 0); k <= c1; k++)
        {
            CELL *from = cell_at(s, right ? r : r0, right ? c0 : k), *to = cell_at(s, r, k);
            static const FORMAT none;
            const char *t = from && from->text ? from->text : "";
            if (*t == '=')
            {
                formula_moved(t, b, right ? 0 : r - r0, right ? k - c0 : 0);
                t = b;
            }
            if (*t || to)
            {
                change(s, r, k, t);
            }
            to = cell_at(s, r, k);
            if (memcmp(from ? &from->f : &none, to ? &to->f : &none, sizeof none))
            {
                change_format(s, r, k, from ? &from->f : &none);
            }
        }
    }
    done(s);
    ctl_redraw(s->grid);
}

void m_fill_down(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    fill(0);
}

void m_fill_right(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    fill(1);
}

static void in_out(int rows, int in)
{
    SHEET *s = sheet_top();
    int r0, c0, r1, c1, at, n, r, k, most = rows ? ROWS : COLS;
    if (!s || !grid_stop(s->grid, 1))
    {
        return;
    }
    grid_range(s->grid, &r0, &c0, &r1, &c1);
    at = rows ? r0 : c0;
    n = rows ? r1 - r0 + 1 : c1 - c0 + 1;
    if (n >= most)
    {
        app_say("Those are all. Choose some rows or columns.");
        return;
    }
    undo_begin(s);
    /* what falls off at the end, or is taken out, can come back; so can the formulas that pointed there */
    for (r = 0; r < ROWS; r++)
    {
        for (k = 0; k < s->row[r].n; k++)
        {
            CELL *c = s->row[r].cell[k];
            int where = rows ? r : k;
            if (c && c->text && ((in ? where >= most - n : where >= at && where < at + n) || (c->formula && !in)))
            {
                undo_cell(s, r, k);
            }
        }
    }
    note(s, &s->undo, s->group, rows ? in ? 'R' : 'r' : in ? 'C' : 'c', at, n);
    shift(s, at, in ? n : -n, rows);
    done(s);
    ctl_redraw(s->grid);
}

void m_insert_rows(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    in_out(1, 1);
}

void m_insert_cols(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    in_out(0, 1);
}

void m_delete_rows(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    in_out(1, 0);
}

void m_delete_cols(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    in_out(0, 0);
}

/* the chosen rows by the column of the cursor. Empty ones go to the end */
static SHEET *ss;
static int by, down_;

static int order(const void *a, const void *b)
{
    CELL *x = cell_at(ss, *(const short *)a, by), *y = cell_at(ss, *(const short *)b, by);
    int k = x ? x->kind : V_NONE, n = y ? y->kind : V_NONE, d;
    char p[LONGEST + 20], q[LONGEST + 20];
    if (k == V_NONE || n == V_NONE)
    {
        d = (k == V_NONE) - (n == V_NONE);
        return d ? d : *(const short *)a - *(const short *)b;
    }
    if (k == V_NUMBER && n == V_NUMBER)
    {
        d = x->value < y->value ? -1 : x->value > y->value;
    }
    else if (k != n)
    {
        d = k == V_NUMBER ? -1 : 1;
    }
    else
    {
        cell_show(x, p);
        cell_show(y, q);
        d = stricmp(p, q);
    }
    d = down_ ? -d : d;
    return d ? d : *(const short *)a - *(const short *)b;
}

static void sort(int down)
{
    SHEET *s = sheet_top();
    int r0, c0, r1, c1, r, k, rows, cols, row, col, n;
    short *v;
    char **t, b[LONGEST + 20];
    FORMAT *w;
    if (!s || !grid_stop(s->grid, 1))
    {
        return;
    }
    grid_range(s->grid, &r0, &c0, &r1, &c1);
    grid_where(s->grid, &row, &col);
    sheet_end(s, &rows, &cols);
    r1 = r1 >= rows ? rows - 1 : r1;
    c1 = c1 >= cols ? cols - 1 : c1;
    n = r1 - r0 + 1;
    if (n < 2)
    {
        app_say("Choose the rows to sort, and begin in the column that they are sorted by.");
        return;
    }
    v = malloc(n * sizeof *v);
    t = calloc(n, sizeof *t);
    w = calloc(n, sizeof *w);
    if (v && t && w)
    {
        for (r = 0; r < n; r++)
        {
            v[r] = r0 + r;
        }
        ss = s;
        by = col;
        down_ = down;
        qsort(v, n, sizeof *v, order);
        undo_begin(s);
        for (k = c0; k <= c1; k++)
        {
            for (r = 0; r < n; r++)
            {
                CELL *c = cell_at(s, v[r], k);
                t[r] = NULL;
                memset(&w[r], 0, sizeof *w);
                if (c)
                {
                    w[r] = c->f;
                    if (c->formula)
                    {
                        formula_moved(c->text, b, r0 + r - v[r], 0);
                        t[r] = strdup(b);
                    }
                    else if (c->text)
                    {
                        t[r] = strdup(c->text);
                    }
                }
            }
            for (r = 0; r < n; r++)
            {
                CELL *c = cell_at(s, r0 + r, k);
                if (c || t[r])
                {
                    change(s, r0 + r, k, t[r] ? t[r] : "");
                    if (!c || memcmp(&c->f, &w[r], sizeof *w))
                    {
                        change_format(s, r0 + r, k, &w[r]);
                    }
                }
                free(t[r]);
            }
        }
        done(s);
        ctl_redraw(s->grid);
    }
    free(v);
    free(t);
    free(w);
}

void m_sort_up(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    sort(0);
}

void m_sort_down(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    sort(1);
}

/* a sum of money is money */
static void like(SHEET *s, int row, int col, int row0, int col0)
{
    CELL *to = cell_at(s, row, col), *from = cell_at(s, row0, col0);
    FORMAT f;
    if (to && from && to->f.kind == F_GENERAL && from->f.kind != F_GENERAL)
    {
        f = to->f;
        f.kind = from->f.kind;
        f.places = from->f.places;
        change_format(s, row, col, &f);
    }
}

/* the numbers above, or else to the left, or those that are chosen */
void m_sum(FORM *f, CONTROL *c)
{
    SHEET *s = sheet_top();
    int r0, c0, r1, c1, r, k;
    char b[40], a[12], e[12];
    CELL *q;
    (void)f;
    (void)c;
    if (!s || !grid_stop(s->grid, 1))
    {
        return;
    }
    grid_range(s->grid, &r0, &c0, &r1, &c1);
    undo_begin(s);
    if (r1 > r0)                                /* a sum below each column */
    {
        if (r1 + 1 >= ROWS)
        {
            return;
        }
        q = cell_at(s, r1, c0);
        if (!q || !q->text)
        {
            r1--;                               /* the empty line is for it */
        }
        for (k = c0; k <= c1; k++)
        {
            sprintf(b, "=SUM(%s:%s)", cell_name(r0, k, a), cell_name(r1, k, e));
            change(s, r1 + 1, k, b);
            like(s, r1 + 1, k, r1, k);
        }
        grid_select(s->grid, r1 + 1, c0, r1 + 1, c1);
    }
    else
    {
        for (k = c0; k <= c1; k++)
        {
            int from = k;
            for (r = r0; r > 0 && (q = cell_at(s, r - 1, k)) != NULL && q->kind == V_NUMBER; r--)
            {
            }
            if (r < r0)
            {
                sprintf(b, "=SUM(%s:%s)", cell_name(r, k, a), cell_name(r0 - 1, k, e));
            }
            else
            {
                while (from > 0 && (q = cell_at(s, r0, from - 1)) != NULL && q->kind == V_NUMBER)
                {
                    from--;
                }
                if (from == k && c0 == c1)
                {
                    grid_edit(s->grid, "=SUM(");
                    return;
                }
                if (from == k)
                {
                    continue;
                }
                sprintf(b, "=SUM(%s:%s)", cell_name(r0, from, a), cell_name(r0, k - 1, e));
            }
            change(s, r0, k, b);
            like(s, r0, k, r < r0 ? r0 - 1 : r0, r < r0 ? k : k - 1);
        }
    }
    done(s);
}
