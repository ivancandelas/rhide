/* Copyright (C) 2026 Ivan Candelas, see COPYING.RH for details */
/* This file is part of RHIDE. */

/*
  Project files as text, so they can be read, edited and kept in a version
  control system. The objects and the options are the same as in the old
  binary files, but what has its default value is not written.
*/
#define Uses_TStringCollection
#define Uses_ipstream
#define Uses_opstream
#define Uses_TProject
#define Uses_TOptions
#define Uses_TDependency
#define Uses_TDepCollection
#define Uses_TDirList
#define Uses_TParamList
#define Uses_TFlagEntry
#define Uses_TFlagCollection
#include <libide.h>

#include <rhutils.h>
#include <edprint.h>
#include "rhide.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <string>
#include <sstream>
#include <fstream>
#include <vector>
#include <algorithm>

using std::string;

#define TEXT_IDENT "# RHIDE project "
#define TEXT_VERSION 1

static const char *file_types[] = {
  "c", "c++", "flex", "bison", "asm", "object", "library", "program",
  "header", "unknown", "exe", "objc", "project", "pascal", "c-preprocessed",
  "c++-preprocessed", "fortran", "fortran-cpp", "nasm", "none", "ada",
  "ada-spec", "fpc", "tex", "dvi", "shared-library", NULL
};

static const char *compile_ids[] = {
  "c", "c++", "asm", "flex", "bison", "link", "archive", "unknown", "none",
  "objc", "flex-to-c", "flex-to-c++", "bison-to-c", "bison-to-c++",
  "project", "pascal", "user", "link-pascal", "c-like", "c++-like",
  "fortran", "nasm", "ada", "link-ada", "fpc", "link-fpc", "tex",
  "link-shared", NULL
};

static const char *compiler_types[] = {
  "auto", "user", "none", "c", "c++", "asm", "gpc", "fortran", "nasm",
  "fpc", NULL
};

static const char *error_types[] = {
  "auto", "user", "none", "c", "asm", "link", "retval", "fpc", NULL
};

static const char *flag_types[] = {
  "flag", "int?", "int", "string?", "string", "char?", "char", NULL
};

// the bits of ide_options
static const char *options_names[] = {
  "AllDeps", "CreateBackupFiles", "ShowSyntax", "UseDualDisplay",
  "AutoIndent", "OverWrite", "ShowStderr", "ShowStdout", "ShowWhatDoing",
  "ShowMem", "NoFileCache", "CAutoIndent", "UseRealTabs", "NoStdInc",
  "NoStdLib", "ForProfile", NULL
};

// the bits of ide_options1
static const char *options1_names[] = {
  "NoPersistentBlocks", "ShowColumnCursor", "ShowRowCursor", "IntenseMode",
  "VerboseGDB", "NoShadows", "TransparentBlocks", "SaveTextPalette",
  "SaveProjectOnlyWhenClosing", "ShowUserAfterExit", "OnlyUserIncludes",
  "AutoSave", "", "", "", "", "", "", "AllowDirectories",
  "AutomaticOpenDisass", "UseRCS", "UseFPC", "SaveMessages",
  "DontShowExitCode", "DeleteRecursive", NULL
};

static const char *private_names[] = { "VarFilenames", NULL };

static const char *no_names[] = { NULL };

#define FLAG_LISTS(F) \
  F(optimization, opt_flags, Opt) \
  F(warning, warn_flags, Warn) \
  F(debugging, debug_flags, Debug) \
  F(c, c_flags, C) \
  F(cxx, cxx_flags, CXX) \
  F(pascal, pascal_flags, Pascal) \
  F(fpc, fpc_flags, Fpc) \
  F(fortran, fortran_flags, Fortran) \
  F(ada, ada_flags, Ada)

#define TEXT_LISTS(F) \
  F(source_dir, SrcDirs) \
  F(include_dir, include_path) \
  F(object_dir, ObjDirs) \
  F(library_dir, library_path) \
  F(standard_include_dir, StdInc) \
  F(library, user_libs) \
  F(compiler_option, comp_opt) \
  F(linker_option, link_opt) \
  F(argument, ProgArgs)

#define WORD_LISTS(F) \
  F(reserved_word, reserved) \
  F(gpc_reserved_word, gpc_reserved) \
  F(fpc_reserved_word, fpc_reserved) \
  F(user_word, user_words)

/* ---------------------------------------------------------------- writing */

static string
escape(const char *s)
{
  string r;
  size_t i, len = strlen(s);

  for (i = 0; i < len; i++)
  {
    switch (s[i])
    {
      case '\\':
        r += "\\\\";
        break;
      case '\n':
        r += "\\n";
        break;
      case '\r':
        r += "\\r";
        break;
      case '\t':
        r += "\\t";
        break;
      case '|':
        r += "\\p";
        break;
      case ' ':
        r += (i == 0 || i == len - 1) ? "\\s" : " ";
        break;
      default:
        r += s[i];
    }
  }
  return r;
}

static void
put_raw(string & out, const char *key, const string & value)
{
  out += key;
  out += " =";
  if (!value.empty())
    out += " " + value;
  out += "\n";
}

static void
put(string & out, const char *key, const char *value)
{
  if (value)
    put_raw(out, key, escape(value));
}

static string
number(unsigned long n)
{
  char buffer[30];

  sprintf(buffer, "%lu", n);
  return buffer;
}

static string
bits(unsigned long value, const char **names)
{
  string r;

  for (int i = 0; names[i]; i++)
    if (*names[i] && (value & (1UL << i)))
    {
      r += (r.empty()? "" : " ") + string(names[i]);
      value &= ~(1UL << i);
    }
  if (value)
  {
    char buffer[30];

    sprintf(buffer, "0x%lx", value);
    r += (r.empty()? "" : " ") + string(buffer);
  }
  return r;
}

static string
name_of(int value, const char **names)
{
  int i;

  for (i = 0; names[i]; i++)
    if (i == value)
      return names[i];
  return number(value);
}

static bool
is_empty(const char *s)
{
  return !s || !*s;
}

// An empty value means an empty list, a missing key means the default
static void
put_list(string & out, const char *key, TCollection * list)
{
  bool empty = true;

  for (int i = 0; i < list->getCount(); i++)
    if (!is_empty((const char *) list->at(i)))
    {
      put(out, key, (const char *) list->at(i));
      empty = false;
    }
  if (empty)
    put_raw(out, key, "");
}

static bool
is_empty_list(TCollection * list)
{
  for (int i = 0; i < list->getCount(); i++)
    if (!is_empty((const char *) list->at(i)))
      return false;
  return true;
}

static bool
same_text(TCollection * a, TCollection * b)
{
  if (is_empty_list(a) && is_empty_list(b))
    return true;
  if (a->getCount() != b->getCount())
    return false;
  for (int i = 0; i < a->getCount(); i++)
    if (strcmp((const char *) a->at(i), (const char *) b->at(i)))
      return false;
  return true;
}

static bool
has_text(TCollection * list, const char *text)
{
  for (int i = 0; i < list->getCount(); i++)
    if (strcmp((const char *) list->at(i), text) == 0)
      return true;
  return false;
}

// The words added to the default list and the ones removed from it
static void
put_words(string & out, const char *key, TCollection * list, TCollection * def)
{
  string removed = string(key) + "_removed";
  int i;

  if (!list)
    return;
  for (i = 0; i < list->getCount(); i++)
    if (!has_text(def, (const char *) list->at(i)))
      put(out, key, (const char *) list->at(i));
  for (i = 0; i < def->getCount(); i++)
    if (!has_text(list, (const char *) def->at(i)))
      put(out, removed.c_str(), (const char *) def->at(i));
}

static const char *
allowed_chars(TFlagEntry * f)
{
  if ((f->type == STRING_TYPE || f->type == OPTIONAL_STRING_TYPE)
      && f->data.svalue.allowed)
    return f->data.svalue.allowed;
  return "";
}

// the argument of the flag, false if there isn't one
static bool
flag_data(TFlagEntry * f, string & value)
{
  const char *s = NULL;

  switch (f->type)
  {
    case INT_TYPE:
    case OPTIONAL_INT_TYPE:
      if (f->data.ivalue < 0)
        return false;
      value = number(f->data.ivalue);
      return true;
    case STRING_TYPE:
    case OPTIONAL_STRING_TYPE:
      s = f->data.svalue.value;
      break;
    case CHAR_TYPE:
    case OPTIONAL_CHAR_TYPE:
      s = f->data.cvalue;
      break;
    default:
      break;
  }
  if (!s)
    return false;
  value = escape(s);
  return true;
}

static TFlagEntry *
find_flag(TFlagCollection * list, TFlagEntry * flag)
{
  for (int i = 0; i < list->getCount(); i++)
  {
    TFlagEntry *f = (TFlagEntry *) list->at(i);

    if (f->type == flag->type && strcmp(f->value, flag->value) == 0)
      return f;
  }
  return NULL;
}

/*
  The used flags, and what the user changed in the list of known flags.
*/
static void
put_flags(string & out, const char *name, TFlagCollection * list,
          TFlagCollection * def)
{
  string on = string(name) + "_flag", known = on + "_known",
    removed = on + "_removed";
  int i;

  // an empty list was never filled
  if (!list || list->getCount() == 0)
    return;
  for (i = 0; i < list->getCount(); i++)
  {
    TFlagEntry *f = (TFlagEntry *) list->at(i);

    if (!find_flag(def, f))
    {
      string line = escape(f->value);

      if (f->type != FLAG_TYPE)
        line += string(" | ") + flag_types[f->type];
      if (*allowed_chars(f))
        line += " | " + escape(allowed_chars(f));
      put_raw(out, known.c_str(), line);
    }
  }
  for (i = 0; i < def->getCount(); i++)
  {
    TFlagEntry *f = (TFlagEntry *) def->at(i);

    if (!find_flag(list, f))
      put(out, removed.c_str(), f->value);
  }
  for (i = 0; i < list->getCount(); i++)
  {
    TFlagEntry *f = (TFlagEntry *) list->at(i);
    string data, line = escape(f->value);

    if (!f->activated)
      continue;
    if (flag_data(f, data))
      line += " | " + data;
    put_raw(out, on.c_str(), line);
  }
}

static string
kind_of(TDependency * dep)
{
  return name_of(dep->source_file_type, file_types) + " " +
    name_of(dep->dest_file_type, file_types) + " " +
    name_of(dep->compile_id, compile_ids);
}

// one of the header files found when compiling
static bool
is_header(TDependency * dep)
{
  TDependency def;

  return is_empty(FName(dep->source_name)) && !is_empty(FName(dep->dest_name))
    && dep->source_file_type == FILE_UNKNOWN
    && dep->dest_file_type == FILE_HEADER && dep->compile_id == COMPILE_NONE
    && dep->compiler_type == def.compiler_type
    && dep->error_type == def.error_type && is_empty(dep->compiler)
    && is_empty(dep->error_check) && !dep->exclude_from_link
    && !dep->rebuild_only_nonexistant
    && dep->local_options->getCount() == 0
    && (!dep->dependencies || dep->dependencies->getCount() == 0);
}

static void
put_dependency(string & out, TDependency * dep, int depth)
{
  TDependency def;
  int i, count = dep->dependencies ? dep->dependencies->getCount() : 0;

  if (!is_empty(FName(dep->source_name)))
    put(out, "source", FName(dep->source_name));
  if (!is_empty(FName(dep->dest_name)))
    put(out, "target", FName(dep->dest_name));
  put_raw(out, "kind", kind_of(dep));
  if (dep->compiler_type != def.compiler_type)
    put_raw(out, "compiler_type", name_of(dep->compiler_type,
                                          compiler_types));
  if (!is_empty(dep->compiler))
    put(out, "compiler", dep->compiler);
  if (dep->error_type != def.error_type)
    put_raw(out, "error_type", name_of(dep->error_type, error_types));
  if (!is_empty(dep->error_check))
    put(out, "error_check", dep->error_check);
  if (dep->exclude_from_link)
    put_raw(out, "exclude_from_link", "1");
  if (dep->rebuild_only_nonexistant)
    put_raw(out, "rebuild_only_nonexistant", "1");
  // it only has a meaning for projects
  if (!dep->new_project_dep && dep->source_file_type == FILE_PROJECT)
    put_raw(out, "old_project_path", "1");
  for (i = 0; i < dep->local_options->getCount(); i++)
    put(out, "option", (const char *) dep->local_options->at(i));

  std::vector<string> headers;

  for (i = 0; depth > 0 && i < count; i++)
  {
    TDependency *sub = (TDependency *) dep->dependencies->at(i);

    if (is_header(sub))
      headers.push_back(FName(sub->dest_name));
  }
  std::sort(headers.begin(), headers.end());
  for (size_t h = 0; h < headers.size(); h++)
    put(out, "needs", headers[h].c_str());
  if (depth > 0)
    for (i = 0; i < count; i++)
    {
      TDependency *sub = (TDependency *) dep->dependencies->at(i);

      if (is_header(sub))
        continue;
      out += "\n[item " + number(depth + 1) + "]\n";
      put_dependency(out, sub, depth + 1);
    }
}

// a project with the values that are not written
static TProject *
default_project()
{
  TProject *old = project, *def = new TProject();

  project = def;
#define F(name, list, func) Default##func##Flags();
  FLAG_LISTS(F)
#undef F
  DefaultReservedWords(def);
  DefaultGPCReservedWords(def);
  DefaultFPCReservedWords(def);
  DefaultUserWords(def);
  project = old;
  return def;
}

// The printer options are private to the editor, so keep them as they are
static string
print_setup()
{
  std::stringbuf buffer;
  opstream *os = new opstream(&buffer);

  SavePrintSetUp(os);
  delete os;

  return buffer.str();
}

static void
set_print_setup(const string & data)
{
  std::stringbuf buffer(data);
  ipstream *is = new ipstream(&buffer);

  LoadPrintSetUp(is);
  delete is;
}

static void
put_print_setup(string & out)
{
  string now = print_setup(), hex;

  PrintSetDefaults();
  if (now == print_setup())
    return;
  set_print_setup(now);
  for (size_t i = 0; i < now.size(); i++)
  {
    char buffer[3];

    sprintf(buffer, "%02x", (unsigned char) now[i]);
    hex += buffer;
  }
  put_raw(out, "print_setup", hex);
}

static string
project_text(TProject * prj)
{
  string out = TEXT_IDENT + number(TEXT_VERSION) + "\n\n[project]\n";
  TProject *def = default_project();
  TOptions *opt = prj->options;
  int i;

  put_dependency(out, prj, 0);
  if (strcmp(prj->main_function ? prj->main_function : "", "main"))
    put(out, "main_function", prj->main_function ? prj->main_function : "");
  if (strcmp(prj->defaultprojectmask ? prj->defaultprojectmask : "",
             def->defaultprojectmask))
    put(out, "file_mask",
        prj->defaultprojectmask ? prj->defaultprojectmask : "");

  out += "\n[options]\n";
#define F(name, list) \
  if (opt->list && !same_text(opt->list, def->options->list)) \
    put_list(out, #name, opt->list);
  TEXT_LISTS(F)
#undef F
#define F(name, list, func) \
  put_flags(out, #name, opt->list, def->options->list);
  FLAG_LISTS(F)
#undef F
  if (opt->libs)
    put_raw(out, "libs", bits(opt->libs, no_names));

  out += "\n[ide]\n";
  put_raw(out, "options", bits(opt->debug_level, options_names));
  put_raw(out, "options1", bits(prj->options1, options1_names));
  put_raw(out, "options2", bits(prj->options2, no_names));
  if (prj->private_options)
    put_raw(out, "private_options", bits(prj->private_options, private_names));
  put_raw(out, "screen_mode", number(prj->screen_mode));
  put_raw(out, "max_closed_windows", number(prj->max_closed_windows));
  if (!same_text(prj->info_files, def->info_files))
    put_list(out, "info_file", prj->info_files);
  if (prj->info_search_mode != def->info_search_mode)
    put_raw(out, "info_search_mode", number(prj->info_search_mode));
  if (prj->info_search_options)
    put_raw(out, "info_search_options", number(prj->info_search_options));
  if (prj->fuzzy_value != def->fuzzy_value)
    put_raw(out, "fuzzy_value", number(prj->fuzzy_value));
#define F(name, list) put_words(out, #name, opt->list, def->options->list);
  WORD_LISTS(F)
#undef F
  put_print_setup(out);

  for (i = 0; prj->dependencies && i < prj->dependencies->getCount(); i++)
  {
    out += "\n[item]\n";
    put_dependency(out, (TDependency *) prj->dependencies->at(i), 1);
  }
  destroy(def);
  return out;
}

static bool
read_file(const char *name, string & text)
{
  std::ifstream f(name, std::ios::in | std::ios::binary);
  std::stringstream s;

  if (!f)
    return false;
  s << f.rdbuf();
  text = s.str();
  return true;
}

bool
IsTextProject(const char *name)
{
  char start[sizeof(TEXT_IDENT)];
  FILE *f = fopen(name, "rb");
  bool ret;

  if (!f)
    return false;
  ret = fread(start, sizeof(TEXT_IDENT) - 1, 1, f) == 1
    && memcmp(start, TEXT_IDENT, sizeof(TEXT_IDENT) - 1) == 0;
  fclose(f);
  return ret;
}

/*
  An old project is renamed to *.old. The file isn't touched if nothing
  changed.
*/
bool
SaveTextProject(TProject * prj, const char *name)
{
  string text = project_text(prj), old;
  FILE *f;
  bool ok;

  if (read_file(name, old))
  {
    if (old == text)
      return true;
    if (!old.empty() && !IsTextProject(name))
    {
      string backup = string(name) + ".old";

      if (!__file_exists(backup.c_str()))
        rename(name, backup.c_str());
    }
  }
  f = fopen(name, "wb");
  if (!f)
    return false;
  ok = fwrite(text.data(), 1, text.size(), f) == text.size();
  return fclose(f) == 0 && ok;
}

/* ---------------------------------------------------------------- reading */

static string
unescape(const string & s)
{
  string r;

  for (size_t i = 0; i < s.size(); i++)
  {
    if (s[i] != '\\' || i + 1 == s.size())
    {
      r += s[i];
      continue;
    }
    switch (s[++i])
    {
      case 'n':
        r += '\n';
        break;
      case 'r':
        r += '\r';
        break;
      case 't':
        r += '\t';
        break;
      case 's':
        r += ' ';
        break;
      case 'p':
        r += '|';
        break;
      default:
        r += s[i];
    }
  }
  return r;
}

static string
trim(const string & s)
{
  size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");

  return a == string::npos ? "" : s.substr(a, b - a + 1);
}

// the next part of value, up to the separator
static string
next_part(string & value, char separator)
{
  size_t p = value.find(separator);
  string r = trim(value.substr(0, p));

  value = p == string::npos ? "" : trim(value.substr(p + 1));
  return r;
}

static int
value_of(const string & name, const char **names, int def)
{
  char *end;
  long n;

  for (int i = 0; names[i]; i++)
    if (name == names[i])
      return i;
  n = strtol(name.c_str(), &end, 10);
  return name.empty() || *end ? def : (int) n;
}

static unsigned long
bits_of(string value, const char **names)
{
  unsigned long r = 0;

  while (!value.empty())
  {
    string word = next_part(value, ' ');
    int i;

    for (i = 0; names[i]; i++)
      if (word == names[i])
      {
        r |= 1UL << i;
        break;
      }
    if (!names[i])
      r |= strtoul(word.c_str(), NULL, 0);
  }
  return r;
}

struct Reader
{
  TProject *prj;
  string seen;                  // the lists that were already cleared

  bool first(const string & key)
  {
    if (seen.find("," + key + ",") != string::npos)
      return false;
    seen += "," + key + ",";
    return true;
  }
  void list(const string & key, const string & value, TCollection * l);
  bool word(const string & key, const string & value, const char *name,
            TCollection * l);
  bool flag(const string & key, const string & value, const char *name,
            TFlagCollection * l);
  void dependency(TDependency * dep, const string & key,
                  const string & value);
  void setting(const string & key, const string & value);
  void finish(TDependency ** stack, int depth, bool in_items);
};

// The items are sorted by name, so insert them when they are complete
void
Reader::finish(TDependency ** stack, int depth, bool in_items)
{
  if (!in_items)
    return;

  TDependency *parent = stack[depth - 1];

  if (!parent->dependencies)
    parent->dependencies = new TDepCollection(5, 5);
  parent->dependencies->insert(stack[depth]);
}

void
Reader::list(const string & key, const string & value, TCollection * l)
{
  if (first(key))
    l->freeAll();
  if (!value.empty())
    l->insert(string_dup(unescape(value).c_str()));
}

bool
Reader::word(const string & key, const string & value, const char *name,
             TCollection * l)
{
  string text = unescape(value);

  if (key == name)
  {
    if (!has_text(l, text.c_str()))
      l->insert(newStr(text.c_str()));
    return true;
  }
  if (key != string(name) + "_removed")
    return false;
  for (int i = l->getCount() - 1; i >= 0; i--)
    if (text == (const char *) l->at(i))
      l->atFree(i);
  return true;
}

static void
set_flag_data(TFlagEntry * f, const string & data)
{
  string value = unescape(data);

  switch (f->type)
  {
    case INT_TYPE:
    case OPTIONAL_INT_TYPE:
      f->data.ivalue = atoi(value.c_str());
      break;
    case STRING_TYPE:
    case OPTIONAL_STRING_TYPE:
      string_free(f->data.svalue.value);
      f->data.svalue.value = string_dup(value.c_str());
      break;
    case CHAR_TYPE:
    case OPTIONAL_CHAR_TYPE:
      string_free(f->data.cvalue);
      f->data.cvalue = string_dup(value.c_str());
      break;
    default:
      break;
  }
}

bool
Reader::flag(const string & key, const string & line, const char *name,
             TFlagCollection * l)
{
  string on = string(name) + "_flag", value = line;

  if (key.compare(0, on.size(), on))
    return false;

  bool has_data = value.find('|') != string::npos;
  string text = unescape(next_part(value, '|'));
  TFlagEntry *f = NULL;
  int i;

  if (text.empty())
    return true;
  for (i = 0; i < l->getCount() && !f; i++)
  {
    f = (TFlagEntry *) l->at(i);
    if (text != f->value || (has_data && f->type == FLAG_TYPE))
      f = NULL;
  }
  if (key == on)
  {
    if (!f)
    {
      // not in the list, for example written by hand
      f = new TFlagEntry((char *) (text + unescape(value)).c_str());
      l->insert(f);
      has_data = false;
    }
    f->activated = True;
    if (has_data)
      set_flag_data(f, value);
  }
  else if (key == on + "_removed")
  {
    if (f)
      l->atFree(i - 1);
  }
  else if (key == on + "_known" && !f)
  {
    static const char *controls[] = {
      "", "%d?", "%d", "%s?", "%s", "%c?", "%c"
    };
    int type = value_of(next_part(value, '|'), flag_types, FLAG_TYPE);
    string control = type >= 0 && type <= CHAR_TYPE ? controls[type] : "";

    if (!value.empty())
      control += "(" + unescape(value) + ")";
    l->insert(new TFlagEntry((char *) (text + control).c_str()));
  }
  return true;
}

void
Reader::dependency(TDependency * dep, const string & key,
                   const string & value)
{
  string text = unescape(value), rest = value;

  if (key == "source")
  {
    delete dep->source_name;
    InitFName(dep->source_name, text.c_str());
  }
  else if (key == "target")
  {
    delete dep->dest_name;
    InitFName(dep->dest_name, text.c_str());
  }
  else if (key == "kind")
  {
    dep->source_file_type =
      (FILE_TYPE) value_of(next_part(rest, ' '), file_types, FILE_UNKNOWN);
    dep->dest_file_type =
      (FILE_TYPE) value_of(next_part(rest, ' '), file_types, FILE_UNKNOWN);
    dep->compile_id =
      (COMPILE_ID) value_of(next_part(rest, ' '), compile_ids,
                            COMPILE_UNKNOWN);
  }
  else if (key == "compiler_type")
    dep->compiler_type =
      (COMPILER_TYPE) value_of(value, compiler_types, COMPILER_AUTO);
  else if (key == "compiler")
    dep->compiler = string_dup(text.c_str());
  else if (key == "error_type")
    dep->error_type = (ERROR_TYPE) value_of(value, error_types, ERROR_AUTO);
  else if (key == "error_check")
    dep->error_check = string_dup(text.c_str());
  else if (key == "exclude_from_link")
    dep->exclude_from_link = atoi(value.c_str()) != 0;
  else if (key == "rebuild_only_nonexistant")
    dep->rebuild_only_nonexistant = atoi(value.c_str()) != 0;
  else if (key == "old_project_path")
    dep->new_project_dep = atoi(value.c_str()) == 0;
  else if (key == "option")
    dep->local_options->insert(string_dup(text.c_str()));
  else if (key == "needs")
  {
    TDependency *sub = new TDependency();

    InitFName(sub->dest_name, text.c_str());
    sub->dest_file_type = FILE_HEADER;
    sub->compile_id = COMPILE_NONE;
    if (!dep->dependencies)
      dep->dependencies = new TDepCollection(5, 5);
    dep->dependencies->insert(sub);
  }
}

void
Reader::setting(const string & key, const string & value)
{
  TOptions *opt = prj->options;
  string text = unescape(value);

#define F(name, l) if (key == #name) { list(key, value, opt->l); return; }
  TEXT_LISTS(F)
#undef F
#define F(name, l) if (word(key, value, #name, opt->l)) return;
  WORD_LISTS(F)
#undef F
#define F(name, l, func) if (flag(key, value, #name, opt->l)) return;
  FLAG_LISTS(F)
#undef F
  if (key == "main_function")
    string_dup(prj->main_function, text.c_str());
  else if (key == "file_mask")
    string_dup(prj->defaultprojectmask, text.c_str());
  else if (key == "libs")
    opt->libs = bits_of(value, no_names);
  else if (key == "options")
    opt->debug_level = bits_of(value, options_names);
  else if (key == "options1")
    prj->options1 = bits_of(value, options1_names);
  else if (key == "options2")
    prj->options2 = bits_of(value, no_names);
  else if (key == "private_options")
    prj->private_options = bits_of(value, private_names);
  else if (key == "screen_mode")
    prj->screen_mode = atoi(value.c_str());
  else if (key == "max_closed_windows")
    prj->max_closed_windows = atoi(value.c_str());
  else if (key == "info_file")
    list(key, value, prj->info_files);
  else if (key == "info_search_mode")
    prj->info_search_mode = atoi(value.c_str());
  else if (key == "info_search_options")
    prj->info_search_options = atoi(value.c_str());
  else if (key == "fuzzy_value")
    prj->fuzzy_value = atoi(value.c_str());
  else if (key == "print_setup")
  {
    string data, good = print_setup();

    for (size_t i = 0; i + 1 < value.size(); i += 2)
      data += (char) strtol(value.substr(i, 2).c_str(), NULL, 16);
    if (data.size() >= 40)      // the fixed part
      set_print_setup(data);
  }
}

/*
  An old binary project has the flags known when it was created, many of them
  no longer exist. Use the current lists with the flags and words that were
  selected or added.
*/
void
UpdateKnownFlags(TProject * prj)
{
  TProject *def = default_project();
  int i;

#define F(name, l, func) \
  if (prj->options->l) \
  { \
    TFlagCollection *old = prj->options->l, *now = def->options->l; \
    for (i = 0; i < old->getCount(); i++) \
    { \
      TFlagEntry *f = (TFlagEntry *) old->at(i), *g; \
      string data; \
      if (!f->activated) \
        continue; \
      g = find_flag(now, f); \
      if (!g) \
      { \
        g = new TFlagEntry(f); \
        now->insert(g); \
      } \
      g->activated = True; \
      if (flag_data(f, data)) \
        set_flag_data(g, data); \
    } \
    prj->options->l = now; \
    def->options->l = old; \
  }
  FLAG_LISTS(F)
#undef F
#define F(name, l) \
  if (prj->options->l) \
    for (i = 0; i < def->options->l->getCount(); i++) \
    { \
      const char *w = (const char *) def->options->l->at(i); \
      if (!has_text(prj->options->l, w)) \
        prj->options->l->insert(newStr(w)); \
    }
  WORD_LISTS(F)
#undef F
  destroy(def);
}

/*
  Returns NULL if the file can't be used. In this case new_version tells if it
  was written by a newer RHIDE.
*/
TProject *
ReadTextProject(const char *name, bool & new_version)
{
  string text;
  Reader r;
  TDependency *stack[21];       // the item that is read at each level
  int depth = 0;
  size_t pos;
  bool in_items = false;

  new_version = false;
  if (!read_file(name, text))
    return NULL;
  if (atoi(text.c_str() + sizeof(TEXT_IDENT) - 1) > TEXT_VERSION)
  {
    new_version = true;
    return NULL;
  }
  PrintSetDefaults();
  r.prj = default_project();
  stack[0] = r.prj;
  InitFName(r.prj->source_name, "");
  InitFName(r.prj->dest_name, "");
  for (pos = 0; pos < text.size();)
  {
    size_t end = text.find('\n', pos);
    string line = trim(text.substr(pos, end == string::npos ? end :
                                   end - pos));

    pos = end == string::npos ? text.size() : end + 1;
    if (line.empty() || line[0] == '#')
      continue;
    if (line[0] == '[')
    {
      r.finish(stack, depth, in_items);
      in_items = line.compare(0, 5, "[item") == 0;
      if (!in_items)
      {
        depth = 0;
        continue;
      }
      int level = line.size() > 6 ? atoi(line.c_str() + 5) : 1;

      if (level < 1)
        level = 1;
      if (level > depth + 1)
        level = depth + 1;
      if (level > 20)
        level = 20;
      depth = level;
      stack[depth] = new TDependency();
      InitFName(stack[depth]->source_name, "");
      InitFName(stack[depth]->dest_name, "");
      continue;
    }
    size_t eq = line.find('=');

    if (eq == string::npos)
      continue;
    string key = trim(line.substr(0, eq)), value = trim(line.substr(eq + 1));

    r.dependency(stack[depth], key, value);
    if (!in_items)
      r.setting(key, value);
  }
  r.finish(stack, depth, in_items);
  if (r.prj->pr.pr_VarFilenames && expand_filenames)
  {
    expand_filenames(r.prj);
    r.prj->pr.pr_VarFilenames = 0;
  }
  return r.prj;
}

/* ------------------------------------------------- compile_commands.json */

static string
json(const char *s)
{
  string r = "\"";

  for (; *s; s++)
  {
    char buffer[10];

    if (*s == '"' || *s == '\\')
      r += string("\\") + *s;
    else if ((unsigned char) *s < 32)
    {
      sprintf(buffer, "\\u%04x", *s);
      r += buffer;
    }
    else
      r += *s;
  }
  return r + "\"";
}

static void
add_commands(string & out, int depth)
{
  int i, count = Project.dependencies ? Project.dependencies->getCount() : 0;
  char *cwd = getcwd(NULL, 0);

  for (i = 0; i < count; i++)
  {
    TDependency *dep = (TDependency *) Project.dependencies->at(i);

    switch (dep->compile_id)
    {
      case COMPILE_C:
      case COMPILE_CC:
      case COMPILE_OBJC:
      case COMPILE_C_LIKE:
      case COMPILE_CC_LIKE:
        {
          Boolean is_user;
          char *spec = GetCompilerSpec(dep, is_user), *command, *source;

          if (!spec)
            break;
          command = BuildCompiler(dep, spec);
          FindFile(FName(dep->source_name), source);
          out += string(out.empty()? "" : ",\n") +
            "  {\n    \"directory\": " + json(cwd) +
            ",\n    \"command\": " + json(trim(command).c_str()) +
            ",\n    \"file\": " + json(source) + "\n  }";
          string_free(spec);
          string_free(command);
          string_free(source);
        }
        break;
      case COMPILE_PROJECT:
        // the limit is for projects that include each other
        if (depth < 20 && _PushProject(dep) == True)
        {
          add_commands(out, depth + 1);
          _PopProject();
        }
        break;
      default:
        break;
    }
  }
  free(cwd);
}

/*
  Used by clangd, clang-tidy and other tools to know how to compile each
  file. See https://clang.llvm.org/docs/JSONCompilationDatabase.html
*/
bool
WriteCompileCommands(const char *name)
{
  string out;
  FILE *f;
  bool ok;

  add_commands(out, 0);
  out = out.empty()? "[\n]\n" : "[\n" + out + "\n]\n";
  f = strcmp(name, "-") ? fopen(name, "w") : stdout;
  if (!f)
    return false;
  ok = fwrite(out.data(), 1, out.size(), f) == out.size();
  if (f != stdout)
    ok = fclose(f) == 0 && ok;
  return ok;
}
