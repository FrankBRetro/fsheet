/* Formulas: what is behind the = is read and calculated in one go.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "FSHEET.H"

int pass, deep;                                 /* deep: how many cells wait for each other; -1: too many, once more later */
#define DEEPEST 12

static SHEET *sh;
static const char *p;                           /* where we are */
static int here_row, here_col;
static char heap[6000], *top;                   /* texts in between */

static VALUE expression(void);

/* ---- values ---- */

static VALUE num(double n)
{
    VALUE v;
    v.type = V_NUMBER;
    v.n = n;
    v.s = "";
    return v;
}

static VALUE fail(const char *why)
{
    VALUE v;
    v.type = V_ERROR;
    v.n = 0;
    v.s = why;
    return v;
}

static VALUE txt(const char *s, int n)
{
    VALUE v;
    n = n > LONGEST ? LONGEST : n;
    if (!top)
    {
        top = heap;
    }
    if (top + n + 1 > heap + sizeof heap)
    {
        return fail("#LONG!");
    }
    memmove(top, s, n);
    top[n] = 0;
    v.type = V_TEXT;
    v.n = 0;
    v.s = top;
    top += n + 1;
    return v;
}

static int is_error(VALUE v)
{
    return v.type == V_ERROR;
}

static VALUE to_number(VALUE v)
{
    char *e;
    double n;
    if (v.type == V_TEXT)
    {
        n = strtod(v.s, &e);
        while (*e == ' ')
        {
            e++;
        }
        return *e || !*v.s ? fail("#VALUE!") : num(n);
    }
    if (v.type == V_NONE)
    {
        v.type = V_NUMBER;
        v.n = 0;
    }
    return v;
}

static VALUE to_text(VALUE v)
{
    char b[40];
    if (v.type == V_NUMBER)
    {
        sprintf(b, "%.10g", v.n);
        return txt(b, strlen(b));
    }
    if (v.type == V_NONE)
    {
        return txt("", 0);
    }
    return v;
}

VALUE cell_value(SHEET *s, int row, int col)
{
    CELL *c = cell_at(s, row, col);
    VALUE v;
    v.type = V_NONE;
    v.n = 0;
    v.s = "";
    if (!c || !c->text)
    {
        return v;
    }
    if (c->formula && c->pass != pass)
    {
        const char *keep = p;
        SHEET *keep_sheet = sh;
        int r = here_row, k = here_col;
        char *was = top;
        if (c->busy)
        {
            return fail("#CIRCLE!");
        }
        if (deep < 0 || deep >= DEEPEST)
        {
            deep = -1;                          /* the caller's result does not count */
            v.type = c->kind;
            v.n = c->value;
            v.s = c->shown ? c->shown : "";
            return v;
        }
        c->busy = 1;
        deep++;
        v = formula_value(s, c->text + 1, row, col);
        c->busy = 0;
        p = keep;
        sh = keep_sheet;
        here_row = r;
        here_col = k;
        if (deep >= 0)
        {
            deep--;
            c->pass = pass;
        }
        free(c->shown);
        c->shown = v.type == V_TEXT || v.type == V_ERROR ? strdup(v.s) : NULL;
        c->kind = v.type == V_NONE ? V_NUMBER : v.type;
        c->value = v.n;
        top = was;
    }
    v.type = c->kind;
    v.n = c->value;
    v.s = c->formula ? c->shown ? c->shown : "" : *c->text == '\'' ? c->text + 1 : c->text;
    return v;
}

/* ---- functions ---- */

typedef struct ARG                              /* a range, or a value */
{
    int range, r0, c0, r1, c1;
    VALUE v;
} ARG;
#define ARGS 12

static void spaces(void)
{
    while (*p == ' ')
    {
        p++;
    }
}

static ARG argument(void)
{
    ARG a;
    const char *q, *e;
    int f, t;
    memset(&a, 0, sizeof a);
    spaces();
    if ((q = cell_ref(p, &a.r0, &a.c0, &f)) != NULL && *q == ':' && (e = cell_ref(q + 1, &a.r1, &a.c1, &f)) != NULL)
    {
        while (*e == ' ')
        {
            e++;
        }
        if (*e == ',' || *e == ';' || *e == ')')
        {
            p = e;
            a.range = 1;
            if (a.r0 > a.r1)
            {
                t = a.r0;
                a.r0 = a.r1;
                a.r1 = t;
            }
            if (a.c0 > a.c1)
            {
                t = a.c0;
                a.c0 = a.c1;
                a.c1 = t;
            }
            return a;
        }
    }
    a.v = expression();
    return a;
}

/* one value after another, from ranges too: start with *k = 0, *at = 0 */
static int each(ARG *a, int n, int *k, long *at, VALUE *v)
{
    while (*k < n)
    {
        ARG *q = &a[*k];
        int w = q->c1 - q->c0 + 1;
        if (!q->range)
        {
            ++*k;
            *v = q->v;
            return 1;
        }
        if (*at < (long)w * (q->r1 - q->r0 + 1))
        {
            int row = q->r0 + *at / w, col = q->c0 + *at % w;
            ++*at;
            if (row >= ROWS || !sh->row[row].n)
            {
                *at += w - 1 - (*at - 1) % w;   /* an empty row */
                continue;
            }
            *v = cell_value(sh, row, col);
            return 2;
        }
        ++*k;
        *at = 0;
    }
    return 0;
}

/* does it match ">5", "<>x", "tea*"? */
static int matches(VALUE v, VALUE want)
{
    const char *s = want.s;
    int op = 0;
    double n, d;
    char *e;
    VALUE t;
    if (want.type == V_NUMBER)
    {
        return v.type == V_NUMBER && v.n == want.n;
    }
    if (*s == '<' || *s == '>' || *s == '=')
    {
        op = *s++;
        if (*s == '=')
        {
            op = op == '<' ? 'l' : 'g';
            s++;
        }
        else if (op == '<' && *s == '>')
        {
            op = '!';
            s++;
        }
    }
    n = strtod(s, &e);
    if (!*e && *s)
    {
        if (v.type != V_NUMBER)
        {
            return op == '!';
        }
        d = v.n - n;
        return op == '<' ? d < 0 : op == '>' ? d > 0 : op == 'l' ? d <= 0 : op == 'g' ? d >= 0 : op == '!' ? d != 0 : d == 0;
    }
    t = to_text(v);
    n = strcspn(s, "*");
    d = s[(int)n] ? strnicmp(t.s, s, (int)n) : stricmp(t.s, s);
    return op == '!' ? d != 0 : d == 0;
}

static VALUE same_as(ARG *a, int row, int col)          /* a cell of a range, by its place in it */
{
    return cell_value(sh, a->r0 + row, a->c0 + col);
}

static int compare(VALUE a, VALUE b)
{
    if (a.type == V_TEXT || b.type == V_TEXT)
    {
        a = to_text(a);
        b = to_text(b);
        return stricmp(a.s, b.s);
    }
    return a.n < b.n ? -1 : a.n > b.n;
}

static int is(const char *name, const char *want)
{
    return !strcmp(name, want);
}

static VALUE function(const char *name)
{
    static const char *const maths[] = { "ABS", "INT", "SQRT", "EXP", "LN", "LOG", "SIN", "COS", "TAN", "ATAN", "SIGN", NULL };
    ARG a[ARGS];
    VALUE v;
    int n = 0, k = 0, i, from, count = 0;
    long at = 0;
    double sum = 0, x, y;
    char b[LONGEST + 10];
    spaces();
    if (is(name, "IF"))                         /* only one of the two is calculated... but both are read */
    {
        VALUE yes, no;
        v = expression();
        if (!is_error(v) && v.type == V_TEXT)
        {
            v = to_number(v);
        }
        spaces();
        yes = num(1);
        no = num(0);
        if (*p == ',' || *p == ';')
        {
            p++;
            yes = expression();
            spaces();
            if (*p == ',' || *p == ';')
            {
                p++;
                no = expression();
                spaces();
            }
        }
        if (*p != ')')
        {
            return fail("#FORMULA!");
        }
        p++;
        return is_error(v) ? v : v.n != 0 ? yes : no;
    }
    while (*p != ')')
    {
        if (n == ARGS)
        {
            return fail("#LONG!");
        }
        a[n++] = argument();
        spaces();
        if (*p == ',' || *p == ';')
        {
            p++;
        }
        else if (*p != ')')
        {
            return fail("#FORMULA!");
        }
    }
    p++;
    if (is(name, "PI"))
    {
        return num(3.14159265358979324);
    }
    if (is(name, "TODAY"))
    {
        return num(date_today());
    }
    if (is(name, "NOW"))
    {
        return num(date_today() + time_now() / 86400.0);
    }
    if (is(name, "ROW") || is(name, "COLUMN"))
    {
        return num(*name == 'R' ? here_row + 1 : here_col + 1);
    }
    if (!n)
    {
        return fail("#FORMULA!");
    }
    if (is(name, "SUM") || is(name, "AVERAGE") || is(name, "MIN") || is(name, "MAX") || is(name, "COUNT") || is(name, "COUNTA") || is(name, "PRODUCT") || is(name, "STDEV") || is(name, "AND") || is(name, "OR"))
    {
        int all = is(name, "COUNTA");
        x = y = is(name, "PRODUCT") || is(name, "AND");
        while ((from = each(a, n, &k, &at, &v)) != 0)
        {
            if (is_error(v) && !all)
            {
                return v;
            }
            if (all)
            {
                count += v.type != V_NONE;
                continue;
            }
            if (v.type != V_NUMBER)
            {
                if (from == 2 || v.type == V_NONE)
                {
                    continue;
                }
                v = to_number(v);
                if (is_error(v))
                {
                    return v;
                }
            }
            count++;
            sum += v.n;
            if (is(name, "MIN"))
            {
                x = count == 1 || v.n < x ? v.n : x;
            }
            else if (is(name, "MAX"))
            {
                x = count == 1 || v.n > x ? v.n : x;
            }
            else if (is(name, "PRODUCT"))
            {
                x *= v.n;
            }
            else if (is(name, "STDEV"))
            {
                y += v.n * v.n;
            }
            else if (is(name, "AND"))
            {
                x = x != 0 && v.n != 0;
            }
            else if (is(name, "OR"))
            {
                x = x != 0 || v.n != 0;
            }
        }
        if (is(name, "STDEV"))
        {
            return count < 2 ? fail("#DIV/0!") : num(sqrt(fabs(y - sum * sum / count) / (count - 1)));
        }
        return is(name, "SUM") ? num(sum) : is(name, "AVERAGE") ? count ? num(sum / count) : fail("#DIV/0!") : is(name, "COUNT") || all ? num(count) : num(x);
    }
    if (is(name, "SUMIF") || is(name, "COUNTIF"))
    {
        ARG *q = is(name, "SUMIF") && n > 2 ? &a[2] : &a[0];
        if (n < 2 || !a[0].range || a[1].range)
        {
            return fail("#FORMULA!");
        }
        for (i = 0; i <= a[0].r1 - a[0].r0; i++)
        {
            for (k = 0; k <= a[0].c1 - a[0].c0; k++)
            {
                v = same_as(&a[0], i, k);
                if (v.type != V_NONE && matches(v, a[1].v))
                {
                    v = same_as(q, i, k);
                    sum += v.type == V_NUMBER ? v.n : 0;
                    count++;
                }
            }
        }
        return num(*name == 'S' ? sum : count);
    }
    if (is(name, "VLOOKUP"))                    /* what, range, column, 0: only the same */
    {
        int near = 1, found = -1;
        if (n < 3 || !a[1].range)
        {
            return fail("#FORMULA!");
        }
        if (n > 3)
        {
            near = to_number(a[3].v).n != 0;
        }
        for (i = 0; i <= a[1].r1 - a[1].r0; i++)
        {
            v = same_as(&a[1], i, 0);
            if (v.type == V_NONE)
            {
                continue;
            }
            k = compare(v, a[0].v);
            if (k == 0 && (v.type == a[0].v.type || !near))
            {
                found = i;
                break;
            }
            if (near && k < 0 && v.type == a[0].v.type)
            {
                found = i;
            }
        }
        k = (int)to_number(a[2].v).n - 1;
        return found < 0 ? fail("#N/A") : k < 0 || k > a[1].c1 - a[1].c0 ? fail("#REF!") : same_as(&a[1], found, k);
    }
    for (i = 0; i < n; i++)                     /* the others take single values */
    {
        if (a[i].range)
        {
            a[i].v = cell_value(sh, a[i].r0, a[i].c0);
        }
        if (is_error(a[i].v))
        {
            return is(name, "ISERROR") ? num(1) : is(name, "IFERROR") && n > 1 && !i ? a[1].v : a[i].v;
        }
    }
    if (is(name, "ISERROR"))
    {
        return num(0);
    }
    if (is(name, "IFERROR"))
    {
        return a[0].v;
    }
    if (is(name, "LEN"))
    {
        return num(strlen(to_text(a[0].v).s));
    }
    if (is(name, "UPPER") || is(name, "LOWER") || is(name, "TRIM"))
    {
        char *q;
        v = to_text(a[0].v);
        sprintf(b, "%.250s", v.s);
        for (q = b; *q && *name != 'T'; q++)
        {
            *q = *name == 'U' ? toupper(*q) : tolower(*q);
        }
        if (*name == 'T')
        {
            char *o = b;
            for (q = b; *q; q++)
            {
                if (*q != ' ' || (o > b && o[-1] != ' '))
                {
                    *o++ = *q;
                }
            }
            while (o > b && o[-1] == ' ')
            {
                o--;
            }
            *o = 0;
        }
        return txt(b, strlen(b));
    }
    if (is(name, "LEFT") || is(name, "RIGHT") || is(name, "MID"))
    {
        int len, begin = 0, many = 1;
        v = to_text(a[0].v);
        len = strlen(v.s);
        if (*name == 'M')
        {
            if (n < 3)
            {
                return fail("#FORMULA!");
            }
            begin = to_number(a[1].v).n - 1;
            many = to_number(a[2].v).n;
        }
        else if (n > 1)
        {
            many = to_number(a[1].v).n;
        }
        many = many < 0 ? 0 : many > len ? len : many;
        begin = *name == 'R' ? len - many : begin < 0 ? 0 : begin > len ? len : begin;
        many = many > len - begin ? len - begin : many;
        return txt(v.s + begin, many);
    }
    if (is(name, "VALUE"))
    {
        return to_number(a[0].v);
    }
    if (is(name, "TEXT"))
    {
        sprintf(b, "%.*f", n > 1 ? (int)to_number(a[1].v).n & 15 : 0, to_number(a[0].v).n);
        return txt(b, strlen(b));
    }
    for (i = 0; i < n; i++)
    {
        a[i].v = to_number(a[i].v);
        if (is_error(a[i].v))
        {
            return a[i].v;
        }
    }
    x = a[0].v.n;
    y = n > 1 ? a[1].v.n : 0;
    for (i = 0; maths[i]; i++)
    {
        if (is(name, maths[i]))
        {
            if (i == 2 && x < 0 || (i == 4 || i == 5) && x <= 0)
            {
                return fail("#NUM!");
            }
            switch (i)
            {
                case 0: return num(fabs(x));
                case 1: return num(floor(x));
                case 2: return num(sqrt(x));
                case 3: return num(exp(x));
                case 4: return num(log(x));
                case 5: return num(log10(x));
                case 6: return num(sin(x));
                case 7: return num(cos(x));
                case 8: return num(tan(x));
                case 9: return num(atan(x));
                case 10: return num(x < 0 ? -1 : x > 0);
            }
        }
    }
    if (is(name, "NOT"))
    {
        return num(x == 0);
    }
    if (is(name, "ROUND"))
    {
        double f = pow(10, floor(y));
        return num((x < 0 ? -floor(-x * f + 0.5) : floor(x * f + 0.5)) / f);
    }
    if (is(name, "MOD"))
    {
        return y == 0 ? fail("#DIV/0!") : num(x - y * floor(x / y));
    }
    if (is(name, "POWER"))
    {
        return num(pow(x, y));
    }
    if (is(name, "PMT") && n > 2)               /* rate per month, months, the loan */
    {
        double months = y, loan = a[2].v.n;
        return months == 0 ? fail("#DIV/0!") : num(x == 0 ? -loan / months : -loan * x / (1 - pow(1 + x, -months)));
    }
    if (is(name, "DATE") && n > 2)
    {
        return num(date_make((int)x, (int)y, (int)a[2].v.n));
    }
    if (is(name, "YEAR") || is(name, "MONTH") || is(name, "DAY") || is(name, "WEEKDAY"))
    {
        int yy, mm, dd;
        date_split((long)floor(x), &yy, &mm, &dd);
        return num(*name == 'Y' ? yy : *name == 'M' ? mm : *name == 'D' ? dd : date_weekday((long)floor(x)) + 1);
    }
    return fail("#NAME?");
}

/* ---- reading a formula: each level binds closer than the one before ---- */

static VALUE primary(void)
{
    VALUE v;
    const char *q;
    char name[12], b[LONGEST + 10], *e;
    int row, col, f, n;
    spaces();
    if (*p == '(')
    {
        p++;
        v = expression();
        spaces();
        if (*p != ')')
        {
            return fail("#FORMULA!");
        }
        p++;
        return v;
    }
    if (*p == '"')
    {
        for (n = 0, p++; *p && (*p != '"' || p[1] == '"'); p++)
        {
            p += *p == '"';
            if (n < LONGEST)
            {
                b[n++] = *p;
            }
        }
        if (!*p)
        {
            return fail("#FORMULA!");
        }
        p++;
        return txt(b, n);
    }
    if (isdigit(*p) || *p == '.')
    {
        double d = strtod(p, &e);
        if (e == p)
        {
            return fail("#FORMULA!");
        }
        p = e;
        return num(d);
    }
    q = cell_ref(p, &row, &col, &f);
    if (q)
    {
        p = q;
        return row >= ROWS || col >= COLS ? fail("#REF!") : cell_value(sh, row, col);
    }
    if (!strncmp(p, "#REF!", 5))
    {
        p += 5;
        return fail("#REF!");
    }
    for (n = 0; (isalpha(*p) || (n && isdigit(*p))) && n < 11; p++)
    {
        name[n++] = toupper(*p);
    }
    name[n] = 0;
    if (n && *p == '(')
    {
        p++;
        return function(name);
    }
    return is(name, "TRUE") ? num(1) : is(name, "FALSE") ? num(0) : fail(n ? "#NAME?" : "#FORMULA!");
}

static VALUE unary(void)
{
    VALUE v;
    spaces();
    if (*p == '-' || *p == '+')
    {
        int minus = *p++ == '-';
        v = to_number(unary());
        v.n = minus ? -v.n : v.n;
        return v;
    }
    v = primary();
    spaces();
    while (*p == '%' && !is_error(v))
    {
        p++;
        v = to_number(v);
        v.n /= 100;
        spaces();
    }
    if (*p == '^')
    {
        VALUE w;
        p++;
        w = to_number(unary());
        v = to_number(v);
        return is_error(v) ? v : is_error(w) ? w : v.n < 0 && w.n != floor(w.n) ? fail("#NUM!") : num(pow(v.n, w.n));
    }
    return v;
}

static VALUE product(void)
{
    VALUE v = unary(), w;
    int op;
    for (;;)
    {
        spaces();
        if (*p != '*' && *p != '/')
        {
            return v;
        }
        op = *p++;
        w = to_number(unary());
        v = to_number(v);
        if (is_error(v))
        {
            continue;
        }
        v = is_error(w) ? w : op == '*' ? num(v.n * w.n) : w.n == 0 ? fail("#DIV/0!") : num(v.n / w.n);
    }
}

static VALUE sum(void)
{
    VALUE v = product(), w;
    int op;
    for (;;)
    {
        spaces();
        if (*p != '+' && *p != '-')
        {
            return v;
        }
        op = *p++;
        w = to_number(product());
        v = to_number(v);
        if (is_error(v))
        {
            continue;
        }
        v = is_error(w) ? w : num(op == '+' ? v.n + w.n : v.n - w.n);
    }
}

static VALUE joined(void)
{
    VALUE v = sum(), w;
    char b[2 * LONGEST + 10];
    for (;;)
    {
        spaces();
        if (*p != '&')
        {
            return v;
        }
        p++;
        w = to_text(sum());
        v = to_text(v);
        if (!is_error(v))
        {
            sprintf(b, "%.250s%.250s", v.s, w.s);
            v = is_error(w) ? w : txt(b, strlen(b));
        }
    }
}

static VALUE expression(void)
{
    VALUE v = joined(), w;
    for (;;)
    {
        int op, d;
        spaces();
        if (*p != '<' && *p != '>' && *p != '=')
        {
            return v;
        }
        op = *p++;
        if (*p == '=')
        {
            op = op == '<' ? 'l' : 'g';
            p++;
        }
        else if (op == '<' && *p == '>')
        {
            op = '!';
            p++;
        }
        w = joined();
        if (is_error(v))
        {
            continue;
        }
        if (is_error(w))
        {
            v = w;
            continue;
        }
        d = compare(v, w);
        v = num(op == '<' ? d < 0 : op == '>' ? d > 0 : op == 'l' ? d <= 0 : op == 'g' ? d >= 0 : op == '!' ? d != 0 : d == 0);
    }
}

VALUE formula_value(SHEET *s, const char *text, int row, int col)
{
    VALUE v;
    sh = s;
    p = text;
    here_row = row;
    here_col = col;
    if (!top || deep <= 1)
    {
        top = heap;
    }
    v = expression();
    spaces();
    return *p && !is_error(v) ? fail("#FORMULA!") : v;
}

/* ---- the same formula elsewhere ---- */

static char *put_ref(char *o, int row, int col, int fixed)
{
    char b[12];
    int n;
    if (row < 0 || col < 0 || row >= ROWS || col >= COLS)
    {
        strcpy(o, "#REF!");
        return o + 5;
    }
    cell_name(row, col, b);
    n = col >= 26 ? 2 : 1;
    if (fixed & 1)
    {
        *o++ = '$';
    }
    memcpy(o, b, n);
    o += n;
    if (fixed & 2)
    {
        *o++ = '$';
    }
    strcpy(o, b + n);
    return o + strlen(o);
}

/* goes through a formula; moved(row, col, fixed) changes each reference */
static int down_, right_, at_, n_, rows_;

static int each_ref(const char *s, char *o, int shifting)
{
    const char *q, *begin = s;
    char *start = o;
    int row, col, fixed, other = 0;
    while (*s && o - start < LONGEST - 12)
    {
        if (*s == '"')
        {
            do
            {
                *o++ = *s++;
            }
            while (*s && *s != '"' && o - start < LONGEST - 12);
            if (*s)
            {
                *o++ = *s++;
            }
            continue;
        }
        if ((s == begin || (!isalnum(s[-1]) && s[-1] != '$')) && (q = cell_ref(s, &row, &col, &fixed)) != NULL)
        {
            if (!shifting)
            {
                row += fixed & 2 ? 0 : down_;
                col += fixed & 1 ? 0 : right_;
            }
            else
            {
                int *v = rows_ ? &row : &col, last = s > begin && s[-1] == ':', first = *q == ':';
                if (*v >= at_)
                {
                    other = 1;
                    if (n_ < 0 && *v < at_ - n_)
                    {
                        *v = last ? at_ - 1 : first ? at_ : -1;     /* the end of a range moves to what is left of it */
                    }
                    else
                    {
                        *v += n_;
                    }
                }
            }
            o = put_ref(o, row, col, fixed);
            s = q;
            continue;
        }
        *o++ = *s++;
    }
    *o = 0;
    return other;
}

int formula_moved(const char *from, char *to, int down, int right)
{
    down_ = down;
    right_ = right;
    return each_ref(from, to, 0);
}

int formula_shifted(const char *from, char *to, int at, int n, int rows)
{
    at_ = at;
    n_ = n;
    rows_ = rows;
    return each_ref(from, to, 1);
}
