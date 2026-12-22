/* Copyright (C) 1996-2002 Robert Hoehne, see COPYING.RH for details */
/* This file is part of RHIDE. */
/* Rewritten in 2026: GDB is now a separate process, see gdbinter.c */
#ifndef __RHGDBINT_H__
#define __RHGDBINT_H__

#ifdef __cplusplus
extern "C"
{
#endif

  void handle_gdb_command(const char *);
  void reset_gdb_output();
  void reset_gdb_error();
  void SetBreakPoints();
  void DeleteBreakPoints();
  void UpdateBreakAddress(int number, unsigned long address);
  void Command(const char *, int call_hook);
  char *Bname(char *);
#define COMMAND(x) Command(x,1)

  void __StartSession();
  void __BreakSession();
  void __EndSession(int);
  void reset_debugger();
  void init_started();
  void clear_started();
  int _inferior_pid();

/* Starts GDB if it is not running. Returns zero if there is no usable GDB */
  int start_gdb();

/* Executes the machine interface (MI) command and returns the result record
   ("done,..."), or NULL on error. It is valid until the next command */
  const char *mi_command(const char *fmt, ...)
    __attribute__ ((format(printf, 1, 2)));

/* Looks for name="value" (at any depth) in the MI text between s and end
   (NULL: up to the end of the string). Returns a new string or NULL */
  char *mi_string(const char *s, const char *end, const char *name);

/* Steps through the {...} tuples of a list: returns the start of the first
   one at or after s and stores its end, NULL if there are no more */
  const char *mi_tuple(const char *s, const char **end);

/* Returns the text after name=, for instance the start of a list, or NULL */
  const char *mi_value(const char *s, const char *end, const char *name);

/* Replaces the UTF-8 sequences by ISO-8859-1 characters, in place */
  void utf8_to_latin1(char *s);

  extern char *gdb_output_buffer;
  extern char *gdb_error_buffer;
  extern int invalid_line;
/* Zero if the last command has not created a breakpoint */
  extern int breakpoint_created;
  extern int last_breakpoint_number;
  extern int last_breakpoint_line;
  extern char *last_breakpoint_file;
  extern unsigned long last_breakpoint_address;
  extern int init_count;
  extern int reset_command;
  extern char *_progname;
  extern int call_reset;
  extern unsigned long stop_pc;

/* Access to the memory of the program. They return zero on success */
  int target_read_memory(unsigned long addr, char *mem, int len);
  int target_write_memory(unsigned long addr, char *mem, int len);

#ifdef __cplusplus
}
#endif

#endif
