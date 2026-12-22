# RHIDE for current Linux (x86_64)

RHIDE is a text mode IDE for C, C++ and other GNU compilers that looks and
works like the Borland Turbo C++ IDE.

This is an **unofficial, modified fork** of RHIDE 1.5, released in February 2003
by its original author, **Robert Höhne** (<https://sourceforge.net/projects/rhide/>). The original author is not involved
in this fork. The unmodified 1.5 sources are tagged `rhide-1.5-orig`;
`git diff rhide-1.5-orig` shows every change.

## Building

    sudo apt install g++ make git gettext libncurses-dev libgpm-dev \
                     libpcre3-dev libbz2-dev zlib1g-dev texinfo
    ./build-linux.sh
    ./build-linux.sh install        # to ~/.local, or give another prefix

Without the `-dev` packages the script unpacks them into `deps/` itself on
Debian/Ubuntu. `texinfo` is only needed for the online help. The script
downloads and builds the two libraries RHIDE is based on, both maintained by
Salvador E. Tropea:

* [Turbo Vision](https://github.com/set-soft/tvision), with
  `patches/tvision-linux.patch` applied
* [setedit](https://github.com/set-soft/setedit), the editor

## Changes in 2026

* Builds as a 64 bit program with GCC 13 and current Turbo Vision and setedit.
* UTF-8 terminals: frames, symbols and keyboard input.
* Understands the messages of current GCC versions (`file:line:column:`, notes,
  source context). Before, any warning was taken as an error.
* Correct program exit codes and memory display, screen redraw after running a
  program, safe parallel `make`.
* The integrated debugger is optional (see below).

## Known limitations

* **No integrated debugger.** It needs GDB 5.x linked in, which is from 2002 and
  does not understand current executables. Use `gdb` separately. The code is
  still there and used if `configure` finds the GDB 5.x sources, but this has
  not been tested in this fork.
* The editor uses 8 bit characters. Files with non-ASCII UTF-8 text show two or
  three symbols for each such character, and new accented characters are saved as
  ISO-8859-1.
* Tested in a tmux terminal on Ubuntu 24.04, not on the bare Linux text console.

## License

GNU General Public License, version 2 or (at your option) any later version; see
`COPYING` and `COPYING.RH`. RHIDE is Copyright (C) 1996-2003 Robert Höhne. The
library in `librhuti/` can also be used without restrictions, see
`librhuti/COPYING.RHU`.
