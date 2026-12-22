# Apply the corrections suggested by GCC
. ./lib.sh
cat > a.c << 'EOF'
struct s { int color; };
int f(struct s *p)
{
	const char *ñ = "ñ€"; int año = p->colour + ñ[0];
	return año;
}
int g(void)
{
	return printf("x");
}
EOF
start a.c
key M-F9
see 'There were some errors' > /dev/null
for i in 1 2 3; do    # show it and apply it
  key S-F5 S-F5
done
see 'compiler suggested no' > /dev/null
key Enter F2
grep -q '"ñ€"; int año = p->color + ñ\[0\];$' a.c || { cat a.c; fail "wrong correction"; }
[ "$(grep -c '^#include <stdio.h>$' a.c)" = 1 ] || { cat a.c; fail "no include"; }
gcc -c a.c || fail "does not compile"

# not if the line was changed
sed -i 's/->color/->colour/' a.c
quit
start a.c
key M-F9
see '\[Shift\+F5' > /dev/null
key S-F5 End BSpace S-F5
see 'source was changed|The source was' > /dev/null
