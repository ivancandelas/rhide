/* Copyright (C) 1996-2001 Robert Hoehne, see COPYING.RH for details */
/* This file is part of RHIDE. */
/* Rewritten in 2026 for the machine interface of GDB, see gdbinter.c */
#include <librhgdb.h>
#include <rhgdbint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct function_entry *Functions = NULL;
static int function_count = 0;

static void
free_functions()
{
  while (function_count > 0)
  {
    struct function_entry *f = Functions + --function_count;

    free(f->demangled_name);
    free(f->linkage_name);
    free(f->file_name);
    free(f->return_name);
  }
}

static int
function_compare(const void *f1, const void *f2)
{
  return strcmp(((const struct function_entry *) f1)->demangled_name,
                ((const struct function_entry *) f2)->demangled_name);
}

/* symbols={debug=[{filename="",symbols=[{line="",name="",type=""},...]},...] */
void
ListFunctions(const char *regex, struct function_entry **list, int *count)
{
  const char *f, *fe, *s, *se;
  char *quoted = NULL;

  free_functions();
  *count = 0;
  *list = NULL;
  if (!debugger_started() && !InitRHGDB())
    return;
  if (regex && *regex)
  {
    char *to = quoted = (char *) malloc(strlen(regex) * 2 + 12);

    to += sprintf(to, "--name \"");
    for (; *regex; regex++)
    {
      if (*regex == '"' || *regex == '\\')
        *to++ = '\\';
      *to++ = *regex;
    }
    strcpy(to, "\"");
  }
  f = mi_command("-symbol-info-functions %s", quoted ? quoted : "");
  free(quoted);
  for (f = mi_value(f, NULL, "debug"); (f = mi_tuple(f, &fe)); f = fe)
  {
    char *file = mi_string(f, fe, "filename");

    for (s = mi_value(f, fe, "symbols"); s && s < fe &&
         (s = mi_tuple(s, &se)) && s < fe; s = se)
    {
      struct function_entry *e;
      char *name = mi_string(s, se, "name");
      char *type = mi_string(s, se, "type");
      char *line = mi_string(s, se, "line");
      char *args;

      if (name)
      {
        Functions = (struct function_entry *)
          realloc(Functions, (function_count + 1) * sizeof(*Functions));
        e = Functions + function_count++;
        e->demangled_name = name;
        e->linkage_name = strdup(name);
        e->file_name = strdup(file ? file : "");
        /* "int (char *)" -> "int" */
        args = type ? strstr(type, " (") : NULL;
        if (args)
          *args = 0;
        e->return_name = type ? type : strdup("");
        type = NULL;
        e->line_number = line ? atoi(line) : 0;
      }
      free(type);
      free(line);
    }
    free(file);
  }
  if (function_count > 0)
    qsort(Functions, function_count, sizeof(*Functions), function_compare);
  *count = function_count;
  *list = Functions;
}
