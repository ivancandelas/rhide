# Projects as text: old binary files are converted and give the same makefile
. ./lib.sh
make_file() { "$bin/gpr2mak.exe" -d -r- -o - "$1" | grep -v '^# gpr2mak'; }
cp "$top/tests/data/binary.gpr" p.gpr
make_file p.gpr > binary.mak
"$bin/gpr2mak.exe" -t p.gpr || fail "conversion"
cmp p.gpr.old "$top/tests/data/binary.gpr" || fail "no backup of the binary file"
head -1 p.gpr | grep -q '^# RHIDE project 1$' || fail "not a text file"
make_file p.gpr > text.mak
diff binary.mak text.mak || fail "the makefiles are different"

# writing it again must not change anything, for all the projects of RHIDE
for p in $(cd "$top" && find . -name '*.gpr' -not -path './deps/*' \
             -not -path './build/*' -not -path './tests/*'); do
  cp "$top/$p" a.gpr
  "$bin/gpr2mak.exe" -t -o b.gpr a.gpr
  diff a.gpr b.gpr || fail "$p changes when it is saved"
done

# written by hand, with things that need care
cat > c.gpr << 'EOF'
# RHIDE project 1
[project]
target = c.exe
kind = unknown exe link
[options]
compiler_option = -DTEXT="a \\ b"
warning_flag = -Wall
cxx_flag = -std=c++20
[item]
source = b.cc
target = b.o
kind = c++ object c++
[item]
source = a.c
target = a.o
kind = c object c
needs = a.h
EOF
"$bin/gpr2mak.exe" -t c.gpr
grep -qF 'compiler_option = -DTEXT="a \\ b"' c.gpr || fail "escapes"
grep -q '^cxx_flag = -std=c++20$' c.gpr || fail "unknown flag lost"
[ "$(grep -c '^\[item\]' c.gpr)" = 2 ] || fail "items"

# files that can't be used
printf '# RHIDE project 99\n' > new.gpr
"$bin/gpr2mak.exe" -o x.mak new.gpr 2>&1 | grep -q newer || fail "newer format"
