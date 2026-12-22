# Create a project in the IDE, build it and open it again
. ./lib.sh
printf '#include <iostream>\nint add(int,int);\nint main()\n{\n  std::cout << add(2,3) << std::endl;\n}\n' > a.cc
printf 'int add(int a,int b)\n{\n  return a+b;\n}\n' > b.cc
start demo
for f in a.cc b.cc; do key IC; text $f; key Enter Escape Escape; done
see 'b\.cc' > /dev/null
key F9
for i in $(seq 50); do [ -x demo ] && break; sleep 0.2; done
[ "$(./demo)" = 5 ] || fail "the program was not built"
sleep 1
key M-p; text o
[ -s compile_commands.json ] || fail "no compile_commands.json"
quit
[ "$(grep -c '^source = ' demo.gpr)" = 2 ] || fail "wrong project file"
cp demo.gpr before
start demo
see 'b\.cc' > /dev/null
quit
diff before demo.gpr || fail "the project changed without need"
