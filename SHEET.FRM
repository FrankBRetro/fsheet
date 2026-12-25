; SpIDE form
form sheet "Untitled" window 400 200 sizable key=on_sheet_key close=on_sheet_close done=on_sheet_done front=on_sheet_front drop=on_sheet_drop
toolbar bar 0 0 400 24 "=NEW.IMG ~New sheet\n=OPEN.IMG ~Open\n=SAVE.IMG ~Save\n-\n=BOLD.IMG ~Bold\n=ITALIC.IMG ~Italic\n=PLACES.IMG ~Two places\n=MONEY.IMG ~Money\n=PERCENT.IMG ~Percent\n-\n=SUM.IMG ~Sum\n=BARS.IMG ~Chart:Bars;Lines;Pie" across=stretch click=on_bar
canvas line 0 24 400 20 "" across=stretch draw=line_draw click=line_click
grid grid 0 44 400 156 "1000 52 10" bar across=stretch down=stretch change=on_cell drop=on_sheet_drop
