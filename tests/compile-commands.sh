# compile_commands.json has a command for each file and the commands work
. ./lib.sh
mkdir sub
cat > p.gpr << 'EOF'
# RHIDE project 1
[project]
target = p
kind = unknown exe link
[options]
include_dir = sub
compiler_option = -DTEXT=\\"a\\"
[item]
source = a.c
target = a.o
kind = c object c
[item]
source = b.cc
target = b.o
kind = c++ object c++
[item]
source = sub/s.gpr
target = sub/s.a
kind = project library project
EOF
cat > sub/s.gpr << 'EOF'
# RHIDE project 1
[project]
target = s.a
kind = unknown library archive
[item]
source = c.c
target = c.o
kind = c object c
EOF
echo 'const char *s = TEXT;' > a.c
echo 'class A {}; A a;' > b.cc
echo 'int c;' > sub/c.c
"$bin/gpr2mak.exe" -c p.gpr || fail "gpr2mak -c"
python3 - << 'EOF' || fail "wrong compile_commands.json"
import json, os, subprocess
data = json.load(open('compile_commands.json'))
assert sorted(os.path.basename(e['file']) for e in data) == ['a.c', 'b.cc', 'c.c'], data
for e in data:
    assert os.path.exists(os.path.join(e['directory'], e['file'])), e
    subprocess.run(e['command'], shell=True, check=True, cwd=e['directory'])
EOF
