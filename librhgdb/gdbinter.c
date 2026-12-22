/* Copyright (C) 1996-2001 Robert Hoehne, see COPYING.RH for details */
/* Copyright (C) 2026 Ivan Candelas */
/* This file is part of RHIDE. */
/* Modified in 2026 for the x86_64 Linux port, see README.md */
/*
  Interface to GDB.

  RHIDE was linked with the GDB 5 sources. Now it starts the installed gdb as
  a separate process and talks to it with the GDB machine interface (MI), so
  it understands the programs made by the current compilers.

  The commands sent by the rest of this library are the usual console
  commands of GDB, the answers which matter are taken from the MI records.
*/
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <librhgdb.h>
#include <rhgdbint.h>
#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

int breakpoint_created = 0;
int last_breakpoint_number = 0;
int last_breakpoint_line = 0;
char *last_breakpoint_file = NULL;
unsigned long last_breakpoint_address = 0;
int invalid_line = 0;
int reset_command = 0;
int switch_to_user = 1;
unsigned long stop_pc = 0;

static int user_screen_shown = 0;

/* ---------------------------- text buffers ---------------------------- */

typedef struct
{
  char *text;
  size_t len, size;
}
textbuf;

static void
tb_add(textbuf * t, const char *s, size_t len)
{
  if (t->len + len + 1 > t->size)
  {
    t->size = (t->len + len + 1) * 2;
    t->text = (char *) realloc(t->text, t->size);
    if (!t->text)
      abort();
  }
  memcpy(t->text + t->len, s, len);
  t->len += len;
  t->text[t->len] = 0;
}

static textbuf out_buf, err_buf;
static char empty_text[1];
char *gdb_output_buffer = empty_text;
char *gdb_error_buffer = empty_text;

static void
clear_text(textbuf * t, char **buffer)
{
  t->len = 0;
  tb_add(t, "", 0);
  *buffer = t->text;
}

void
reset_gdb_output()
{
  clear_text(&out_buf, &gdb_output_buffer);
}

void
reset_gdb_error()
{
  clear_text(&err_buf, &gdb_error_buffer);
}

static int
utf8_locale()
{
  static int cached = -1;

  if (cached < 0)
  {
    const char *l = getenv("LC_ALL");

    if (!l || !*l)
      l = getenv("LC_CTYPE");
    if (!l || !*l)
      l = getenv("LANG");
    l = l ? strchr(l, '.') : NULL;
    cached = l && (!strncasecmp(l, ".UTF-8", 6) || !strncasecmp(l, ".UTF8", 5));
  }
  return cached;
}

void
utf8_to_latin1(char *s)
{
  unsigned char *from = (unsigned char *) s, *to = from;

  if (!utf8_locale())
    return;
  while (*from)
  {
    if ((*from == 0xC2 || *from == 0xC3) && (from[1] & 0xC0) == 0x80)
    {
      *to++ = ((*from & 3) << 6) | (from[1] & 0x3F);
      from += 2;
    }
    else
      *to++ = *from++;
  }
  *to = 0;
}

/* ------------------------- parsing MI records ------------------------- */

/* s points to the opening quote. Returns the position after the closing one
   and stores the decoded text, if wanted */
static const char *
mi_cstring(const char *s, char **result)
{
  char *to = NULL;

  if (result)
    *result = to = (char *) malloc(strlen(s) + 1);
  s++;
  while (*s && *s != '"')
  {
    int c = (unsigned char) *s++;

    if (c == '\\' && *s)
    {
      c = (unsigned char) *s++;
      switch (c)
      {
        case 'n':
          c = '\n';
          break;
        case 't':
          c = '\t';
          break;
        case 'r':
          c = '\r';
          break;
        case 'a':
          c = '\a';
          break;
        case 'b':
          c = '\b';
          break;
        case 'f':
          c = '\f';
          break;
        case 'v':
          c = '\v';
          break;
        case 'e':
          c = 27;
          break;
        default:
          if (c >= '0' && c <= '7')
          {
            int digits = 1;

            c -= '0';
            while (digits++ < 3 && *s >= '0' && *s <= '7')
              c = c * 8 + *s++ - '0';
          }
          break;
      }
    }
    if (to && c)
      *to++ = c;
  }
  if (to)
    *to = 0;
  return *s ? s + 1 : s;
}

const char *
mi_value(const char *s, const char *end, const char *name)
{
  size_t len = strlen(name);
  int start = 1;                /* at the start of a name */

  while (s && *s && (!end || s < end))
  {
    if (*s == '"')
    {
      s = mi_cstring(s, NULL);
      start = 0;
      continue;
    }
    if (start && strncmp(s, name, len) == 0 && s[len] == '=')
      return s + len + 1;
    start = *s == ',' || *s == '{' || *s == '[';
    s++;
  }
  return NULL;
}

char *
mi_string(const char *s, const char *end, const char *name)
{
  char *result;

  s = mi_value(s, end, name);
  if (!s || *s != '"')
    return NULL;
  mi_cstring(s, &result);
  return result;
}

const char *
mi_tuple(const char *s, const char **end)
{
  const char *start;
  int depth = 0;

  while (s && *s && *s != '{' && *s != ']')
    s = *s == '"' ? mi_cstring(s, NULL) : s + 1;
  if (!s || *s != '{')
    return NULL;
  start = s;
  while (*s)
  {
    if (*s == '"')
    {
      s = mi_cstring(s, NULL);
      continue;
    }
    if (*s == '{' || *s == '[')
      depth++;
    else if ((*s == '}' || *s == ']') && --depth == 0)
    {
      *end = s + 1;
      return start;
    }
    s++;
  }
  return NULL;
}

static unsigned long
mi_number(const char *s, const char *end, const char *name, int base)
{
  char *val = mi_string(s, end, name);
  unsigned long ret = val ? strtoul(val, NULL, base) : 0;

  free(val);
  return ret;
}

/* -------------------------- the GDB process --------------------------- */

static int gdb_fd = -1;
static pid_t gdb_pid = 0;
static int inferior = 0;        /* pid of the debugged program */
static char *version_text = NULL;

static char rbuf[4096];
static int rpos = 0, rlen = 0;
static textbuf line_buf;        /* the last line read */
static textbuf result_buf;      /* the last result record, without the ^ */
static textbuf stop_buf;        /* the *stopped record, empty if none */
static int running;

int
_inferior_pid()
{
  return inferior;
}

static void
gdb_died()
{
  if (gdb_fd >= 0)
    close(gdb_fd);
  gdb_fd = -1;
  rpos = rlen = 0;
  inferior = 0;
  running = 0;
  if (gdb_pid > 0)
  {
    kill(gdb_pid, SIGKILL);
    waitpid(gdb_pid, NULL, 0);
  }
  gdb_pid = 0;
  _progname = NULL;
}

/* Ctrl-C while the program runs: stop the program, not the IDE */
static void
interrupt_inferior(int sig __attribute__ ((unused)))
{
  int save = errno;

  if (inferior > 0)
    kill(inferior, SIGINT);
  errno = save;
}

static int
read_line()
{
  line_buf.len = 0;
  for (;;)
  {
    char *nl;
    int n;

    if (rpos >= rlen)
    {
      rpos = 0;
      do
        rlen = read(gdb_fd, rbuf, sizeof(rbuf));
      while (rlen < 0 && errno == EINTR);
      if (rlen <= 0)
      {
        rlen = 0;
        gdb_died();
        return 0;
      }
    }
    nl = (char *) memchr(rbuf + rpos, '\n', rlen - rpos);
    n = nl ? nl - (rbuf + rpos) : rlen - rpos;
    tb_add(&line_buf, rbuf + rpos, n);
    rpos += n;
    if (nl)
    {
      rpos++;
      if (line_buf.len && line_buf.text[line_buf.len - 1] == '\r')
        line_buf.text[--line_buf.len] = 0;
      return 1;
    }
  }
}

static int
send_line(const char *s)
{
  size_t len = strlen(s);

  while (len > 0)
  {
    ssize_t n = send(gdb_fd, s, len, MSG_NOSIGNAL);

    if (n < 0 && errno == EINTR)
      continue;
    if (n <= 0)
    {
      gdb_died();
      return 0;
    }
    s += n;
    len -= n;
  }
  return 1;
}

static void
note_breakpoint(const char *rec, int created)
{
  char *num = mi_string(rec, NULL, "number");
  char *addr = mi_string(rec, NULL, "addr");
  const char *p = rec;
  unsigned long address = 0;

  /* a breakpoint with several locations has the addresses in a list */
  if (addr && strncmp(addr, "0x", 2) != 0)
  {
    const char *e;

    p = mi_value(rec, NULL, "locations");
    if (!p)                     /* older versions of MI */
    {
      p = mi_tuple(rec, &e);
      p = p ? e : rec;
    }
    free(addr);
    addr = mi_string(p, NULL, "addr");
  }
  if (addr)
    address = strtoul(addr, NULL, 16);
  if (num && !created)
    UpdateBreakAddress(atoi(num), address);
  else if (num)
  {
    char *loc = mi_string(rec, NULL, "original-location");
    char *colon = loc ? strrchr(loc, ':') : NULL;

    breakpoint_created = 1;
    last_breakpoint_number = atoi(num);
    last_breakpoint_address = address;
    last_breakpoint_line = mi_number(p, NULL, "line", 10);
    free(last_breakpoint_file);
    last_breakpoint_file = mi_string(p, NULL, "file");
    /* GDB moves the breakpoint if there is no code for the line */
    invalid_line = colon && isdigit((unsigned char) colon[1]) &&
      atoi(colon + 1) != last_breakpoint_line;
    free(loc);
  }
  free(num);
  free(addr);
}

/* Reads up to the next prompt. Returns 0 if GDB is gone */
static int
read_until_prompt()
{
  for (;;)
  {
    char *l;

    if (!read_line())
      return 0;
    l = line_buf.text;
    if (strncmp(l, "(gdb)", 5) == 0)
      return 1;
    switch (*l)
    {
      case '~':
      case '&':
        {
          char *text;

          mi_cstring(l + 1, &text);
          if (*l == '~')
          {
            tb_add(&out_buf, text, strlen(text));
            gdb_output_buffer = out_buf.text;
          }
          else
          {
            tb_add(&err_buf, text, strlen(text));
            gdb_error_buffer = err_buf.text;
          }
          free(text);
        }
        break;
      case '^':
        result_buf.len = 0;
        tb_add(&result_buf, l + 1, line_buf.len - 1);
        running = strncmp(l, "^running", 8) == 0;
        break;
      case '*':
        if (strncmp(l, "*stopped", 8) == 0)
        {
          stop_buf.len = 0;
          tb_add(&stop_buf, l + 1, line_buf.len - 1);
          running = 0;
        }
        break;
      case '=':
        if (strncmp(l, "=breakpoint-created", 19) == 0)
          note_breakpoint(l, 1);
        else if (strncmp(l, "=breakpoint-modified", 20) == 0)
          note_breakpoint(l, 0);
        else if (strncmp(l, "=thread-group-started", 21) == 0)
          inferior = mi_number(l, NULL, "pid", 10);
        else if (strncmp(l, "=thread-group-exited", 20) == 0)
          inferior = 0;
        break;
    }
  }
}

/* Sends the line and waits for the result and, if the program was started,
   until it stops */
static int
execute(const char *command)
{
  struct sigaction sa, old_int, old_quit;
  int ok, changed = 0;

  running = 0;
  result_buf.len = stop_buf.len = 0;
  tb_add(&result_buf, "", 0);
  tb_add(&stop_buf, "", 0);
  ok = send_line(command) && send_line("\n") && read_until_prompt();
  if (ok && running)
  {
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = interrupt_inferior;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, &old_int);
    sigaction(SIGQUIT, &sa, &old_quit);
    changed = 1;
  }
  while (ok && running)
    ok = read_until_prompt();
  if (changed)
  {
    sigaction(SIGINT, &old_int, NULL);
    sigaction(SIGQUIT, &old_quit, NULL);
  }
  return ok;
}

const char *
mi_command(const char *fmt, ...)
{
  va_list va;
  char *cmd;
  int n;

  if (!start_gdb())
    return NULL;
  va_start(va, fmt);
  n = vasprintf(&cmd, fmt, va);
  va_end(va);
  if (n < 0)
    return NULL;
  n = execute(cmd);
  free(cmd);
  if (!n || strncmp(result_buf.text, "done", 4) != 0)
    return NULL;
  return result_buf.text;
}

/* Wraps a console command. It must be one line */
static char *
console_command(const char *command)
{
  char *ret = (char *) malloc(strlen(command) * 2 + 40), *to;

  strcpy(ret, "-interpreter-exec console \"");
  to = ret + strlen(ret);
  for (; *command; command++)
  {
    if (*command == '"' || *command == '\\')
      *to++ = '\\';
    *to++ = *command == '\n' ? ' ' : *command;
  }
  strcpy(to, "\"");
  return ret;
}

/* These are changed for GDB, the debugged program gets the original ones:
   the messages must be in English to be understood, the shell is used by
   GDB to start the program and the others are set by GDB */
static const char *const changed_env[] =
  { "LANGUAGE", "SHELL", "LINES", "COLUMNS" };

int
start_gdb()
{
  static const char *const setup[] = {
    "set confirm off", "set width 0", "set height 0", "set pagination off",
    "set debuginfod enabled off", "set print null-stop", "set print vtbl on",
    "set unwindonsignal on", "set breakpoint pending off",
    "set disassemble-next-line off", "set style enabled off"
  };
  int fds[2];
  unsigned i;

  if (gdb_fd >= 0)
    return 1;
  if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, fds) != 0)
    return 0;
  gdb_pid = fork();
  if (gdb_pid < 0)
  {
    close(fds[0]);
    close(fds[1]);
    gdb_pid = 0;
    return 0;
  }
  if (gdb_pid == 0)
  {
    const char *gdb = getenv("RHIDE_GDB");

    /* its own session: Ctrl-C and the terminal are for the program */
    setsid();
    signal(SIGINT, SIG_DFL);
    signal(SIGQUIT, SIG_DFL);
    signal(SIGTSTP, SIG_DFL);
    signal(SIGTTOU, SIG_DFL);
    signal(SIGWINCH, SIG_DFL);
    dup2(fds[1], 0);
    dup2(fds[1], 1);
    if (!freopen("/dev/null", "w", stderr))
      _exit(127);
    setenv("LANGUAGE", "en", 1);
    setenv("SHELL", "/bin/sh", 1);
    if (!gdb || !*gdb)
      gdb = "gdb";
    execlp(gdb, gdb, "--interpreter=mi2", "-nx", "-q", (char *) NULL);
    _exit(127);
  }
  close(fds[1]);
  gdb_fd = fds[0];
  if (!read_until_prompt())
    return 0;
  for (i = 0; i < sizeof(setup) / sizeof(setup[0]); i++)
  {
    char *c = console_command(setup[i]);

    if (!execute(c))
    {
      free(c);
      return 0;
    }
    free(c);
  }
  for (i = 0; i < sizeof(changed_env) / sizeof(changed_env[0]); i++)
  {
    const char *val = getenv(changed_env[i]);
    char *c, *cmd;

    if (asprintf(&cmd, val ? "set environment %s %s" : "unset environment %s",
                 changed_env[i], val) < 0)
      continue;
    c = console_command(cmd);
    free(cmd);
    execute(c);
    free(c);
  }
  reset_gdb_output();
  reset_gdb_error();
  return gdb_fd >= 0;
}

const char *
gdb_version()
{
  if (!version_text)
  {
    char *nl;

    if (!start_gdb())
      return "GDB (not found)";
    Command("show version", 0);
    nl = strchr(gdb_output_buffer, '\n');
    version_text = strndup(gdb_output_buffer,
                           nl ? nl - gdb_output_buffer : 60);
  }
  return version_text;
}

/* ------------------------- running the program ------------------------ */

static char *program_args = NULL;

/* The program uses the terminal (or the files) of the IDE. The redirections
   given by the user are after ours, so they are the ones used */
static void
send_arguments()
{
  static const char *const op[3] = { "<", ">>", "2>>" };
  textbuf t = { NULL, 0, 0 };
  char *c;
  int fd;

  tb_add(&t, "set args", 8);
  for (fd = 0; fd < 3; fd++)
  {
    char link[40], name[4096], *p;
    int len;

    sprintf(link, "/proc/self/fd/%d", fd);
    len = readlink(link, name, sizeof(name) - 1);
    if (len <= 0)
      continue;
    name[len] = 0;
    if (*name != '/')           /* pipe:[...] */
      strcpy(name, "/dev/null");
    tb_add(&t, " ", 1);
    tb_add(&t, op[fd], strlen(op[fd]));
    tb_add(&t, "'", 1);
    for (p = name; *p; p++)
      if (*p == '\'')
        tb_add(&t, "'\\''", 4);
      else
        tb_add(&t, p, 1);
    tb_add(&t, "'", 1);
  }
  if (program_args)
    tb_add(&t, program_args, strlen(program_args));
  c = console_command(t.text);
  execute(c);
  free(c);
  free(t.text);
}

static void
show_stop_position(int by_signal)
{
  char *file = NULL, *fullname = NULL;
  int line = 0;
  const char *frame = mi_value(stop_buf.text, NULL, "frame");

  if (frame)
  {
    stop_pc = mi_number(frame, NULL, "addr", 16);
    file = mi_string(frame, NULL, "file");
    fullname = mi_string(frame, NULL, "fullname");
    line = mi_number(frame, NULL, "line", 10);
  }
  if (by_signal && (!fullname || access(fullname, R_OK) != 0))
  {
    /* stopped inside of a library: show who has called it */
    const char *s = mi_command("-stack-list-frames 0 50"), *e;
    char *found = NULL;

    for (s = mi_value(s, NULL, "stack"); (s = mi_tuple(s, &e)); s = e)
    {
      char *full = mi_string(s, e, "fullname");

      if (full && access(full, R_OK) == 0)
      {
        free(file);
        free(fullname);
        file = mi_string(s, e, "file");
        fullname = full;
        line = mi_number(s, e, "line", 10);
        found = mi_string(s, e, "level");
        break;
      }
      free(full);
    }
    if (found)
    {
      mi_command("-stack-select-frame %s", found);
      free(found);
    }
  }
  _select_source_line(file, line, NULL, fullname);
  free(file);
  free(fullname);
}

static void
program_stopped()
{
  char *reason = mi_string(stop_buf.text, NULL, "reason");
  char *name = mi_string(stop_buf.text, NULL, "signal-name");
  char *meaning = mi_string(stop_buf.text, NULL, "signal-meaning");

  if (!reason)
    reason = strdup("");
  if (strncmp(reason, "exited", 6) != 0)
  {
    int by_signal = strcmp(reason, "signal-received") == 0;

    init_started();
    ShowDebuggerScreen();
    if (by_signal)
    {
      char text[200];

      snprintf(text, sizeof(text), "%s, %s", name ? name : "?",
               meaning ? meaning : "");
      _UserWarning(WARN_SIGNALED, text);
      force_disassembler_window = 1;
    }
    if (!reset_command)
      show_stop_position(by_signal);
  }
  else
  {
    int code = mi_number(stop_buf.text, NULL, "exit-code", 8);

    inferior = 0;
    ShowDebuggerScreen();
    DeleteBreakPoints();
    if (strcmp(reason, "exited-signalled") == 0)
    {
      char text[200];

      snprintf(text, sizeof(text), "%s, %s", name ? name : "?",
               meaning ? meaning : "");
      _UserWarning(WARN_SIGNALED, text);
      clear_started();
      __BreakSession();
    }
    else
      __EndSession(code);
  }
  free(reason);
  free(name);
  free(meaning);
}

/* After the end of main there is only the startup code of the C library */
static int
in_startup_code()
{
  char *reason = mi_string(stop_buf.text, NULL, "reason");
  char *func = mi_string(stop_buf.text, NULL, "func");
  int ret = reason && func &&
    (strcmp(reason, "end-stepping-range") == 0 ||
     strcmp(reason, "function-finished") == 0) &&
    strncmp(func, "__libc_start", 12) == 0;

  free(reason);
  free(func);
  return ret;
}

static void
gdb_failed()
{
  /* GDB is gone, and the program with it */
  ShowDebuggerScreen();
  DeleteBreakPoints();
  clear_started();
  __BreakSession();
}

void
handle_gdb_command(const char *command)
{
  static int is_step;
  char *c;
  int had_program = inferior;

  breakpoint_created = 0;
  invalid_line = 0;
  if (!start_gdb())
    return;
  if (strncmp(command, "set args", 8) == 0)
  {
    free(program_args);
    program_args = strdup(command + 8);
    return;
  }
  if (strcmp(command, "run") == 0)
  {
    send_arguments();
    reset_gdb_output();
  }
  is_step = !strncmp(command, "step", 4) || !strncmp(command, "next", 4) ||
    !strcmp(command, "finish");
  if (is_step || !strcmp(command, "continue"))
    ShowUserScreen();
  c = console_command(command);
  if (!execute(c))
  {
    free(c);
    if (had_program)
      gdb_failed();
    return;
  }
  free(c);
  if (is_step && stop_buf.len && in_startup_code())
  {
    if (!execute("-exec-continue"))
    {
      gdb_failed();
      return;
    }
  }
  if (stop_buf.len)
    program_stopped();
  else if (!inferior && (had_program || !strcmp(command, "run")) &&
           strcmp(command, "kill") != 0)
  {
    /* it could not be started */
    ShowDebuggerScreen();
    if (*gdb_error_buffer)
      _UserWarning(WARN_GDB_MESSAGE, gdb_error_buffer);
    DeleteBreakPoints();
    clear_started();
    __BreakSession();
  }
}

/* ------------------------------- memory ------------------------------- */

#define CHUNK 4096

int
target_read_memory(unsigned long addr, char *mem, int len)
{
  while (len > 0)
  {
    int n = len > CHUNK ? CHUNK : len, i;
    const char *r = mi_command("-data-read-memory-bytes 0x%lx %d", addr, n);
    char *hex = r ? mi_string(r, NULL, "contents") : NULL;

    if (!hex || (int) strlen(hex) < 2 * n)
    {
      free(hex);
      return 1;
    }
    for (i = 0; i < n; i++)
    {
      unsigned v;

      sscanf(hex + 2 * i, "%2x", &v);
      mem[i] = v;
    }
    free(hex);
    addr += n;
    mem += n;
    len -= n;
  }
  return 0;
}

int
target_write_memory(unsigned long addr, char *mem, int len)
{
  char hex[2 * CHUNK + 1];

  while (len > 0)
  {
    int n = len > CHUNK ? CHUNK : len, i;

    for (i = 0; i < n; i++)
      sprintf(hex + 2 * i, "%02x", (unsigned char) mem[i]);
    if (!mi_command("-data-write-memory-bytes 0x%lx %s", addr, hex))
      return 1;
    addr += n;
    mem += n;
    len -= n;
  }
  return 0;
}

/* ------------------------------- others ------------------------------- */

char *
SourceForMain(int *line, char **dirname)
{
  static char *file = NULL;
  char command[300];
  const char *r;

  *dirname = NULL;
  *line = 0;
  free(file);
  file = NULL;
  snprintf(command, sizeof(command), "info line %s", _GetMainFunction());
  Command(command, 0);
  if (sscanf(gdb_output_buffer, "Line %d of ", line) != 1)
    return NULL;
  snprintf(command, sizeof(command), "list %s", _GetMainFunction());
  Command(command, 0);
  r = mi_command("-file-list-exec-source-file");
  if (r)
    file = mi_string(r, NULL, "fullname");
  return file;
}

void
__StartSession()
{
  _StartSession();
}

void
__BreakSession()
{
  _BreakSession();
}

void
__EndSession(int exit_code)
{
  clear_started();
  _EndSession(exit_code);
}

/* The program can change the terminal modes, keep them while the IDE uses
   the terminal */
static struct termios program_modes;
static int have_program_modes = 0;

void
ShowDebuggerScreen()
{
  if (user_screen_shown)
  {
    have_program_modes = inferior && tcgetattr(0, &program_modes) == 0;
    user_screen_shown = 0;
    _DebuggerScreen();
  }
}

void
ShowUserScreen()
{
  if (switch_to_user && !user_screen_shown)
  {
    _UserScreen();
    if (have_program_modes && inferior)
      tcsetattr(0, TCSADRAIN, &program_modes);
    user_screen_shown = 1;
  }
}
