/* Copyright (C) 1996-2002 Robert H”hne, see COPYING.RH for details */
/* This file is part of RHIDE. */
/* Modified in 2026 for the x86_64 Linux port, see README.md */
#if defined( Uses_MsgRec ) && !defined( __MsgRec__ )
#define __MsgRec__

typedef enum
{
  msgError,
  msgWarning,
  msgMessage
}
msgType;

// A correction suggested by the compiler, from and to are positions in context
struct MsgFix
{
  char *filename;
  int line;
  int from, to;
  char *text;
  char *context;                // the original lines
  MsgFix *next;
   ~MsgFix();
};

struct MsgRec
{
  char *filename;
  msgType type;
  int lineno;
  int column;
  char *msg;
  MsgFix *fixes;
    MsgRec(const char *file_name, const char *msg,
           msgType atype = msgMessage, int alineno = 0, int acolumn = 1);
   ~MsgRec();
  void deleteFixes();
};

#endif

