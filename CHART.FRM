; SpIDE form
form chart "Chart" window 296 176 sizable done=on_chart_done
toolbar bar 0 0 296 24 "=BARS.IMG ~Bars?\n=LINES.IMG ~Lines?\n=PIE.IMG ~Pie?\n-\n=COPY.IMG ~Copy\n=SAVE.IMG ~Save\n=TITLE.IMG ~Title" across=stretch click=on_chart_bar
canvas area 0 24 296 152 "" across=stretch down=stretch draw=chart_draw
