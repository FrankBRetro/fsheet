# FSheet

A spreadsheet for the Atari ST, STE, TT and Falcon. It runs in GEM windows under TOS, MultiTOS and the like, with 80 columns or more, and was made with
SpIDE, from the [spasm](https://github.com/FrankBRetro/spasm) project.

![FSheet with a chart](docs/fsheet.png)

Up to 1000 rows and 52 columns a sheet, as many sheets as there is memory for.

## Typing

Type into a cell; Return goes down, Tab to the right, the arrows wherever you like. F2 or a double click changes what is there, Esc leaves it as it was. `=`
begins a formula, `'` a text that looks like a number. `£5`, `12%`, `1,234.50` and `24.12.2026` are understood, and shown that way.

While you type a formula, a click on a cell puts it in, and dragging puts in a range. Brackets that are missing at the end are added.

## Formulas

`+ - * / ^ %`, `& ` for texts, `= <> < > <= >=`, cells such as `B2`, ranges such as `B2:D9`. A `$` holds the row or column when a formula is copied: `$B$2`.
Commas or semicolons go between the values.

| | |
|---|---|
| Numbers | `SUM AVERAGE MIN MAX COUNT COUNTA PRODUCT STDEV ABS INT ROUND MOD SQRT POWER EXP LN LOG SIN COS TAN ATAN SIGN PI` |
| Choosing | `IF AND OR NOT IFERROR ISERROR SUMIF COUNTIF VLOOKUP` |
| Texts | `LEN LEFT RIGHT MID UPPER LOWER TRIM VALUE TEXT` |
| Dates | `TODAY NOW DATE YEAR MONTH DAY WEEKDAY` (1 is Monday) |
| Others | `PMT ROW COLUMN TRUE FALSE` |

`#DIV/0!` divides by nothing, `#VALUE!` is a text where a number belongs, `#NAME?` an unknown function, `#REF!` a cell that is gone, `#N/A` was not found,
`#CIRCLE!` needs itself, `#FORMULA!` cannot be read.

## Charts

Choose the numbers, with their names in the first column and the first line, then *Bars*, *Lines* or *Pie*. *Copy* puts the chart into the clipboard as a
GEM drawing, for FDraw and other programs; *Save* writes a `.GEM` file. A chart shows the numbers as they were when it was made.

## Files, and other programs

Sheets are texts that end in `.FSH`. CSV files with commas, semicolons or tabs can be opened, dropped on a sheet, and exported. *Copy* gives other programs
`SCRAP.CSV` and `SCRAP.TXT`, *Paste* takes both.

STREX scripts reach it at `FSHEET.1`: `OPEN path`, `SAVE [path]`, `EXPORT path`, `NEW`, `WHERE`, `SELECT A1:B5`, `GETCELL A1`, `GETFORMULA A1`,
`SETCELL A1 text`, `IMPORT A1 path`, `CHART BARS|LINES|PIE`, and what every program with a port knows.

*Address...* asks FContact for somebody's address, through STREX, and puts it into the cells below the cursor. *Theme...* chooses the colours and the look of the buttons, for all programs that were made with SpIDE.

## Building

`make` in this folder, with the spasm project beside it (or `make SPASM=/where/it/is`). `FSHEET.PRG` is for every Atari, `FSHT030.PRG` for a 68030 and up.
`make test` runs the tests on a simulated Atari. `FSHEET.PRJ` opens in SpIDE on the Atari too.

## Known limits

*Print* writes plain text to the printer port. Charts have at most 6 series of 40 values. Cells have one font.

MIT licence, see LICENSE.
