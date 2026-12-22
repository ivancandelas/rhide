/* Copyright (C) 1996-2002 Robert Hoehne, see COPYING.RH for details */
/* This file is part of RHIDE. */
/* Rewritten in 2026 for the machine interface of GDB, see gdbinter.c */
#include <librhgdb.h>
#include <rhgdbint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The general registers and, on x86, the ones of the FPU. The vector and
   system registers do not fit in the window. */
#define MAX_REGS 40

static struct
{
  char *name;
  int number;                   /* used by GDB */
  int is_float;
  int size;
  unsigned long value;
  long double fvalue;
}
regs[MAX_REGS];

static int count = 0;
static int valid = 0;

void
registers_changed()
{
  valid = 0;
}

static int
wanted(const char *name)
{
  static const char *const skip[] =
    { "fctrl", "fstat", "ftag", "fiseg", "fioff", "foseg", "fooff", "fop",
    "fpsr", "fpcr", "mxcsr", "fs_base", "gs_base", "k_gs_base"
  };
  unsigned i;

  if (!*name)
    return 0;
  for (i = 0; i < sizeof(skip) / sizeof(skip[0]); i++)
    if (strcmp(name, skip[i]) == 0)
      return 0;
  return 1;
}

int
register_count()
{
  const char *s;
  int number = 0;

  if (count)
    return count;
  s = mi_value(mi_command("-data-list-register-names"), NULL,
               "register-names");
  while (s && *s && *s != ']' && count < MAX_REGS)
  {
    if (*s == '"')
    {
      const char *end = strchr(s + 1, '"');
      char *name;

      if (!end)
        break;
      name = strndup(s + 1, end - s - 1);
      s = end;
      /* vector registers: that's all */
      if (!strcmp(name, "xmm0") || !strcmp(name, "v0") || !strcmp(name, "d0"))
      {
        free(name);
        break;
      }
      if (wanted(name))
      {
        regs[count].name = name;
        regs[count].number = number;
        regs[count].is_float = name[0] == 's' && name[1] == 't' &&
          name[2] >= '0' && name[2] <= '7' && !name[3];
        regs[count].size = sizeof(long);
        if (strlen(name) == 2 && name[1] == 's' && strchr("cdefgs", *name))
          regs[count].size = 4;
        if (strcmp(name, "eflags") == 0 || strcmp(name, "cpsr") == 0)
          regs[count].size = 4;
        if (regs[count].is_float)
          regs[count].size = 10;
        count++;
      }
      else
        free(name);
      number++;
    }
    s++;
  }
  return count;
}

static void
read_registers(int is_float)
{
  char numbers[MAX_REGS * 5 + 1];
  const char *s, *e;
  int i;

  *numbers = 0;
  for (i = 0; i < count; i++)
    if (regs[i].is_float == is_float)
      sprintf(numbers + strlen(numbers), " %d", regs[i].number);
  if (!*numbers)
    return;
  s = mi_value(mi_command("-data-list-register-values %s%s",
                          is_float ? "N" : "x", numbers), NULL,
               "register-values");
  for (; (s = mi_tuple(s, &e)); s = e)
  {
    char *number = mi_string(s, e, "number");
    char *value = mi_string(s, e, "value");

    for (i = 0; number && value && i < count; i++)
      if (regs[i].number == atoi(number))
      {
        if (is_float)
          regs[i].fvalue = strtold(value, NULL);
        else
          regs[i].value = strtoul(value, NULL, 0);
      }
    free(number);
    free(value);
  }
}

static int
update_registers(int num)
{
  if (!debugger_started() || num < 0 || num >= register_count())
    return 0;
  if (!valid)
  {
    read_registers(0);
    read_registers(1);
    valid = 1;
  }
  return 1;
}

int
is_float_reg(int num)
{
  return num < register_count() && regs[num].is_float;
}

const char *
register_name(int num)
{
  return num < register_count() ? regs[num].name : "";
}

unsigned long
get_register_value(int num)
{
  return update_registers(num) ? regs[num].value : 0;
}

long double
get_float_register_value(int num)
{
  return update_registers(num) ? regs[num].fvalue : 0;
}

void
set_register_value(int num, unsigned long value)
{
  char command[100];

  if (!debugger_started() || num >= register_count())
    return;
  snprintf(command, sizeof(command), "set variable $%s = 0x%lx",
           regs[num].name, value);
  Command(command, 0);
  valid = 0;
}

void
set_float_register_value(int num, long double value)
{
  char command[100];

  if (!debugger_started() || num >= register_count())
    return;
  snprintf(command, sizeof(command), "set variable $%s = %.21Lg",
           regs[num].name, value);
  Command(command, 0);
  valid = 0;
}

int
get_register_size(int num)
{
  return num < register_count() ? regs[num].size : 0;
}
