/* The cells: what was typed, what it is worth, and how it looks.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "FSHEET.H"

char money[4] = "\234";                         /* a pound */

/* ---- where they are ---- */

CELL *cell_at(SHEET *s, int row, int col)
{
    return row >= 0 && row < ROWS && col >= 0 && col < s->row[row].n ? s->row[row].cell[col] : NULL;
}

CELL *cell_make(SHEET *s, int row, int col)
{
    ROW *r = &s->row[row];
    CELL *c = cell_at(s, row, col), **p;
    int n;
    if (c)
    {
        return c;
    }
    if (col >= r->n)
    {
        n = (col + 8) & ~7;
        p = realloc(r->cell, n * sizeof *p);
        if (!p)
        {
            return NULL;
        }
        memset(p + r->n, 0, (n - r->n) * sizeof *p);
        r->cell = p;
        r->n = n;
    }
    return r->cell[col] = calloc(1, sizeof(CELL));
}

static void cell_free(CELL *c)
{
    if (c)
    {
        free(c->text);
        free(c->shown);
        free(c);
    }
}

static void row_free(ROW *r)
{
    int i;
    for (i = 0; i < r->n; i++)
    {
        cell_free(r->cell[i]);
    }
    free(r->cell);
    r->cell = NULL;
    r->n = 0;
}

void sheet_empty(SHEET *s)
{
    int i;
    for (i = 0; i < ROWS; i++)
    {
        row_free(&s->row[i]);
    }
    undo_free(&s->undo);
    undo_free(&s->redo);
}

void sheet_end(SHEET *s, int *rows, int *cols)
{
    int i, k;
    *rows = *cols = 0;
    for (i = 0; i < ROWS; i++)
    {
        for (k = 0; k < s->row[i].n; k++)
        {
            if (s->row[i].cell[k] && s->row[i].cell[k]->text)
            {
                *rows = i + 1;
                *cols = k >= *cols ? k + 1 : *cols;
            }
        }
    }
}

/* ---- names ---- */

char *cell_name(int row, int col, char *b)
{
    if (col >= 26)
    {
        sprintf(b, "%c%c%d", 'A' + col / 26 - 1, 'A' + col % 26, row + 1);
    }
    else
    {
        sprintf(b, "%c%d", 'A' + col, row + 1);
    }
    return b;
}

const char *cell_ref(const char *s, int *row, int *col, int *fixed)
{
    int c = 0, r = 0, n;
    *fixed = 0;
    if (*s == '$')
    {
        *fixed = 1;
        s++;
    }
    for (n = 0; isalpha(*s) && n < 3; n++, s++)
    {
        c = c * 26 + toupper(*s) - 'A' + 1;
    }
    if (!n || n > 2)
    {
        return NULL;
    }
    if (*s == '$')
    {
        *fixed |= 2;
        s++;
    }
    for (n = 0; isdigit(*s) && n < 5; n++, s++)
    {
        r = r * 10 + *s - '0';
    }
    if (!n || !r || isalnum(*s) || *s == '(' || *s == '_')
    {
        return NULL;
    }
    *row = r - 1;
    *col = c - 1;
    return s;
}

/* ---- what is typed ---- */

/* a number with all that may be around it: 1,234.50  12%  £5  -3e4. How: the format that it suggests */
static int number(const char *s, double *v, FORMAT *how)
{
    char b[40], *e;
    int n = 0, minus = 0, comma = 0, paid = 0;
    const char *p = s;
    *how = *how;
    while (*p == ' ')
    {
        p++;
    }
    if (*p == '-')
    {
        minus = 1;
        p++;
    }
    if (*money && !strncmp(p, money, strlen(money)))
    {
        paid = 1;
        p += strlen(money);
    }
    if (!isdigit(*p) && !(*p == '.' && isdigit(p[1])))
    {
        return 0;
    }
    for (; *p && n < 38; p++)
    {
        if (*p == ',' && isdigit(p[1]) && isdigit(p[2]) && isdigit(p[3]) && !isdigit(p[4]))
        {
            comma = 1;
            continue;
        }
        if (!isdigit(*p) && *p != '.' && !(toupper(*p) == 'E' && (isdigit(p[1]) || ((p[1] == '-' || p[1] == '+') && isdigit(p[2])))) && !((*p == '-' || *p == '+') && toupper(p[-1]) == 'E'))
        {
            break;
        }
        b[n++] = *p;
    }
    b[n] = 0;
    *v = strtod(b, &e);
    if (*e)
    {
        return 0;
    }
    if (minus)
    {
        *v = -*v;
    }
    while (*p == ' ')
    {
        p++;
    }
    if (*p == '%')
    {
        *v /= 100;
        p++;
        if (how->kind == F_GENERAL)
        {
            how->kind = F_PERCENT;
            e = strchr(b, '.');
            how->places = e ? strlen(e + 1) : 0;
        }
    }
    else if ((paid || comma) && how->kind == F_GENERAL)
    {
        how->kind = paid ? F_MONEY : F_COMMAS;
        how->places = strchr(b, '.') || paid ? 2 : 0;
    }
    while (*p == ' ')
    {
        p++;
    }
    return !*p;
}

void cell_enter(SHEET *s, int row, int col, const char *t)
{
    CELL *c = *t ? cell_make(s, row, col) : cell_at(s, row, col);
    long day;
    if (!c)
    {
        return;
    }
    free(c->text);
    free(c->shown);
    c->text = c->shown = NULL;
    c->kind = V_NONE;
    c->formula = 0;
    c->pass = 0;
    if (!*t)
    {
        return;
    }
    c->text = strdup(t);
    if (!c->text)
    {
        return;
    }
    if (*t == '=' && t[1])
    {
        c->formula = 1;
    }
    else if (*t != '\'' && number(t, &c->value, &c->f))
    {
        c->kind = V_NUMBER;
    }
    else if (*t != '\'' && isdigit(*t) && strlen(t) < 12 && (day = date_parse(t)) != DATE_NONE)
    {
        c->kind = V_NUMBER;
        c->value = day;
        if (c->f.kind == F_GENERAL)
        {
            c->f.kind = F_DATE;
        }
    }
    else
    {
        c->kind = V_TEXT;
    }
}

/* ---- how it looks ---- */

static void commas(char *b)
{
    int n = strcspn(b, "."), i;
    for (i = n - 3; i > (*b == '-'); i -= 3)
    {
        memmove(b + i + 1, b + i, strlen(b + i) + 1);
        b[i] = ',';
    }
}

void cell_show(const CELL *c, char *b)
{
    double v = c->value;
    int places = c->f.places;
    char t[80];
    *b = 0;
    if (c->kind == V_TEXT || c->kind == V_ERROR)
    {
        sprintf(b, "%.250s", c->formula ? c->shown ? c->shown : "" : *c->text == '\'' ? c->text + 1 : c->text);
        return;
    }
    if (c->kind != V_NUMBER)
    {
        return;
    }
    if (c->f.kind != F_GENERAL && c->f.kind != F_DATE && fabs(v) >= 1e15)
    {
        sprintf(b, "%.8g", v);
        return;
    }
    switch (c->f.kind)
    {
        case F_DATE:
            if (fabs(v) < 700000)
            {
                date_format((long)floor(v), "%y-%m-%D", b, 40);
            }
            else
            {
                sprintf(b, "%.10g", v);
            }
            break;
        case F_PERCENT:
            sprintf(b, "%.*f%%", places, v * 100);
            break;
        case F_MONEY:
            sprintf(t, "%.*f", places, fabs(v));
            commas(t);
            sprintf(b, "%s%s%s", v < 0 ? "-" : "", money, t);
            break;
        case F_FIXED:
        case F_COMMAS:
            sprintf(b, "%.*f", places, v);
            if (c->f.kind == F_COMMAS)
            {
                commas(b);
            }
            break;
        default:
            sprintf(b, "%.10g", v);
    }
}

/* ---- calculating ---- */

int sheet_calculate(SHEET *s)
{
    int i, k, news = 0, again = 1, rounds = 0;
    char was[LONGEST + 10];
    double v;
    int kind;
    while (again && rounds++ < 40)
    {
        again = 0;
        pass++;
        if (pass > 30000)
        {
            pass = 1;
        }
        for (i = 0; i < ROWS; i++)
        {
            for (k = 0; k < s->row[i].n; k++)
            {
                CELL *c = s->row[i].cell[k];
                if (!c || !c->formula || c->pass == pass)
                {
                    continue;
                }
                kind = c->kind;
                v = c->value;
                sprintf(was, "%.250s", c->shown ? c->shown : "");
                deep = 0;
                cell_value(s, i, k);
                if (c->kind != kind || (kind == V_NUMBER ? c->value != v : strcmp(was, c->shown ? c->shown : "") != 0))
                {
                    news = 1;
                }
                if (deep < 0)                   /* a long chain: in pieces */
                {
                    again = 1;
                }
            }
        }
    }
    return news;
}

/* ---- rows and columns come and go ---- */

void shift(SHEET *s, int at, int n, int rows)
{
    int i, k;
    char b[LONGEST * 2];
    if (rows && n > 0)
    {
        for (i = ROWS - n; i < ROWS; i++)
        {
            row_free(&s->row[i]);
        }
        memmove(s->row + at + n, s->row + at, (ROWS - at - n) * sizeof(ROW));
        memset(s->row + at, 0, n * sizeof(ROW));
    }
    else if (rows)
    {
        for (i = at; i < at - n; i++)
        {
            row_free(&s->row[i]);
        }
        memmove(s->row + at, s->row + at - n, (ROWS - at + n) * sizeof(ROW));
        memset(s->row + ROWS + n, 0, -n * sizeof(ROW));
    }
    else
    {
        for (i = 0; i < ROWS; i++)
        {
            ROW *r = &s->row[i];
            if (r->n <= at)
            {
                continue;
            }
            if (n > 0)
            {
                for (k = r->n - 1; k >= at; k--)
                {
                    CELL *c = r->cell[k];
                    r->cell[k] = NULL;
                    if (c && k + n < COLS)
                    {
                        if (k + n >= r->n)
                        {
                            CELL *t = cell_make(s, i, k + n);
                            cell_free(t);
                        }
                        r->cell[k + n] = c;
                    }
                    else
                    {
                        cell_free(c);
                    }
                }
            }
            else
            {
                for (k = at; k < r->n; k++)
                {
                    if (k < at - n)
                    {
                        cell_free(r->cell[k]);
                    }
                    r->cell[k] = k - n < r->n ? r->cell[k - n] : NULL;
                    if (k - n < r->n)
                    {
                        r->cell[k - n] = NULL;
                    }
                }
            }
        }
    }
    for (i = 0; i < ROWS; i++)
    {
        for (k = 0; k < s->row[i].n; k++)
        {
            CELL *c = s->row[i].cell[k];
            if (c && c->formula && formula_shifted(c->text, b, at, n, rows))
            {
                free(c->text);
                c->text = strdup(b);
            }
        }
    }
}
