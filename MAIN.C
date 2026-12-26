/* FSheet: the windows, their menus and tool bars.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "FSHEET.H"

static char wanted[44];                         /* Find */
static int  in_formulas;

/* ---- the cells for the grid ---- */

static void show_cell(CONTROL *c, int row, int col, GRIDCELL *g)
{
    CELL *k;
    if (row < 0 || col < 0 || !(k = cell_at(SHEET_OF(c->form), row, col)))
    {
        return;
    }
    if (g->editing)
    {
        if (k->text)
        {
            strcpy(g->text, k->text);
        }
        return;
    }
    cell_show(k, g->text);
    g->align = k->f.align ? k->f.align - 1 : k->kind == V_NUMBER ? GRID_RIGHT : k->kind == V_ERROR ? GRID_CENTRE : GRID_LEFT;
    g->style = k->f.style;
    g->color = k->kind == V_ERROR ? RED : k->f.color ? k->f.color : BLACK;
    g->paper = k->f.paper;
}

/* a click while a formula is typed puts in what is clicked, if something is wanted there */
static int point(CONTROL *c, const char *typed, int r0, int c0, int r1, int c1, char *b)
{
    int n = strlen(typed);
    char a[12], e[12];
    (void)c;
    if (*typed != '=')
    {
        return 0;
    }
    while (n > 1 && isalnum(typed[n-1]))        /* the one that was put in before can be changed */
    {
        n--;
    }
    if (n > 1 && typed[n-1] == ':')
    {
        for (n--; n > 1 && isalnum(typed[n-1]); n--)
        {
        }
    }
    if (!strchr("=+-*/^(,;<>&: ", typed[n-1]))
    {
        return 0;
    }
    if (r0 == r1 && c0 == c1)
    {
        cell_name(r0, c0, b);
    }
    else
    {
        sprintf(b, "%s:%s", cell_name(r0 < r1 ? r0 : r1, c0 < c1 ? c0 : c1, a), cell_name(r0 < r1 ? r1 : r0, c0 < c1 ? c1 : c0, e));
    }
    return 1;
}

/* ---- windows ---- */

SHEET *sheet_top(void)
{
    static FORM *latest;                        /* the one that was in front before the chart */
    FORM *f = form_top();
    if (f && f->data && f->drop == on_sheet_drop)
    {
        latest = f;
        return f->data;
    }
    for (f = form_next(NULL); f; f = form_next(f))
    {
        if (f == latest && f->win && f->data && f->drop == on_sheet_drop)
        {
            return f->data;
        }
    }
    for (f = form_next(NULL); f; f = form_next(f))          /* a chart is in front, for example */
    {
        if (f->win && f->data && f->drop == on_sheet_drop)
        {
            return f->data;
        }
    }
    return NULL;
}

void sheet_title(SHEET *s)
{
    char b[70];
    sprintf(b, "%s%.60s", s->changed ? "*" : "", *s->path ? file_name(s->path) : "Untitled");
    form_title(s->form, b);
}

void sheet_changed(SHEET *s)
{
    char b = s->form->title && *s->form->title == '*';
    if (b != (s->changed != 0))
    {
        sheet_title(s);
    }
    ctl_redraw(form_control(s->form, "line"));
}

SHEET *sheet_new(void)
{
    SHEET *s = calloc(1, sizeof *s);
    FORM *f = s ? form_new(&frm_sheet) : NULL;
    GRECT d;
    static int n;
    int w, h;
    if (!f)
    {
        free(s);
        app_say("There is not enough memory for another sheet.");
        return NULL;
    }
    f->data = s;
    s->form = f;
    s->grid = form_control(f, "grid");
    grid_source(s->grid, show_cell, store);
    grid_set_width(s->grid, -1, 4);
    wind_rect(0, WF_WORKXYWH, &d);
    w = d.w > 72 * app_cw ? 72 * app_cw : d.w;
    h = d.h * 3 / 4;
    form_place(f, d.x + n % 4 * 2 * app_cw, d.y + n % 4 * app_ch, w, h);
    n++;
    if (!form_show(f))
    {
        form_drop(f);
        free(s);
        return NULL;
    }
    return s;
}

SHEET *sheet_open(const char *path)
{
    FORM *f;
    SHEET *s;
    int ok;
    for (f = form_next(NULL); f; f = form_next(f))
    {
        if (f->win && f->data && f->drop == on_sheet_drop && !stricmp(SHEET_OF(f)->path, path))
        {
            form_front(f);
            return f->data;
        }
    }
    s = sheet_top();
    if (!s || *s->path || s->changed || s->undo)            /* an empty one is used */
    {
        s = sheet_new();
    }
    if (!s)
    {
        return NULL;
    }
    graf_mouse(BUSYBEE, NULL);
    ok = sheet_load(s, path);
    if (ok)
    {
        sheet_calculate(s);
        sprintf(s->path, "%.139s", path);
        s->changed = 0;
        sheet_title(s);
        ctl_redraw(s->grid);
        ctl_redraw(form_control(s->form, "line"));
    }
    graf_mouse(ARROW, NULL);
    if (!ok)
    {
        app_say("This file can't be opened.");
    }
    return ok ? s : NULL;
}

static void given(const char *path)
{
    sheet_open(path);
}

void sheet_start(void)
{
    grid_point = point;
    strncpy(money, setting_text("money", money), 3);
    share_files(given);
    if (!sheet_top())
    {
        sheet_new();
    }
    port_open();
}

int sheet_store(SHEET *s, int as)
{
    char p[140];
    if (!grid_stop(s->grid, 1))
    {
        return 0;
    }
    strcpy(p, s->path);
    if (as || !*p || !strchr(file_name(p), '.') || stricmp(strrchr(p, '.'), ".FSH"))
    {
        char *q = strrchr(p, '.');
        if (q && q > file_name(p))              /* from a CSV file: the same name */
        {
            strcpy(q, ".FSH");
        }
        if (!file_pick(p, "Save the sheet as", "*.FSH") || !*file_name(p))
        {
            return 0;
        }
        if (!strchr(file_name(p), '.'))
        {
            strcat(p, ".FSH");
        }
        if (stricmp(p, s->path) && file_exists(p) && !app_yes("This file is there already. Replace it?"))
        {
            return 0;
        }
    }
    graf_mouse(BUSYBEE, NULL);
    as = sheet_save(s, p);
    graf_mouse(ARROW, NULL);
    if (!as)
    {
        app_say("The file can't be written. Is the disk full?");
        return 0;
    }
    strcpy(s->path, p);
    s->changed = 0;
    sheet_title(s);
    return 1;
}

int sheet_leave(SHEET *s)
{
    char b[130];
    int r;
    if (!grid_stop(s->grid, 1))
    {
        return 0;
    }
    if (!s->changed)
    {
        return 1;
    }
    form_front(s->form);
    sprintf(b, "[2][Save the changes to|%.26s?][Save|Discard|Cancel]", *s->path ? file_name(s->path) : "this sheet");
    r = app_alert(1, b);
    return r == 2 || (r == 1 && sheet_store(s, 0));
}

void on_sheet_close(FORM *f, CONTROL *c)
{
    (void)c;
    f->tag = sheet_leave(SHEET_OF(f)) ? 0 : -1;
}

void on_sheet_done(FORM *f, CONTROL *c)
{
    SHEET *s = SHEET_OF(f);
    (void)c;
    if (s)
    {
        sheet_empty(s);
        free(s);
        f->data = NULL;
    }
}

void on_sheet_front(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
}

/* ---- the line with the chosen cell ---- */

void line_draw(FORM *f, CONTROL *c)
{
    SHEET *s = SHEET_OF(f);
    GRECT r;
    int r0, c0, r1, c1, row, col, k, i, n = 0;
    char b[LONGEST + 20], a[12], e[12];
    const char *t;
    double sum = 0;
    ctl_rect(c, &r);
    draw_color(app_face);
    draw_box(0, 0, r.w, r.h);
    draw_color(BLACK);
    draw_line(0, r.h - 1, r.w, r.h - 1);
    if (!s)
    {
        return;
    }
    grid_range(s->grid, &r0, &c0, &r1, &c1);
    grid_where(s->grid, &row, &col);
    draw_style(BOLD);
    draw_text(app_cw / 2, (r.h - app_ch) / 2, cell_name(row, col, a));
    draw_style(PLAIN);
    t = grid_typed(s->grid);
    if (!t && (r0 != r1 || c0 != c1))
    {
        for (i = r0; i <= r1; i++)
        {
            for (k = c0; k <= c1 && k < s->row[i].n; k++)
            {
                CELL *q = s->row[i].cell[k];
                if (q && q->kind == V_NUMBER)
                {
                    n++;
                    sum += q->value;
                }
            }
        }
        sprintf(b, "%s:%s  Sum %.10g  Average %.6g  Count %d", cell_name(r0, c0, a), cell_name(r1, c1, e), sum, n ? sum / n : 0.0, n);
        t = b;
    }
    if (!t)
    {
        CELL *q = cell_at(s, row, col);
        t = q && q->text ? q->text : "";
    }
    draw_text(6 * app_cw, (r.h - app_ch) / 2, t);
}

void line_click(FORM *f, CONTROL *c)
{
    (void)c;
    if (SHEET_OF(f))
    {
        grid_edit(SHEET_OF(f)->grid, NULL);
    }
}

void on_cell(FORM *f, CONTROL *c)
{
    (void)c;
    ctl_redraw(form_control(f, "line"));
}

void on_sheet_key(FORM *f, CONTROL *c)
{
    SHEET *s = SHEET_OF(f);
    int k = f->keycode & 255, scan = f->keycode >> 8 & 255;
    (void)c;
    if (s && !grid_typed(s->grid) && (k == 127 || k == 8))
    {
        m_clear(f, NULL);
        f->keycode = 0;
    }
    else if (scan == 0x61)                      /* Undo */
    {
        if (grid_typed(s->grid))
        {
            grid_stop(s->grid, 0);
        }
        else
        {
            m_undo(f, NULL);
        }
        f->keycode = 0;
    }
}

void on_sheet_drop(FORM *f, CONTROL *c)
{
    const char *s = drop_text();
    char p[140];
    (void)c;
    if (!strcmp(drop_kind(), ".CSV") || !strcmp(drop_kind(), ".TXT"))
    {
        SHEET *q = SHEET_OF(f);
        char *t = strdup(s);
        int row, col;
        if (t)
        {
            grid_where(q->grid, &row, &col);
            undo_begin(q);
            paste_text(q, row, col, t, 0);
            done(q);
            free(t);
        }
        return;
    }
    while (*s)                                  /* files */
    {
        int n = strcspn(s, "\n");
        if (n < 139)
        {
            sprintf(p, "%.*s", n, s);
            sheet_open(p);
        }
        s += n;
        s += *s == '\n';
    }
}

/* ---- the menus ---- */

void m_new(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    sheet_new();
}

void m_open(FORM *f, CONTROL *c)
{
    static char p[140];
    (void)f;
    (void)c;
    if (file_pick(p, "Open a sheet or a CSV file", "*.*") && *file_name(p))
    {
        sheet_open(p);
    }
}

void m_save(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (sheet_top())
    {
        sheet_store(sheet_top(), 0);
    }
}

void m_save_as(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (sheet_top())
    {
        sheet_store(sheet_top(), 1);
    }
}

void m_export(FORM *f, CONTROL *c)
{
    SHEET *s = sheet_top();
    char p[140], *q, *b;
    int rows, cols, ok;
    long size;
    (void)f;
    (void)c;
    if (!s)
    {
        return;
    }
    strcpy(p, s->path);
    q = strrchr(p, '.');
    if (q && q > file_name(p))
    {
        strcpy(q, ".CSV");
    }
    if (!file_pick(p, "Write a table for other programs", "*.CSV") || !*file_name(p) || (file_exists(p) && !app_yes("This file is there already. Replace it?")))
    {
        return;
    }
    sheet_end(s, &rows, &cols);
    b = csv_make(s, 0, 0, rows - 1, cols - 1, ',', &size);
    ok = b && file_write(p, b, size);
    free(b);
    if (!ok)
    {
        app_say("The file can't be written.");
    }
}

/* as text, to the printer: what is chosen, or all */
void m_print(FORM *f, CONTROL *c)
{
    SHEET *s = sheet_top();
    int r0, c0, r1, c1, r, k, rows, cols, w, n;
    char b[LONGEST + 20], l[140];
    FILE *o;
    (void)f;
    (void)c;
    if (!s)
    {
        return;
    }
    grid_range(s->grid, &r0, &c0, &r1, &c1);
    sheet_end(s, &rows, &cols);
    if (r0 == r1 && c0 == c1)
    {
        r0 = c0 = 0;
        r1 = rows - 1;
        c1 = cols - 1;
    }
    r1 = r1 >= rows ? rows - 1 : r1;
    c1 = c1 >= cols ? cols - 1 : c1;
    if (!app_yes("Print the cells as text? Is the printer ready?"))
    {
        return;
    }
    o = fopen("PRN:", "wb");
    if (!o)
    {
        app_say("There is no printer.");
        return;
    }
    graf_mouse(BUSYBEE, NULL);
    for (r = r0; r <= r1; r++)
    {
        for (n = 0, k = c0; k <= c1 && n < 132; k++)
        {
            CELL *q = cell_at(s, r, k);
            w = grid_width(s->grid, k);
            *b = 0;
            if (q)
            {
                cell_show(q, b);
            }
            w = n + w > 132 ? 132 - n : w;
            n += sprintf(l + n, q && q->kind == V_NUMBER ? "%*.*s " : "%-*.*s ", w, w, b);
        }
        while (n > 0 && l[n-1] == ' ')
        {
            n--;
        }
        fprintf(o, "%.*s\r\n", n, l);
    }
    fputc(12, o);
    fclose(o);
    graf_mouse(ARROW, NULL);
}

void m_close(FORM *f, CONTROL *c)
{
    FORM *t = form_top();
    (void)f;
    (void)c;
    if (t && (t->drop != on_sheet_drop || sheet_leave(SHEET_OF(t))))
    {
        form_close(t);
    }
}

void m_quit(FORM *f, CONTROL *c)
{
    FORM *t;
    (void)f;
    (void)c;
    for (t = form_next(NULL); t; t = form_next(t))
    {
        if (t->win && t->data && t->drop == on_sheet_drop && !sheet_leave(SHEET_OF(t)))
        {
            return;
        }
    }
    app_quit();
}

void m_all(FORM *f, CONTROL *c)
{
    SHEET *s = sheet_top();
    int rows, cols;
    (void)f;
    (void)c;
    if (s)
    {
        sheet_end(s, &rows, &cols);
        grid_select(s->grid, 0, 0, rows ? rows - 1 : 0, cols ? cols - 1 : 0);
        ctl_redraw(form_control(s->form, "line"));
    }
}

/* ---- finding ---- */

static int has(const char *in, const char *what)
{
    int n = strlen(what);
    for (; *in; in++)
    {
        if (!strnicmp(in, what, n))
        {
            return 1;
        }
    }
    return 0;
}

void m_next(FORM *f, CONTROL *c)
{
    SHEET *s = sheet_top();
    int row, col, r, k, rows, cols;
    long i, n;
    char b[LONGEST + 20];
    (void)f;
    (void)c;
    if (!s || !*wanted)
    {
        return;
    }
    grid_where(s->grid, &row, &col);
    sheet_end(s, &rows, &cols);
    n = (long)rows * cols;
    col = col >= cols ? cols - 1 : col;
    row = row >= rows ? rows - 1 : row;
    for (i = 1; i <= n; i++)
    {
        long at = ((long)row * cols + col + i) % n;
        CELL *q;
        r = at / cols;
        k = at % cols;
        q = cell_at(s, r, k);
        if (!q || !q->text)
        {
            continue;
        }
        cell_show(q, b);
        if (has(b, wanted) || (in_formulas && has(q->text, wanted)))
        {
            grid_goto(s->grid, r, k);
            return;
        }
    }
    app_say("It is not in this sheet.");
}

void m_find(FORM *f, CONTROL *c)
{
    ctl_set_text(&find_what, wanted);
    ctl_set(&find_formulas, in_formulas);
    if (form_modal(&frm_find))
    {
        strcpy(wanted, ctl_text(&find_what));
        in_formulas = ctl_value(&find_formulas);
        m_next(f, c);
    }
}

void m_goto(FORM *f, CONTROL *c)
{
    SHEET *s = sheet_top();
    char b[12] = "";
    const char *e;
    int r0, c0, r1, c1, x;
    (void)f;
    (void)c;
    if (!s || !app_ask("Go to which cell, or range?", b, 11) || !*b)
    {
        return;
    }
    e = cell_ref(b, &r0, &c0, &x);
    if (!e || r0 >= ROWS || c0 >= COLS)
    {
        app_say("There is no such cell. They are called A1, B20...");
        return;
    }
    grid_goto(s->grid, r0, c0);
    if (*e == ':' && cell_ref(e + 1, &r1, &c1, &x))
    {
        grid_select(s->grid, r0, c0, r1, c1);
        ctl_redraw(form_control(s->form, "line"));
    }
}

/* ---- formats ---- */

FORMAT format_here(SHEET *s)
{
    static const FORMAT none;
    int row, col;
    CELL *c;
    grid_where(s->grid, &row, &col);
    c = cell_at(s, row, col);
    return c ? c->f : none;
}

/* sets what is in the mask, for all that are chosen */
enum { M_KIND = 1, M_ALIGN = 2, M_COLOR = 4, M_PAPER = 8, M_STYLE = 16 };
static void apply(const FORMAT *w, int mask, int style)
{
    SHEET *s = sheet_top();
    int r0, c0, r1, c1, r, k, rows, cols;
    static const FORMAT none;
    if (!s || !grid_stop(s->grid, 1))
    {
        return;
    }
    grid_range(s->grid, &r0, &c0, &r1, &c1);
    sheet_end(s, &rows, &cols);
    if (r1 == ROWS - 1 && r0 == 0)              /* whole columns: as far as there is something, and some more */
    {
        r1 = rows + 50 < ROWS ? rows + 50 : ROWS - 1;
    }
    undo_begin(s);
    for (r = r0; r <= r1; r++)
    {
        for (k = c0; k <= c1; k++)
        {
            CELL *q = cell_at(s, r, k);
            FORMAT f = q ? q->f : none;
            if (mask & M_KIND)
            {
                f.kind = w->kind;
                f.places = w->places;
            }
            f.align = mask & M_ALIGN ? w->align : f.align;
            f.color = mask & M_COLOR ? w->color : f.color;
            f.paper = mask & M_PAPER ? w->paper : f.paper;
            f.style = mask & M_STYLE ? (f.style & ~style) | w->style : f.style;
            if (memcmp(&f, q ? &q->f : &none, sizeof f))
            {
                change_format(s, r, k, &f);
            }
        }
    }
    s->changed = 1;
    ctl_redraw(s->grid);
    sheet_changed(s);
}

void m_format(FORM *f, CONTROL *c)
{
    static const char color_of[] = { BLACK, RED, GREEN, BLUE, CYAN, YELLOW, MAGENTA, LIGHT_GREY, DARK_GREY };
    SHEET *s = sheet_top();
    FORMAT w;
    int i;
    (void)f;
    (void)c;
    if (!s || !grid_stop(s->grid, 1))
    {
        return;
    }
    w = format_here(s);
    ctl_set(&format_kind, w.kind);
    ctl_set(&format_places, w.places);
    ctl_set(&format_align, w.align);
    ctl_set(&format_bold, (w.style & BOLD) != 0);
    ctl_set(&format_italic, (w.style & ITALIC) != 0);
    for (i = 0; i < 9 && color_of[i] != (w.color ? w.color : BLACK); i++)
    {
    }
    ctl_set(&format_color, i < 9 ? i : 0);
    ctl_set(&format_paper, w.paper);
    ctl_set_text(&format_sign, money);
    if (!form_modal(&frm_format))
    {
        return;
    }
    if (strcmp(money, ctl_text(&format_sign)))
    {
        strcpy(money, ctl_text(&format_sign));
        set_setting_text("money", money);
    }
    w.kind = ctl_value(&format_kind);
    w.places = ctl_value(&format_places);
    w.align = ctl_value(&format_align);
    w.style = (ctl_value(&format_bold) ? BOLD : 0) | (ctl_value(&format_italic) ? ITALIC : 0);
    w.color = ctl_value(&format_color) > 0 ? color_of[ctl_value(&format_color)] : 0;
    w.paper = ctl_value(&format_paper);
    apply(&w, 31, BOLD | ITALIC);
}

static void shown_as(int kind, int places)
{
    FORMAT w;
    memset(&w, 0, sizeof w);
    w.kind = kind;
    w.places = places;
    apply(&w, M_KIND, 0);
}

static void styled(int style)
{
    FORMAT w;
    memset(&w, 0, sizeof w);
    if (sheet_top())
    {
        w.style = format_here(sheet_top()).style & style ? 0 : style;
        apply(&w, M_STYLE, style);
    }
}

void m_bold(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    styled(BOLD);
}

void m_italic(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    styled(ITALIC);
}

void m_general(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    shown_as(F_GENERAL, 0);
}

void m_fixed(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    shown_as(F_COMMAS, 2);
}

void m_money(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    shown_as(F_MONEY, 2);
}

void m_percent(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    shown_as(F_PERCENT, 0);
}

void m_date(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    shown_as(F_DATE, 0);
}

/* ---- widths ---- */

void m_width(FORM *f, CONTROL *c)
{
    SHEET *s = sheet_top();
    char b[6];
    int r0, c0, r1, c1, n;
    (void)f;
    (void)c;
    if (!s)
    {
        return;
    }
    grid_range(s->grid, &r0, &c0, &r1, &c1);
    sprintf(b, "%d", grid_width(s->grid, c0));
    if (app_ask("How many letters wide?", b, 4) && (n = atoi(b)) > 0)
    {
        for (; c0 <= c1; c0++)
        {
            grid_set_width(s->grid, c0, n > 80 ? 80 : n);
        }
        s->changed = 1;
        ctl_redraw(s->grid);
        sheet_changed(s);
    }
}

void m_best_width(FORM *f, CONTROL *c)
{
    SHEET *s = sheet_top();
    char b[LONGEST + 20];
    int r0, c0, r1, c1, r, n;
    (void)f;
    (void)c;
    if (!s)
    {
        return;
    }
    grid_range(s->grid, &r0, &c0, &r1, &c1);
    for (; c0 <= c1; c0++)
    {
        for (n = 0, r = 0; r < ROWS; r++)
        {
            CELL *q = cell_at(s, r, c0);
            if (q)
            {
                cell_show(q, b);
                n = (int)strlen(b) > n ? strlen(b) : n;
            }
        }
        if (n)
        {
            grid_set_width(s->grid, c0, n < 3 ? 3 : n > 60 ? 60 : n);
        }
    }
    s->changed = 1;
    ctl_redraw(s->grid);
    sheet_changed(s);
}

/* ---- the tool bar ---- */

void on_bar(FORM *f, CONTROL *c)
{
    static const HANDLER does[] = { m_new, m_open, m_save, NULL, m_bold, m_italic, m_fixed, m_money, m_percent, NULL, m_sum };
    int i = ctl_value(c);
    if (i == 11)
    {
        chart_new(SHEET_OF(f), toolbar_choice(c));
    }
    else if (i >= 0 && i < 11 && does[i])
    {
        does[i](f, c);
    }
}
