# Helpers for the tests, which run RHIDE inside tmux in a new directory.
# usage: . lib.sh  (from a test started by run.sh)
top=$(cd "$(dirname "$0")/.." && pwd)
bin=${RHIDE_BUILD:-$top/build}
name=$(basename "$0" .sh)
work=$(mktemp -d "${TMPDIR:-/tmp}/rhide-$name.XXXXXX")
mux="tmux -L $(basename "$work") -f /dev/null"
trap '$mux kill-server 2> /dev/null; cd /; rm -rf "$work"' EXIT
cd "$work" || exit 1

fail() { # message
  {
    echo "$name: $*"
    if $mux has-session 2> /dev/null; then screen; fi
  } >&2
  exit 1
}

start() { # arguments of RHIDE, locale
  # a new server each time, the old one needs a moment to finish
  $mux kill-server 2> /dev/null
  servers=$((servers + 1))
  mux="tmux -L $(basename "$work")-$(basename "$PWD")-$servers -f /dev/null"
  $mux new-session -d -x 100 -y 40 "env -u LC_ALL -u LANGUAGE -u DISPLAY \
    -u WAYLAND_DISPLAY PATH='$PATH' LANG=${2:-C.UTF-8} \
    HOME='$work' TERM=${term:-xterm-256color} '$bin/idegc.exe' $1; echo EXIT=\$?; sleep 100"
  see 'Alt.X ' > /dev/null
  sleep 0.5
}

screen() { $mux capture-pane -p; }

key() { # tmux key names
  for k; do $mux send-keys "$k"; sleep "${WAIT:-0.4}"; done
}

text() { $mux send-keys -l "$1"; sleep "${WAIT:-0.4}"; }

see() { # regular expression that must appear on the screen in some seconds
  i=0
  until screen | grep -E -- "$1"; do
    i=$((i + 1))
    [ $i -lt 100 ] || fail "'$1' did not appear"
    sleep 0.2
  done
}

quit() { key M-x; see 'EXIT=0' > /dev/null; }
