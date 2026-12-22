#!/bin/bash
# Builds RHIDE on a current x86_64 GNU/Linux (tested on Ubuntu 24.04).
#
#   ./build-linux.sh                    fetch dependencies and build
#   ./build-linux.sh install [PREFIX]   the same and install (default ~/.local)
#
# Turbo Vision and setedit are downloaded into deps/ at fixed revisions.
set -e
cd "$(dirname "$0")"
top=$PWD
jobs=-j$(nproc)
deps=$top/deps

tvision_url=https://github.com/set-soft/tvision
tvision_rev=197ea6801a98faacb82d0456201d73c5a3ea5dfa
setedit_url=https://github.com/set-soft/setedit
setedit_rev=a92215bbbd5f0b4ee7ec982834ec9c6c76278fff

say() { echo "== $*"; }

# run LOGFILE COMMAND...
run() {
  local log=$1; shift
  "$@" > "$log" 2>&1 || { tail -20 "$log"; echo "FAILED, see $log" >&2; exit 1; }
}

have_header() { echo "#include <$1>" | gcc -DPCRE2_CODE_UNIT_WIDTH=8 -E -xc - > /dev/null 2>&1; }

fetch() { # name url revision
  [ -d "$deps/$1/.git" ] && return
  say "fetching $1"
  git init -q "$deps/$1"
  git -C "$deps/$1" fetch -q --depth 1 "$2" "$3"
  git -C "$deps/$1" checkout -q FETCH_HEAD
  if [ -f "patches/$1-linux.patch" ]; then
    git -C "$deps/$1" apply "$top/patches/$1-linux.patch"
    cp "patches/$1-linux.patch" "$deps/$1.patch"
  fi
}

mkdir -p "$deps" build

# Development packages. If some is missing and this is Debian/Ubuntu, unpack
# it below deps/sysroot, so no root access is needed.
sys=$deps/sysroot/usr
export C_INCLUDE_PATH=$sys/include CPLUS_INCLUDE_PATH=$sys/include
export LIBRARY_PATH=$sys/lib/$(gcc -dumpmachine)
missing=
for p in ncurses.h:libncurses-dev gpm.h:libgpm-dev pcre2.h:libpcre2-dev \
         bzlib.h:libbz2-dev zlib.h:zlib1g-dev; do
  have_header "${p%%:*}" || missing="$missing ${p##*:}"
done
if [ -n "$missing" ]; then
  say "missing development packages:$missing"
  command -v apt-get > /dev/null || { echo "Please install them." >&2; exit 1; }
  mkdir -p "$deps/debs"
  for p in $missing; do
    # try all the known versions, some repositories need a subscription
    ok=
    for v in $(apt-cache madison "$p" | awk '{print $3}' | uniq); do
      if (cd "$deps/debs" && apt-get -qq download "$p=$v" 2> /dev/null); then
        ok=1; break
      fi
    done
    [ -n "$ok" ] || { echo "Please run: sudo apt install$missing" >&2; exit 1; }
    dpkg-deb -x "$(ls -t "$deps/debs/$p"_*.deb | head -1)" "$deps/sysroot"
  done
  # the lib*.so links point to the runtime libraries of the system
  find "$deps/sysroot" -xtype l -name '*.so' | while read -r l; do
    t=/usr/lib/$(gcc -dumpmachine)/$(basename "$(readlink "$l")")
    if [ -e "$t" ]; then ln -sf "$t" "$l"; else rm -f "$l"; fi
  done
fi

for d in tvision setedit; do
  if [ -d "$deps/$d" ] && [ -f "$deps/$d.patch" ] &&
     ! cmp -s "$deps/$d.patch" "patches/$d-linux.patch"; then
    echo "patches/$d-linux.patch changed. To use it remove deps/$d and run again" >&2
  fi
done
fetch tvision $tvision_url $tvision_rev
fetch setedit $setedit_url $setedit_rev
ln -sfn ../tvision/tvision "$deps/setedit/tvision" # where setedit looks for it

tv=$deps/tvision/tvision
set=$deps/setedit/setedit

export CFLAGS="-O2 -g -w" CXXFLAGS="-O2 -g -w"
if [ ! -f "$tv/makes/librhtv.a" ]; then
  say "building Turbo Vision"
  (cd "$tv"
   run configure.log ./configure --without-dynamic
   run make.log make $jobs static-lib
   run rhtv-config.log make rhtv-config)
fi
if [ ! -f "$set/makes/libset.a" ]; then
  say "building setedit"
  (cd "$set"
   run configure.log ./configure --libset --no-infview --without-mp3 \
       --without-migdb --without-aa --tv-include="$tv/include" --tv-lib="$tv/makes"
   run needed.log make $jobs needed
   run make.log make $jobs libset)
fi
unset CFLAGS CXXFLAGS

cd build
# configure prepares the directory of the online help only if it finds makeinfo
if [ ! -f config.env ] || [ ../configure -nt config.env ] ||
   { [ ! -d doc ] && command -v makeinfo > /dev/null; }; then
  say "configuring RHIDE"
  TV_INC=$tv/include TVOBJ=$tv/makes SETSRC=$set SETOBJ=$set/makes \
    run configure.log ../configure
fi
# the makefiles do not know that the programs depend on these libraries
for l in "$tv/makes/librhtv.a" "$set/makes/libset.a"; do
  [ "$l" -nt idegc.exe ] && rm -f ./*.exe rhgdb/*.exe
done
say "building RHIDE"
run make.log make $jobs
ln -sf idegc.exe rhide
# translations, so they also work without installing
if command -v msgfmt > /dev/null; then
  # keep the character set of the catalogs, new versions change it to UTF-8
  keep=
  msgfmt --help | grep -q -e --no-convert && keep=--no-convert
  for l in ../po/*.po; do
    d=locale/$(basename "$l" .po)/LC_MESSAGES
    mkdir -p "$d" && msgfmt $keep -o "$d/rhide.mo" "$l" 2> /dev/null ||
      echo "could not build the translation $l"
  done
fi
echo "Done: $PWD/rhide"
command -v gdb > /dev/null ||
  echo "gdb not found: RHIDE works, but without it you can not debug"

if [ "$1" = install ]; then
  prefix=${2:-$HOME/.local}
  command -v makeinfo > /dev/null ||
    echo "makeinfo (texinfo) not found: the online help will not be installed"
  run install.log make install prefix="$prefix"
  echo "Installed in $prefix"
fi
