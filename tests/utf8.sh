# A file keeps its bytes after it is edited and saved
. ./lib.sh
python3 - << 'EOF'
def w(name, data): open(name, 'wb').write(data)
w('utf.c', '// Año, señal — “citas” … 5 € ✓ → ─┐ café · ¯ ð\nint x;\n'.encode())
w('latin.c', '// A\xf1o caf\xe9\nint x;\n'.encode('latin1'))
w('many.c', ('// ' + ''.join(chr(0x400 + i) for i in range(60)) + '\nint x;\n').encode())
w('bom.c', b'\xef\xbb\xbf// \xc3\xb1\nint x;\n')
EOF
check() { # file, in its own directory and terminal
  mkdir "$1" && cp "$1.c" "$1" && cd "$1" || exit 1
  mux="tmux -L $(basename "$work")-$1 -f /dev/null"
  trap '$mux kill-server 2> /dev/null' EXIT
  start "$1.c"
  if [ "$1" = many ]; then see different > /dev/null; key Enter; fi
  [ "$1" != utf ] || see 'Año, señal — “citas” … 5 € ✓' > /dev/null
  key Down End; text z; key F2
  cmp -s "$1.c" "../$1.c" && fail "$1.c was not saved"
  key BSpace F2
  quit
  cmp "$1.c" "../$1.c" || fail "$1.c changed"
}

pids=
for f in utf latin many bom; do
  (check $f) & pids="$pids $!"
done
rc=0
for p in $pids; do wait "$p" || rc=1; done
exit $rc
