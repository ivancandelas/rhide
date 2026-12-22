/* Copyright (C) 1996-2001 Robert Hoehne, see COPYING.RH for details */
/* This file is part of RHIDE. */
/* Rewritten in 2026 for the machine interface of GDB, see gdbinter.c */
#include <librhgdb.h>
#include <rhgdbint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void
symify(const char *s, char **function, char **file, int *line, int _diff)
{
  unsigned long address = strtoul(s, NULL, 16) + _diff;
  char command[100], *p, *q;

  *function = NULL;
  *file = NULL;
  *line = 0;
  sprintf(command, "info symbol 0x%lx", address);
  Command(command, 0);
  /* NAME + OFFSET in section .text */
  p = strstr(gdb_output_buffer, " in section ");
  if (!p)
    return;
  *function = strndup(gdb_output_buffer, p - gdb_output_buffer);
  sprintf(command, "info line *0x%lx", address);
  Command(command, 0);
  /* Line 9 of "t.c" starts at address ... */
  p = strstr(gdb_output_buffer, " of \"");
  q = p ? strchr(p + 5, '"') : NULL;
  if (q && sscanf(gdb_output_buffer, "Line %d", line) == 1)
  {
    *file = strndup(p + 5, q - p - 5);
    p = strstr(*function, " + ");
    if (p)
      *p = 0;
  }
  else
  {
    *line = 0;
    p = strstr(*function, " + ");
    if (p)
    {
      *p = '+';
      memmove(p + 1, p + 3, strlen(p + 3) + 1);
    }
  }
}
