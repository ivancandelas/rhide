#!/bin/sh
# Run the tests, all of them or the ones given: tests/run.sh [name]...
cd "$(dirname "$0")" || exit 1
for p in tmux python3 gcc g++ gdb; do
  command -v $p > /dev/null || { echo "$p is needed by the tests" >&2; exit 1; }
done
[ $# -gt 0 ] || set -- $(ls ./*.sh | sed 's|^./||; s/\.sh$//' | grep -v '^run$\|^lib$')
logs=$(mktemp -d)
for t; do
  (bash "./$t.sh" > "$logs/$t.log" 2>&1; echo $? > "$logs/$t.rc") &
done
wait
rc=0
for t; do
  if [ "$(cat "$logs/$t.rc")" = 0 ]; then echo "ok     $t"
  else echo "FAILED $t"; sed 's/^/       /' "$logs/$t.log"; rc=1; fi
done
rm -rf "$logs"
exit $rc
