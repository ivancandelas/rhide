/* Copyright (C) 1996-2001 Robert Hoehne, see COPYING.RH for details */
/* This file is part of RHIDE. */
/* Rewritten in 2026 for the machine interface of GDB, see gdbinter.c */
#include <librhgdb.h>
#include <rhgdbint.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char **lines = NULL;
static int count = 0;

static void
add_line(char *text)
{
  lines = (char **) realloc(lines, (count + 1) * sizeof(char *));
  lines[count++] = text;
}

/* Returns the function if the symbol "<name+offset>" is its start */
static char *
function_start(const char *sym, const char *end)
{
  const char *p = end;

  while (p > sym && isdigit((unsigned char) p[-1]))
    p--;
  if (p < end && p > sym && p[-1] == '+')
    return NULL;
  return strndup(sym, end - sym);
}

/* The lines have the form "ADDRESS:  INSTRUCTION", the ones which start
   with a space are only text */
const char *const *
disassemble(unsigned long address, int *line_count,
            int mark_start, int with_source, unsigned long *next_address)
{
  char command[100], *text, *s, *next;
  int wanted = *line_count, found = 0;

  while (count > 0)
    free(lines[--count]);
  *line_count = 0;
  *next_address = 0;
  if (!debugger_started() || wanted <= 0)
    return NULL;
  /* one more, to know where it ends */
  sprintf(command, "x/%di 0x%lx", wanted + 1, address);
  Command(command, 0);
  text = strdup(gdb_output_buffer);
  for (s = text; s && *s; s = next)
  {
    unsigned long addr;
    char *insn, *line, *hex;

    next = strchr(s, '\n');
    if (next)
      *next++ = 0;
    hex = strstr(s, "0x");
    insn = strchr(s, '\t');
    if (!hex || !insn || hex > insn)
      continue;
    addr = strtoul(hex, NULL, 16);
    *next_address = addr;
    if (found++ == wanted)
      break;
    *insn++ = 0;
    if (mark_start)
    {
      char *sym = strchr(s, '<'), *end = strrchr(s, '>');
      char *func = sym && end ? function_start(sym + 1, end) : NULL;

      if (func)
      {
        char *file, *f = NULL;
        int l = 0;

        if (with_source)
        {
          sprintf(command, "0x%lx", addr);
          symify(command, &f, &file, &l, 0);
          free(f);
        }
        else
          file = NULL;
        line = (char *) malloc(strlen(func) + (file ? strlen(file) : 0) + 40);
        if (file)
          sprintf(line, " %s (at %s:%d):", func, file, l);
        else
          sprintf(line, " %s:", func);
        free(file);
        free(func);
        add_line(line);
      }
    }
    line = (char *) malloc(strlen(insn) + 40);
    sprintf(line, "%08lx:  %s", addr, insn);
    for (s = line; *s; s++)
      if (*s == '\t')
        *s = ' ';
    add_line(line);
  }
  free(text);
  if (found <= wanted && found > 0)
    (*next_address)++;          /* the end of the readable memory */
  *line_count = count;
  return (const char *const *) lines;
}
