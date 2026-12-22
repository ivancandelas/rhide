/* Copyright (C) 1996-2001 Robert Hoehne, see COPYING.RH for details */
/* This file is part of RHIDE. */
/* Modified in 2026 for the machine interface of GDB, see gdbinter.c */
#include <librhgdb.h>
#include <rhgdbint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char *
EvaluateWatch(const char *watch, int force)
{
  char *ret, *end, *command;

  if (!debugger_started() && !force)
    return NULL;
  command = (char *) malloc(strlen(watch) + 10);
  sprintf(command, "print %s", watch);
  /*
     Do not call the select_source_line. This can happen, when
     watch contains a function call 
   */
  reset_command++;
  Command(command, 0);
  reset_command--;
  free(command);
  ret = gdb_output_buffer;
  if (*ret != '$')
    return NULL;
  while (*ret && *ret != '=')
    ret++;
  if (!*ret)
    return NULL;
  ret++;
  while (*ret && *ret == ' ')
    ret++;
  if (!*ret)
    return NULL;
  end = ret + strlen(ret) - 1;
  if (*end == '\n')
    *end = 0;
  utf8_to_latin1(ret);
  return ret;
}

char *
SetValue(char *var, char *expr)
{
  char *command;
  const char *assign;

  if (!EvaluateWatch(var, 0))
    return NULL;
  Command("show language", 0);
  assign = strstr(gdb_output_buffer, "pascal") ? ":=" : "=";
  command = (char *) malloc(strlen(var) + strlen(expr) + 30);
  sprintf(command, "set variable %s %s %s", var, assign, expr);
  reset_command++;
  Command(command, 0);
  reset_command--;
  free(command);
  return EvaluateWatch(var, 0);
}
