/* Copyright (C) 1996-2001 Robert Hoehne, see COPYING.RH for details */
/* This file is part of RHIDE. */
/* Rewritten in 2026 for the machine interface of GDB, see gdbinter.c */
#include <librhgdb.h>
#include <rhgdbint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* more are only seen with an endless recursion */
#define MAX_FRAMES 500

frame_entry **frames = NULL;
int frame_count = 0;

static void
clear_frames()
{
  while (frame_count > 0)
  {
    frame_entry *fe = frames[--frame_count];

    free(fe->file_name);
    free(fe->function_name);
    free(fe->args);
    free(fe);
  }
}

void
BackTrace()
{
  const char *s, *e;
  int i = 0;

  clear_frames();
  if (!debugger_started())
    return;
  if (!frames)
    frames = (frame_entry **) malloc(MAX_FRAMES * sizeof(frame_entry *));
  s = mi_value(mi_command("-stack-list-frames 0 %d", MAX_FRAMES - 1), NULL,
               "stack");
  for (; frame_count < MAX_FRAMES && (s = mi_tuple(s, &e)); s = e)
  {
    frame_entry *fe = (frame_entry *) calloc(1, sizeof(frame_entry));
    char *val = mi_string(s, e, "addr");

    fe->address = val ? strtoul(val, NULL, 16) : 0;
    free(val);
    fe->function_name = mi_string(s, e, "func");
    if (!fe->function_name)
      fe->function_name = mi_string(s, e, "from");
    fe->file_name = mi_string(s, e, "file");
    val = mi_string(s, e, "line");
    fe->line_number = val ? atoi(val) : -1;
    free(val);
    frames[frame_count++] = fe;
  }
  s = mi_value(mi_command("-stack-list-arguments 1 0 %d", MAX_FRAMES - 1),
               NULL, "stack-args");
  for (; i < frame_count && (s = mi_tuple(s, &e)); s = e, i++)
  {
    const char *a = mi_value(s, e, "args"), *ae;
    char *args = strdup(" (");

    for (; a && a < e && (a = mi_tuple(a, &ae)) && a < e; a = ae)
    {
      char *name = mi_string(a, ae, "name");
      char *value = mi_string(a, ae, "value");

      if (!name)
        name = strdup("?");
      if (!value)
        value = strdup("...");
      args = (char *) realloc(args, strlen(args) + strlen(name) +
                              strlen(value) + 5);
      if (args[2])
        strcat(args, ", ");
      strcat(args, name);
      strcat(args, "=");
      strcat(args, value);
      free(name);
      free(value);
    }
    args = (char *) realloc(args, strlen(args) + 2);
    strcat(args, ")");
    utf8_to_latin1(args);
    frames[i]->args = args;
  }
}

void
Finish()
{
  Command("finish", 1);
}

void
SetFrame(int level)
{
  char command[256];

  sprintf(command, "frame %d", level);
  Command(command, 0);
}
