# Stepping, evaluating, signals and the exit code of the program
. ./lib.sh
cat > t.c << 'EOF'
int add(int a, int b)
{
  int s = a + b;
  return s;
}
int main(void)
{
  int x = add(2, 3);
  int *p = 0;
  if (x == 5)
    x = 9;
  if (x == 6)
    *p = 1;
  return x;
}
EOF
start t.c
key F7
see 'I═|I─' > /dev/null
sleep 2
key F7; sleep 0.5
key C-F3
see 'add' > /dev/null
see 'main' > /dev/null
key Escape Escape
key C-F9
see 'xit.* 9' > /dev/null
