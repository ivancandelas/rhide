# Find with a regular expression
. ./lib.sh
printf 'int a = 5;\nint x12 = 5;\nint x345 = 6;\nint b;\n' > a.c
start a.c
key M-s Enter
see 'Text to find' > /dev/null
text 'x([0-9]{3}) = [0-9]'
key Tab Down Down Space
key Tab Tab Tab Tab Tab Tab Space    # the options button
key Down Down Space Enter    # Perl compatible
key Tab Tab    # to OK
key Enter
see '3:' > /dev/null
quit
