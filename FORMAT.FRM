; SpIDE form
form format "Format of the cells" dialog 304 264 modal
label l1 16 16 72 16 "Shown as:"
combo kind 104 16 184 16 "General\nNumber\n1,234.50\nMoney\nPercent\nDate"
label l2 16 44 80 16 "Decimals:"
spin places 104 44 64 16 "0 9 1"
label l3 16 72 72 16 "Place:"
combo align 104 72 184 16 "As usual\nLeft\nRight\nIn the middle"
check bold 104 100 80 16 "Bold"
check italic 192 100 88 16 "Italic"
label l4 16 128 72 16 "Letters:"
combo color 104 128 184 16 "Black\nRed\nGreen\nBlue\nCyan\nYellow\nMagenta\nLight grey\nDark grey"
label l5 16 156 80 16 "Behind:"
combo paper 104 156 184 16 "White\nBlack\nRed\nGreen\nBlue\nCyan\nYellow\nMagenta\nLight grey\nDark grey"
label l6 16 184 80 16 "Money:"
edit sign 104 184 32 16 "" max=3
label l7 144 184 144 16 "(for all sheets)"
button ok 48 228 96 16 "OK" default close
button cancel 160 228 96 16 "Cancel" cancel
