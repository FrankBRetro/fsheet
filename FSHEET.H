/* FSheet, a spreadsheet for the Atari. Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#ifndef FSHEET_H
#define FSHEET_H
#include "FORMS.H"
#include <formlow.h>
#include <draw.h>
#include <easy.h>
#include <text.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#include <date.h>
#include <folder.h>
#include <toolbar.h>
#include <share.h>
#include <meta.h>
#include <drag.h>

#define ROWS 1000
#define COLS 52
#define LONGEST 250                             /* what can be typed into a cell */

enum { F_GENERAL, F_FIXED, F_COMMAS, F_MONEY, F_PERCENT, F_DATE };          /* as in the dialog */
typedef struct FORMAT
{
    char kind, places, align, style, color, paper;      /* align: 0 as usual, left, right, middle. color: 0 is black */
} FORMAT;

enum { V_NONE, V_NUMBER, V_TEXT, V_ERROR };
typedef struct CELL
{
    char *text;                                 /* as it was typed, or NULL */
    char *shown;                                /* the text that a formula gives, or its error */
    double value;
    unsigned char kind, formula, busy;          /* V_...; busy: it is being calculated */
    short pass;                                 /* calculated in this pass */
    FORMAT f;
} CELL;

typedef struct ROW
{
    short n;
    CELL **cell;
} ROW;

typedef struct STEP                             /* for Undo: how something was */
{
    struct STEP *next;
    short group, op, row, col;                  /* op: 0 a cell; 'R', 'r', 'C', 'c' put rows or columns in or out: col is how many */
    char *text;
    FORMAT f;
} STEP;

typedef struct SHEET
{
    FORM *form;
    CONTROL *grid;
    ROW row[ROWS];
    STEP *undo, *redo;
    short group, changed;
    char path[140];
} SHEET;

#define SHEET_OF(f) ((SHEET *)(f)->data)

/* CELLS.C */
CELL *cell_at(SHEET *s, int row, int col);                  /* NULL: there is none */
CELL *cell_make(SHEET *s, int row, int col);
void  cell_enter(SHEET *s, int row, int col, const char *text);         /* as if typed; nothing is calculated yet, and no Undo */
void  cell_show(const CELL *c, char *b);                    /* what stands in the grid; b: 260 letters */
char *cell_name(int row, int col, char *b);                 /* A1 */
const char *cell_ref(const char *s, int *row, int *col, int *fixed);    /* reads one: what follows it, or NULL. fixed: 1 column, 2 row have a $ */
void  sheet_empty(SHEET *s);
void  sheet_end(SHEET *s, int *rows, int *cols);            /* how much of it is used */
int   sheet_calculate(SHEET *s);                            /* 1: some formula has another result now */
void  shift(SHEET *s, int at, int n, int rows);             /* n rows or columns are put in at, or taken out if n is below 0 */
extern char money[4];

/* FORMULA.C */
typedef struct VALUE
{
    int type;                                   /* V_... */
    double n;
    const char *s;
} VALUE;
VALUE formula_value(SHEET *s, const char *text, int row, int col);
int   formula_moved(const char *from, char *to, int down, int right);           /* the same formula in another cell */
int   formula_shifted(const char *from, char *to, int at, int n, int rows);     /* rows or columns were put in; 1: it is another one now */
VALUE cell_value(SHEET *s, int row, int col);               /* calculates it first, if need be */
extern int pass, deep;

/* EDIT.C */
void undo_begin(SHEET *s);
void undo_cell(SHEET *s, int row, int col);
void undo_free(STEP **list);
void change(SHEET *s, int row, int col, const char *text);  /* with Undo */
void change_format(SHEET *s, int row, int col, const FORMAT *f);
void done(SHEET *s);                                        /* after changes: calculates and draws */
int  store(CONTROL *c, int row, int col, const char *text);
void paste_text(SHEET *s, int row, int col, char *t, int separator);

/* FILES.C */
int  sheet_load(SHEET *s, const char *path);
int  sheet_save(SHEET *s, const char *path);
int  csv_load(SHEET *s, char *t);
char *csv_make(SHEET *s, int r0, int c0, int r1, int c1, int separator, long *size);

/* MAIN.C */
SHEET *sheet_new(void);
SHEET *sheet_top(void);
SHEET *sheet_open(const char *path);
void  sheet_title(SHEET *s);
void  sheet_changed(SHEET *s);
int   sheet_store(SHEET *s, int as);
int   sheet_leave(SHEET *s);
FORMAT format_here(SHEET *s);

/* CHART.C */
void chart_new(SHEET *s, int kind);

/* routines of the forms and menus that others call */
void on_sheet_drop(FORM *f, CONTROL *c); void m_clear(FORM *f, CONTROL *c); void m_undo(FORM *f, CONTROL *c); void m_sum(FORM *f, CONTROL *c);

/* PORT.C */
void port_open(void);
#endif
