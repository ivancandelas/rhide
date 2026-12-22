# Copy to the clipboard of the terminal, and paste from it
. ./lib.sh
for term in xterm-256color tmux-256color; do
  printf 'int año; // €\nint b;\n' > a.c
  start a.c
  $mux set -s set-clipboard on
  # select the line and copy
  key Home S-End C-IC
  [ "$($mux show-buffer)" = 'int año; // €' ] || fail "$term: copied '$($mux show-buffer)'"
  # pasted text is not indented and has no other meaning
  printf 'if (a)\n    {\n\tb = "ñ“x”";\n    }\n' > text
  $mux load-buffer text
  key Down Home
  $mux paste-buffer -p
  see 'b = "ñ“x”"' > /dev/null
  key F2
  sed -n 2,5p a.c | cmp - text || { cat a.c; fail "$term: pasted text"; }
  [ "$(head -1 a.c)" = "$(printf 'int a\303\261o; // \342\202\254')" ] || fail "$term: the old selection was changed"
  # but an active one is replaced
  key C-PPage; key Home S-End
  printf 'int z;' | $mux load-buffer -
  $mux paste-buffer -p
  see 'int z;' > /dev/null
  key F2
  [ "$(head -1 a.c)" = 'int z;' ] || { cat a.c; fail "$term: the selection was not replaced"; }
  # in a dialog only the first line is used
  key F3
  $mux load-buffer text
  $mux paste-buffer -p
  see '║.* if \(a\) ' > /dev/null
  key Escape Escape
  quit
done
$mux kill-server

# with a graphical session, using its programs
mkdir bin
printf '#!/bin/sh\ncat > "%s/board"\n' "$work" > bin/xclip
sed -i '2i for a; do [ "$a" != -o ] || exec cat "'"$work"'/board"; done' bin/xclip
chmod +x bin/xclip
PATH="$work/bin:$PATH"
printf 'int año;\nint b;\n' > b.c
start "b.c" "C.UTF-8 DISPLAY=:77"
key Home S-End C-IC
[ "$(cat board)" = 'int año;' ] || fail "xclip was not used"
printf 'int ñu;' > board
key Down M-e; text y
see 'int ñu;' > /dev/null
