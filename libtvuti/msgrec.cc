/* Copyright (C) 1996-2002 Robert H”hne, see COPYING.RH for details */
/* This file is part of RHIDE. */
/* Modified in 2026 for the x86_64 Linux port, see README.md */
#include <rhutils.h>

#define Uses_MsgRec
#include <libtvuti.h>

MsgRec::MsgRec(const char *fname, const char *m, msgType atype,
               int line, int acolumn):
type(atype), lineno(line), column(acolumn), fixes(NULL)
{
  if (!fname || !*fname)
    filename = NULL;
  else
    string_dup(filename, fname);
  if (!m || !*m)
    msg = NULL;
  else
    string_dup(msg, m);
}

MsgRec::~MsgRec()
{
  string_free(filename);
  string_free(msg);
  deleteFixes();
}

void
MsgRec::deleteFixes()
{
  while (fixes)
  {
    MsgFix *next = fixes->next;

    delete fixes;
    fixes = next;
  }
}

MsgFix::~MsgFix()
{
  string_free(filename);
  string_free(text);
  string_free(context);
}

