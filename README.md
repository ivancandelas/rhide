# RHIDE for current Linux (x86_64)

RHIDE is a text mode IDE for C, C++ and other GNU compilers that looks and
works like the Borland Turbo C++ IDE.

This is an **unofficial, modified fork** of RHIDE 1.5, released in February 2003.

* Original author: **Robert Höhne** (<https://sourceforge.net/projects/rhide/>).
  The original author is not involved in this fork.
* Author of this fork, 2026: **Ivan Candelas**.

The original 1.5 sources are tagged `rhide-1.5-orig`; `git diff rhide-1.5-orig`
shows every change. Only `conio.o`, a DJGPP (DOS) object file, was left out.

## Building

    sudo apt install g++ make git gettext gdb libncurses-dev libgpm-dev \
                     libpcre2-dev libbz2-dev zlib1g-dev texinfo
    ./build-linux.sh
    ./build-linux.sh install        # to ~/.local, or give another prefix

Without the `-dev` packages the script unpacks them into `deps/` itself on
Debian/Ubuntu. `texinfo` is only needed for the online help, `gdb` to debug.
Run it from the source with `build/rhide file.c` or `build/rhide project`. The script
downloads and builds the two libraries RHIDE is based on, both maintained by
Salvador E. Tropea:

* [Turbo Vision](https://github.com/set-soft/tvision), with
  `patches/tvision-linux.patch` applied
* [setedit](https://github.com/set-soft/setedit), the editor, with
  `patches/setedit-linux.patch` applied

## Changes in 2026

* Builds as a 64 bit program with GCC 13 and current Turbo Vision and setedit.
* The integrated debugger works again. It starts the `gdb` of the system
  as a separate program and uses its machine interface (GDB/MI), instead of
  needing the sources of GDB 5.x. Breakpoints, stepping, watches, call stack,
  evaluate, registers, disassembler, data and stack windows. Set `RHIDE_GDB` to
  use another `gdb`. `rhgdb`, the standalone debugger, is built too.
* UTF-8: frames, symbols, keyboard, and the files you edit (see below).
* Works in the Linux text console with UTF-8, not only in terminal emulators.
* Understands the messages of current GCC versions (`file:line:column:`, notes,
  source context). Before, any warning was taken as an error.
* The Spanish translation is complete for Linux. The twelve translations also work
  when running from `build/`.
* Project files are text, so they can be edited, compared and merged. Old binary
  ones are still read. When one is saved, it is first kept as `name.gpr.old`.
  `gpr2mak -t name.gpr` converts it without opening RHIDE. An original RHIDE can
  not read the new files.
* Project / Write compile_commands.json, or `gpr2mak -c name.gpr`, for clangd and
  other tools.
* The lists of options have the flags of current GCC versions (`-std=`,
  sanitizers, `-Wextra`...), and no longer the ones that were removed from it.
* Search / Apply suggested correction (Shift+F5) uses the corrections that GCC
  suggests: first it shows the next one, pressed again it changes the source.
* Copied text also goes to the clipboard of the system, with `wl-copy`, `xclip` or
  `xsel` if they are installed, or else with the OSC 52 sequence, which not all the
  terminals accept but works through ssh. What is pasted in the terminal is
  inserted as it is, without indenting it. Edit / Paste from system clipboard needs
  one of those programs.
* tmux, screen, alacritty, foot and wezterm have the same keys as xterm.
* PCRE 2 is used for regular expressions, new distributions don't have PCRE 1.
* Correct program exit codes and memory display, screen redraw after running a
  program, terminal colors restored on exit, safe parallel `make`.

Modified files say so at the top, except the project files (`.gpr`) and the
makefiles generated from them (`.mak`).

Run the tests with `tests/run.sh`. They also need `tmux` and `python3`.

## UTF-8 files

The editor still uses one byte for each character internally. Accented letters
and frames have their own code, and any other symbol of the file (`€`, `—`, `✓`)
gets a spare one, so it is shown correctly and saved unchanged.

* There is room for about 25 different symbols of that kind in one session. A
  file with more, such as one written in Greek or Russian, is shown as bytes after
  a warning, and it is saved without changes.
* Characters that use two columns (Chinese, Japanese, emoji) or none
  (combining accents) are shown as `?`, but saved correctly.
* Files that are not UTF-8, for example ISO-8859-1, keep their encoding.

## Known limitations

* Tested only on Ubuntu 24.04: in tmux, and in the text console of a virtual
  machine. Other terminals and distributions should work, but were not tried.
* Files with DOS line ends are saved with Unix ones.
* Hardware watchpoints and remote debugging have no interface.
* The DOS and Windows versions of the original were not tested, and the debugger
  is now for Unix only.

## License

GNU General Public License, version 2 or (at your option) any later version; see
`COPYING` and `COPYING.RH`. RHIDE is Copyright (C) 1996-2003 Robert Höhne,
and the changes of this fork are Copyright (C) 2026 Ivan Candelas. The
library in `librhuti/` can also be used without restrictions, see
`librhuti/COPYING.RHU`.
