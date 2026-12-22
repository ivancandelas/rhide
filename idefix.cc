/* Copyright (C) 2026 Ivan Candelas, see COPYING.RH for details */
/* This file is part of RHIDE. */

/*
  The corrections suggested by the compiler. GCC writes them after a message as
    fix-it:"file.c":{LINE:COLUMN-LINE:COLUMN}:"new text"
  if GCC_EXTRA_DIAGNOSTIC_OUTPUT is set. The columns are bytes, starting with 1,
  and the last one isn't included.
*/
#define Uses_MsgBox
#define Uses_TProgram
#define Uses_TDeskTop
#define Uses_TIDEEditWindow
#define Uses_TMsgCollection
#define Uses_TMsgListBox
#define Uses_MsgRec
#define Uses_TVCodePage
#define Uses_TCEditor
#include <libide.h>
#include <libtvuti.h>

#include <rhutils.h>
#include <tv/unix/utf8.h>
#include "rhide.h"

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include <algorithm>
#include <fstream>

using std::string;

// a string between ", with the escape sequences of C
static bool
read_string(const char *&s, string & text)
{
  if (*s++ != '"')
    return false;
  for (; *s && *s != '"'; s++)
  {
    if (*s != '\\')
    {
      text += *s;
      continue;
    }
    s++;
    if (*s >= '0' && *s <= '7')
    {
      int c = 0, i;

      for (i = 0; i < 3 && *s >= '0' && *s <= '7'; i++)
        c = c * 8 + *s++ - '0';
      s--;
      text += (char) c;
    }
    else if (!*s)
      return false;
    else
      text += *s == 'n' ? '\n' : *s == 't' ? '\t' : *s == 'r' ? '\r' : *s;
  }
  return *s++ == '"';
}

// Returns false if line isn't a correction. The file is the one just compiled.
bool
AddFix(const char *line, MsgRec * rec)
{
  string name, text, context, l;
  int line1, col1, line2, col2, n, used = 0;
  char *full_name;

  if (strncmp(line, "fix-it:", 7) != 0)
    return false;
  line += 7;
  if (!rec || !read_string(line, name) ||
      sscanf(line, ":{%d:%d-%d:%d}:%n", &line1, &col1, &line2, &col2,
             &used) != 4 || !used)
    return true;
  line += used;
  if (!read_string(line, text) || line1 < 1 || col1 < 1 || line2 < line1
      || col2 < 1 || (line1 == line2 && col2 < col1))
    return true;

  // The lines are used to know if the file was changed later
  FindFile(name.c_str(), full_name);
  std::ifstream f(full_name, std::ios::in | std::ios::binary);

  for (n = 1; n <= line2 && std::getline(f, l); n++)
  {
    if (!l.empty() && l[l.size() - 1] == '\r')
      l.erase(l.size() - 1);
    if (n >= line1)
      context += (n > line1 ? "\n" : "") + l;
  }
  if (n > line2)
  {
    MsgFix *fix = new MsgFix, **last = &rec->fixes;

    fix->filename = string_dup(full_name);
    fix->line = line1;
    fix->from = col1 - 1;
    fix->to = context.size() - l.size() + col2 - 1;
    if (line1 == line2)
      fix->to = col2 - 1;
    fix->text = string_dup(text.c_str());
    fix->context = string_dup(context.c_str());
    fix->next = NULL;
    if (fix->from <= (int) context.size() && fix->to <= (int) context.size())
    {
      while (*last)
        last = &(*last)->next;
      *last = fix;
    }
    else
      delete fix;
  }
  string_free(full_name);
  return true;
}

// The text as it is in the buffer of the editor
static string
editor_text(TCEditor * e, const string & text)
{
  if (e->RawEncoding || !TVTerminalIsUTF8())
    return text;

  std::vector<char> buffer(text.size() + 1);
  int len = TVCodePage::UTF8ToBytes(&buffer[0], text.data(), text.size());

  return len < 0 ? text : string(&buffer[0], len);
}

// The line being edited is not in the buffer
static void
FlushLine(TCEditor * e)
{
  if (e->IslineInEdition)
    e->MakeEfectiveLineInEdition();
}

struct Change
{
  unsigned from, to;
  string text;
  bool operator <(const Change & c) const
  {
    return from > c.from;
  }
};

// Look for the lines near the place where they were when compiling
static bool
find_change(TCEditor * e, MsgFix * fix, Change & change)
{
  string buffer(e->buffer, e->bufLen), context = fix->context;
  string lines = editor_text(e, context);
  std::vector<size_t> found;
  size_t pos = 0, next;
  int line = 1, best_distance = -1;

  for (;; line++)
  {
    next = buffer.find('\n', pos);

    size_t end = pos + lines.size();
    int distance = line > fix->line ? line - fix->line : fix->line - line;

    if (buffer.compare(pos, lines.size(), lines) == 0
        && (end == buffer.size() || buffer[end] == '\n' || buffer[end] == '\r')
        && (best_distance < 0 || distance < best_distance))
    {
      best_distance = distance;
      change.from =
        pos + editor_text(e, context.substr(0, fix->from)).size();
      change.to = pos + editor_text(e, context.substr(0, fix->to)).size();
    }
    if (next == string::npos)
      break;
    pos = next + 1;
  }
  change.text = editor_text(e, fix->text);
  return best_distance >= 0;
}

void
ApplyFix()
{
  MsgRec *rec = NULL;
  std::vector<Change> changes;
  TCEditWindow *window = NULL;
  size_t i;

  if (msg_list && msg_list->list() && msg_list->range > 0)
    rec = (MsgRec *) msg_list->list()->at(msg_list->focused);
  if (rec && !rec->fixes)
  {
    // First show the next one, so nothing is changed without seeing it
    int count = msg_list->range, n;

    for (n = 1; n < count; n++)
    {
      int item = (msg_list->focused + n) % count;

      if (((MsgRec *) msg_list->list()->at(item))->fixes)
      {
        msg_list->selectItem(item);
        return;
      }
    }
  }
  if (!rec || !rec->fixes)
  {
    messageBox(mfInformation | mfOKButton,
               _("The compiler suggested no corrections."));
    return;
  }
  // all the corrections of a message are for the same file
  window = OpenEditor(rec->fixes->filename, False);
  if (!window)
    return;

  TCEditor *e = window->editor;

  FlushLine(e);
  for (MsgFix * fix = rec->fixes; fix; fix = fix->next)
  {
    Change change;

    if (strcmp(fix->filename, rec->fixes->filename) != 0 || e->isReadOnly
        || !find_change(e, fix, change))
    {
      messageBox(mfError | mfOKButton,
                 _("The source was changed. Compile it again to use this correction."));
      return;
    }
    changes.push_back(change);
  }
  // from the end to the start, so the positions are still right
  std::stable_sort(changes.begin(), changes.end());

  Boolean purge = e->DontPurgeSpaces;

  e->DontPurgeSpaces = True;
  e->lock();
  for (i = 0; i < changes.size(); i++)
  {
    const Change & c = changes[i];

    e->GotoOffSet(c.from);
    if (c.to > c.from)
      e->deleteRange(e->buffer + c.from, e->buffer + c.to, True);
    e->insertBuffer(c.text.data(), 0, c.text.size(), True, False, False);
    FlushLine(e);
  }
  e->DontPurgeSpaces = purge;
  e->trackCursor(True);
  e->unlock();
  rec->deleteFixes();
  msg_list->drawView();
}
