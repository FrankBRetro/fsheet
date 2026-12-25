/* Charts: a window with bars, lines or a pie of the chosen cells. They go to other programs as GEM drawings.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "FSHEET.H"

#define POINTS 40
#define SERIES 6

typedef struct CHART
{
    int kind, points, series;                   /* kind: 0 bars, 1 lines, 2 a pie */
    char title[42], name[POINTS][12], row[SERIES][14];
    double v[SERIES][POINTS];
} CHART;

static const char color_of[] = { BLUE, RED, GREEN, YELLOW, MAGENTA, CYAN, DARK_GREY, DARK_RED, DARK_GREEN, DARK_BLUE, DARK_YELLOW, DARK_CYAN };

static void paint(int i)
{
    draw_color(color_of[i % 12]);
    draw_pattern(app_colours < 16 ? 1 + i * 3 % 8 : SOLID);
}

static void words(CELL *c, char *b, int size)
{
    char t[LONGEST + 20] = "";
    if (c)
    {
        cell_show(c, t);
    }
    sprintf(b, "%.*s", size - 1, t);
}

/* from the cells: texts in the first column are the names, texts in the first line those of the series */
static int gather(SHEET *s, CHART *h)
{
    int r0, c0, r1, c1, r, c, named = 0, head = 0, rows, cols;
    CELL *q;
    grid_range(s->grid, &r0, &c0, &r1, &c1);
    sheet_end(s, &rows, &cols);
    r1 = r1 >= rows ? rows - 1 : r1;
    c1 = c1 >= cols ? cols - 1 : c1;
    if (r1 < r0 || c1 < c0)
    {
        return 0;
    }
    for (r = r0 + (r1 > r0); r <= r1; r++)
    {
        q = cell_at(s, r, c0);
        named |= q && (q->kind == V_TEXT || (q->f.kind == F_DATE && c1 > c0));
    }
    for (c = c0 + named; c <= c1; c++)
    {
        q = cell_at(s, r0, c);
        head |= q && q->kind == V_TEXT;
    }
    h->series = c1 - c0 + 1 - named;
    h->series = h->series > SERIES ? SERIES : h->series;
    h->points = r1 - r0 + 1 - head;
    h->points = h->points > POINTS ? POINTS : h->points;
    if (h->series < 1 || h->points < 1)
    {
        return 0;
    }
    for (c = 0; c < h->series; c++)
    {
        if (head)
        {
            words(cell_at(s, r0, c0 + named + c), h->row[c], 14);
        }
        for (r = 0; r < h->points; r++)
        {
            q = cell_at(s, r0 + head + r, c0 + named + c);
            h->v[c][r] = q && q->kind == V_NUMBER ? q->value : 0;
            if (!c && named)
            {
                words(cell_at(s, r0 + head + r, c0), h->name[r], 12);
            }
            else if (!c)
            {
                sprintf(h->name[r], "%d", r + 1);
            }
        }
    }
    if (h->series == 1 && head)
    {
        sprintf(h->title, "%.40s", h->row[0]);
    }
    return 1;
}

/* a round step for the lines behind the bars */
static double step_of(double range)
{
    double t = pow(10, floor(log10(range > 0 ? range : 1)));
    double n = range / t;
    return n <= 1.5 ? t / 5 : n <= 3 ? t / 2 : n <= 7 ? t : t * 2;
}

static void middle(int x, int y, const char *s, int room)
{
    int n = strlen(s);
    while (n > 0 && draw_textn_width(s, n) > room)
    {
        n--;
    }
    draw_textn(x - draw_textn_width(s, n) / 2, y, s, n);
}

static void pie(CHART *h, int w, int hi, int top)
{
    double all = 0, sum = 0;
    int i, size, x, y, from = 0, to, th = draw_text_height();
    for (i = 0; i < h->points; i++)
    {
        all += fabs(h->v[0][i]);
    }
    size = hi - top - 10;
    size = size > w * 3 / 5 ? w * 3 / 5 : size;
    if (size < 20 || all == 0)
    {
        return;
    }
    y = top + (hi - top - size) / 2;
    for (i = 0; i < h->points; i++)
    {
        sum += fabs(h->v[0][i]);
        to = (int)(sum * 360 / all + 0.5);
        paint(i);
        draw_slice(8, y, size, size, from, to);
        from = to;
    }
    draw_pattern(SOLID);
    draw_color(BLACK);
    draw_ring(8, y, size, size);
    x = size + 24;
    for (i = 0, y = top + 4; i < h->points && y + th < hi; i++, y += th + 2)
    {
        char b[40];
        paint(i);
        draw_box(x, y + 2, 12, th - 4);
        draw_pattern(SOLID);
        draw_color(BLACK);
        draw_frame(x, y + 2, 12, th - 4);
        sprintf(b, "%s %.0f%%", h->name[i], fabs(h->v[0][i]) * 100 / all);
        draw_text(x + 18, y, b);
    }
}

static void picture(CHART *h, int w, int hi)
{
    int th = draw_text_height(), top = th / 2 + 2, left, bottom, i, k, x, y, zero, room, was = 0;
    double low = 0, high = 0, by, v;
    char b[24];
    draw_color(WHITE);
    draw_box(0, 0, w, hi);
    draw_color(BLACK);
    if (*h->title)
    {
        draw_style(BOLD);
        middle(w / 2, 4, h->title, w - 8);
        draw_style(PLAIN);
        top += th + 6;
    }
    if (h->kind == 2)
    {
        pie(h, w, hi, top);
        return;
    }
    for (k = 0; k < h->series; k++)
    {
        for (i = 0; i < h->points; i++)
        {
            low = h->v[k][i] < low ? h->v[k][i] : low;
            high = h->v[k][i] > high ? h->v[k][i] : high;
        }
    }
    by = step_of(high - low);
    high = ceil(high / by - 1e-9) * by;
    low = floor(low / by + 1e-9) * by;
    if (high <= low)
    {
        high = low + by;
    }
    left = 0;
    for (v = low; v <= high + by / 2; v += by)
    {
        sprintf(b, "%.6g", fabs(v) < by / 1000 ? 0 : v);
        i = draw_text_width(b);
        left = i > left ? i : left;
    }
    left += 10;
    bottom = hi - th - 8 - (h->series > 1 ? th + 4 : 0);
    if (bottom - top < 20 || w - left < 40)
    {
        return;
    }
#define AT(v) (bottom - (int)(((v) - low) * (bottom - top) / (high - low)))
    zero = AT(0.0);
    for (v = low; v <= high + by / 2; v += by)
    {
        y = AT(v);
        draw_color(app_colours < 16 ? BLACK : LIGHT_GREY);
        draw_dash(app_colours < 16 ? 2 : 0);
        draw_line(left, y, w - 6, y);
        draw_dash(0);
        draw_color(BLACK);
        sprintf(b, "%.6g", fabs(v) < by / 1000 ? 0 : v);
        draw_text(left - 6 - draw_text_width(b), y - th / 2, b);
    }
    room = w - 6 - left;
    for (k = 0; k < h->series; k++)
    {
        for (i = 0; i < h->points; i++)
        {
            int x0 = left + (int)((long)room * i / h->points), x1 = left + (int)((long)room * (i + 1) / h->points), wide = x1 - x0;
            y = AT(h->v[k][i]);
            if (h->kind == 0)
            {
                int gap = wide > 6 ? wide / 6 : 0, each = (wide - 2 * gap) / h->series;
                each = each < 1 ? 1 : each;
                x = x0 + gap + k * each;
                paint(k);
                draw_box(x, y < zero ? y : zero, each, abs(zero - y) + 1);
                draw_pattern(SOLID);
                if (each > 4)
                {
                    draw_color(BLACK);
                    draw_frame(x, y < zero ? y : zero, each, abs(zero - y) + 1);
                }
            }
            else
            {
                x = x0 + wide / 2;
                draw_color(color_of[k]);
                if (i)
                {
                    draw_width(3);
                    draw_line(left + (int)((long)room * (i - 1) / h->points) + (int)((long)room / h->points) / 2, was, x, y);
                    draw_width(1);
                }
                draw_box(x - 2, y - 2, 5, 5);
                was = y;
            }
            if (!k && (wide >= 14 || i % (14 / (wide < 1 ? 1 : wide) + 1) == 0))
            {
                draw_color(BLACK);
                middle(x0 + wide / 2, bottom + 4, h->name[i], wide < 14 ? 40 : wide - 2);
            }
        }
    }
    draw_color(BLACK);
    draw_line(left, top, left, bottom);
    draw_line(left, zero, w - 6, zero);
    for (k = 0, x = left; k < h->series && h->series > 1; k++)
    {
        y = hi - th - 3;
        paint(k);
        draw_box(x, y + 2, 12, th - 4);
        draw_pattern(SOLID);
        draw_color(BLACK);
        draw_frame(x, y + 2, 12, th - 4);
        draw_text(x + 16, y, h->row[k]);
        x += 28 + draw_text_width(h->row[k]);
    }
}

void chart_draw(FORM *f, CONTROL *c)
{
    GRECT r;
    ctl_rect(c, &r);
    if (f->data)
    {
        picture(f->data, r.w, r.h);
    }
}

static int as_file(CHART *h, const char *path)
{
    if (!meta_begin(path, 480, 300))
    {
        return 0;
    }
    draw_size(16);
    picture(h, 480, 300);
    return meta_end();
}

void on_chart_done(FORM *f, CONTROL *c)
{
    (void)c;
    free(f->data);
    f->data = NULL;
}

void on_chart_bar(FORM *f, CONTROL *c)
{
    CHART *h = f->data;
    char p[140] = "";
    int i = ctl_value(c);
    if (i < 3)
    {
        h->kind = i;
        ctl_redraw(form_control(f, "area"));
    }
    else if (i == 4)
    {
        if (!clip_clear() || !as_file(h, clip_path("GEM", p)))
        {
            app_say("There is no clipboard.");
        }
    }
    else if (i == 5)
    {
        if (file_pick(p, "Save the chart as a GEM drawing", "*.GEM") && *file_name(p) && (!file_exists(p) || app_yes("This file is there already. Replace it?")) && !as_file(h, p))
        {
            app_say("The file can't be written.");
        }
    }
    else if (i == 6)
    {
        if (app_ask("Title:", h->title, 40))
        {
            ctl_redraw(form_control(f, "area"));
        }
    }
}

void chart_new(SHEET *s, int kind)
{
    CHART *h;
    FORM *f;
    GRECT d;
    static int n;
    if (!s || kind < 0)
    {
        return;
    }
    h = calloc(1, sizeof *h);
    if (!h || !gather(s, h))
    {
        free(h);
        app_say("Choose the numbers for the chart first, with their names in the first column and line.");
        return;
    }
    h->kind = kind;
    f = form_new(&frm_chart);
    if (!f)
    {
        free(h);
        return;
    }
    f->data = h;
    wind_rect(0, WF_WORKXYWH, &d);
    form_place(f, d.x + d.w - 50 * app_cw - 8 - n % 4 * 2 * app_cw, d.y + (2 + n % 4) * app_ch, 50 * app_cw, 16 * app_ch);
    n++;
    if (form_show(f))
    {
        toolbar_press(form_control(f, "bar"), kind, 1);
    }
}

void m_chart(FORM *f, CONTROL *c)
{
    const char *t = ((MENUITEM *)c)->text;
    (void)f;
    chart_new(sheet_top(), *t == 'B' ? 0 : *t == 'L' ? 1 : 2);
}
