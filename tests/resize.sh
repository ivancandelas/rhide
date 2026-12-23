# Changes of the size of the terminal, also to more than 255 columns
. ./lib.sh
seq -f 'int line%.0f;' 1 300 > a.c
start a.c

for size in "256 50" "300 70" "80 24" "255 60"; do
  $mux resize-window -x "${size% *}" -y "${size#* }"
  sleep 1
  screen | grep -q 'EXIT=' && fail "finished at $size"
  # the frame of the editor must use all the columns
  width=$(screen | LC_ALL=C.UTF-8 awk '/^╚/ { print length($0) }')
  [ "$width" = "${size% *}" ] || fail "the window has $width columns at $size"
done
quit

# Many changes together, like a window manager that animates them
python3 - "$bin/idegc.exe" << 'EOF' || fail "died in a burst of changes"
import fcntl, os, pty, random, select, struct, sys, termios, time

def size(w, h):
    fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack('4H', h, w, 0, 0))

def drain(seconds):
    end = time.time() + seconds
    while time.time() < end:
        if select.select([fd], [], [], max(0, end - time.time()))[0]:
            if b'\x1b[6n' in os.read(fd, 65536):
                os.write(fd, b'\x1b[1;1R')

random.seed(1)
pid, fd = pty.fork()
if pid == 0:
    for name in 'DISPLAY', 'WAYLAND_DISPLAY', 'LC_ALL', 'LANGUAGE':
        os.environ.pop(name, None)
    os.environ.update(HOME=os.getcwd(), TERM='xterm-256color', LANG='C.UTF-8')
    time.sleep(0.3)
    os.execv(sys.argv[1], [sys.argv[1], 'a.c'])
try:
    size(80, 24)
    drain(3)
    end = time.time() + 12
    while time.time() < end:
        for i in range(random.randint(1, 12)):
            size(random.randint(40, 300), random.randint(10, 90))
            drain(random.choice([0, 0.0005, 0.002, 0.005]))
        os.write(fd, random.choice([b'\x1b[6~', b'\x1b[5~', b'\x1b[B']))
        drain(random.choice([0.001, 0.01, 0.03]))
    drain(1)
except OSError:
    sys.exit(1)
os.kill(pid, 9)
os.waitpid(pid, 0)
EOF
