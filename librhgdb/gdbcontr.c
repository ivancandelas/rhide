/* Copyright (C) 1996-2001 Robert H”hne, see COPYING.RH for details */
/* This file is part of RHIDE. */
/* Modified in 2026 for the machine interface of GDB, see gdbinter.c */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <librhgdb.h>
#include <rhgdbint.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define TBREAK win31?"thbreak":"tbreak"

static
int _debugger_started = 0;
int debugger_started()
{
  return _debugger_started;
}

void init_started()
{
  _debugger_started = _inferior_pid();
}

void clear_started()
{
  _debugger_started = 0;
}

int init_count = 0;

void (*post_command_hook) (void) = 0;

static int in_command = 0;

int verbose_gdb_commands = 0;

int call_reset = 0;

int force_disassembler_window = 0;

extern void registers_changed();

static void (*PostCommandHook) (void) = 0;

void
Command(const char *x, int call_hook)
{
  in_command++;
  reset_gdb_output();
  reset_gdb_error();
  if (verbose_gdb_commands)
  {
    char *copy = (char *) malloc(strlen(x) + 30);

    sprintf(copy, "executing command: %s\n", x);
    _UpdateGDBOutWin(copy);
    free(copy);
  }
  /* what is not a question can change the registers */
  if (strncmp(x, "x/", 2) != 0 && strncmp(x, "info ", 5) != 0)
    registers_changed();
  handle_gdb_command(x);
  _UpdateGDBOutWin(gdb_error_buffer);
  _UpdateGDBOutWin(gdb_output_buffer);
  init_started();
  if (in_command == 1 && call_hook && post_command_hook)
    post_command_hook();
  in_command--;
  if (!in_command && call_reset)
  {
    call_reset = 0;
    in_command++;
    ResetDebugger();
    in_command--;
  }
  if (PostCommandHook)
  {
    PostCommandHook();
    PostCommandHook = 0;
  }
}

static void
set_source_directories(char **SrcDirs, int count)
{
  int i;

  Command("directory", 0);
  for (i = 0; SrcDirs && i < count; i++)
  {
    char *command = (char *) malloc(strlen(SrcDirs[i]) + 20);

    sprintf(command, "directory %s", SrcDirs[i]);
    Command(command, 0);
    free(command);
  }
}

char *_progname = NULL;
static time_t _progtime = 0;

static void
cmdcat(char **command, const char *str, int *maxlen)
{
  int len = strlen(*command) + strlen(str);

  if (len >= *maxlen)
  {
    *maxlen = 3 * len / 2 + 128;
    *command = realloc(*command, *maxlen);
    if (*command == 0)
      abort();
  }
  strcat(*command, str);
}

static int
INIT()
{
  static char gdbVersionShown = 0;
  char *command, *progname;
  int i, cmdlen = 512;
  char **argv;
  int argc;
  char **srcdirs;
  int srccount;
  struct stat st;

  _InitGDBOutWin();
  if (!start_gdb())
  {
    _UserWarning(WARN_NO_GDB);
    init_count = 0;
    return 0;
  }
  command = malloc(cmdlen);
  if (!command)
    abort();
  /*
     Show GDB version and copyright notice in GDB output window
     (of course if such is enabled). But do this only once.
     It's rather well hidden though
   */
  if (!gdbVersionShown)
  {
    Command("show version", 0);
    gdbVersionShown = 1;
  }

  /*
     Change gdb's internal current_directory. This is absolutely
     needed in the case the app has changed the directory
   */
  strcpy(command, "cd ");
  if (getcwd(command + 3, 512 - 3))
    Command(command, 0);
  init_count++;
  progname = _GetProgName();
  if (!progname)
  {
    _UserWarning(WARN_NOPROGRAM);
    init_count = 0;
    free(command);
    return 0;
  }
  if (stat(progname, &st) != 0)
  {
    _UserWarning(WARN_NOPROGRAM_FOUND);
    init_count = 0;
    free(command);
    return 0;
  }
  if (!_progname || _progtime != st.st_mtime
      || strcmp(progname, _progname) != 0)
  {
    *command = 0;
    cmdcat(&command, "file \"", &cmdlen);
    cmdcat(&command, progname, &cmdlen);
    cmdcat(&command, "\"", &cmdlen);
    Command(command, 0);
    if (strstr(gdb_output_buffer, "No debugging symbols found")
        || strstr(gdb_error_buffer, "not in executable format"))
    {
      _UserWarning(WARN_NOSYMBOLS);
      init_count = 0;
      _progname = NULL;
      free(command);
      return 0;
    }
    _progtime = st.st_mtime;
    _progname = strdup(progname);
  }
  srcdirs = _GetSourceDirectories(&srccount);
  set_source_directories(srcdirs, srccount);
  argv = _GetProgramArguments(&argc);
  *command = 0;
  if (argv && argc > 0)
  {
    cmdcat(&command, "set args", &cmdlen);
    for (i = 0; i < argc; i++)
    {
      cmdcat(&command, " ", &cmdlen);
      if (strchr(argv[i], ' ') != NULL)
      {
        /*
           the arg must be quoted. What quote should be used " or ' ??
           I'm using " 
         */
        cmdcat(&command, "\"", &cmdlen);
        cmdcat(&command, argv[i], &cmdlen);
        cmdcat(&command, "\"", &cmdlen);
      }
      else
        cmdcat(&command, argv[i], &cmdlen);
    }
    Command(command, 0);
  }
  else
  {
    Command("set args", 0);
  }
  SetBreakPoints();
  free(command);
  return 1;
}

void
GoToAddress(unsigned long address)
{
  char command[256], *run;

  if (!_DoMake())
    return;
  if (!debugger_started())
  {
    run = "run";
    if (!INIT())
      return;
    __StartSession();
    ShowUserScreen();
  }
  else
  {
    run = "continue";
  }
  sprintf(command, "%s *0x%lx", TBREAK, address);
  Command(command, 0);
  COMMAND(run);
  sprintf(command, "delete %d", last_breakpoint_number);
  Command(command, 0);
  ShowDebuggerScreen();
}

void
GoToLine(char *fname, int line)
{
  char command[1024], *run;
  int no_found = 0;

  if (!_DoMake())
    return;
  if (!debugger_started())
  {
    run = "run";
    if (!INIT())
      return;
    __StartSession();
    ShowUserScreen();
  }
  else
  {
    run = "continue";
  }
  snprintf(command, sizeof(command), "%s %s:%d", TBREAK, Bname(fname), line);
  Command(command, 0);
  if (invalid_line || (no_found = breakpoint_created) == 0)
  {
    if (no_found != 0)
    {
      sprintf(command, "delete %d", last_breakpoint_number);
      Command(command, 0);
    }
    ShowDebuggerScreen();
    _UserWarning(WARN_NOCODE);
    if (!debugger_started())
    {
      DeleteBreakPoints();
      __BreakSession();
    }
  }
  else
  {
    COMMAND(run);
    sprintf(command, "delete %d", last_breakpoint_number);
    Command(command, 0);
    ShowDebuggerScreen();
  }
}

static void
step(char *cmd)
{
  if (!_DoMake())
    return;
  if (!debugger_started())
  {
    char command[100];

    if (!INIT())
      return;
    __StartSession();
    ShowUserScreen();
    strcpy(command, TBREAK);
    strcat(command, " ");
    strcat(command, _GetMainFunction());
    Command(command, 0);
    COMMAND("run");
  }
  else
  {
    COMMAND(cmd);
  }
  ShowDebuggerScreen();
}

void
Step()
{
  step("next");
}

void
Step_i()
{
  step("nexti");
}

static void
trace(char *cmd)
{
  if (!_DoMake())
    return;
  if (!debugger_started())
  {
    char command[100];

    if (!INIT())
      return;
    __StartSession();
    ShowUserScreen();
    strcpy(command, TBREAK);
    strcat(command, " ");
    strcat(command, _GetMainFunction());
    Command(command, 0);
    COMMAND("run");
  }
  else
  {
    COMMAND(cmd);
  }
  ShowDebuggerScreen();
}

void
Trace()
{
  trace("step");
}

void
Trace_i()
{
  trace("stepi");
}

void
reset_debugger()
{
  /* it can be used while another command waits for an answer */
  call_reset = 0;
  reset_command++;
  DeleteBreakPoints();
  __BreakSession();
  COMMAND("kill");
  clear_started();
  reset_command--;
}

void
ResetDebugger()
{
  call_reset = 0;
#if 1
  if (debugger_started() || _inferior_pid())
#endif
    reset_debugger();
  else
    DeleteBreakPoints();
}

void
ClearSymbols()
{
  if (debugger_started() || _inferior_pid())
    ResetDebugger();
  if (init_count > 0)
    Command("file", 0);
  _progname = NULL;
}

void
Continue()
{
  if (!_DoMake())
    return;
  if (!debugger_started())
  {
    if (!INIT())
      return;
    __StartSession();
    ShowUserScreen();
    COMMAND("run");
  }
  else
  {
    COMMAND("continue");
  }
  ShowDebuggerScreen();
}

int
InitRHGDB()
{
  if (debugger_started())
    reset_debugger();
  return INIT();
}


void
SetPostCommandHook(void (*hook) (void))
{
  if (in_command > 0)
    PostCommandHook = hook;
}

