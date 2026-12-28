// How JSON is laid out
//
// tidy_json goes through the text once and only adds spaces. Everything gets its own line,
// except that each corner, layout and keyframe stays on one. Whole numbers lose their ".0".

#include "tidy.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  char* text;
  size_t length, room;
  bool ran_out;
} output_t;

static void add(output_t* out, const char* text, size_t length);
static void start_line(output_t* out, int depth);
static size_t string_length(const char* start);
static size_t plain_length(const char* start);

char* tidy_json(const char* compact)
{
  output_t out = {0};
  int depth = 0;
  int line_depth = 0; // of what is being kept on one line, or 0 if nothing is
  bool is_list_of_lines = false, is_layout = false;
  for (const char* next = compact; *next != '\0';)
  {
    size_t length = 1;
    switch (*next)
    {
    case '{':
    case '[':
      add(&out, next, 1);
      depth++;
      if (*next == '{' && line_depth == 0 && (is_list_of_lines || is_layout)) line_depth = depth;
      is_layout = false;
      if (line_depth == 0) start_line(&out, depth);
      break;
    case '}':
    case ']':
      if (line_depth == 0) start_line(&out, depth - 1);
      if (line_depth == depth) line_depth = 0;
      if (*next == ']') is_list_of_lines = false;
      depth--;
      add(&out, next, 1);
      break;
    case ',':
      add(&out, ",", 1);
      if (line_depth > 0) add(&out, " ", 1);
      if (line_depth == 0) start_line(&out, depth);
      break;
    case ':':
      add(&out, ": ", 2);
      break;
    case '"':
      length = string_length(next);
      // A name could be one of these words too, but a list never comes after a name.
      if (strncmp(next, "\"vertices\":[", 12) == 0 || strncmp(next, "\"keyframes\":[", 13) == 0)
        is_list_of_lines = true;
      if (strncmp(next, "\"layout\":{", 10) == 0) is_layout = true;
      add(&out, next, length);
      break;
    default:
      length = plain_length(next);
      bool is_whole = length > 2 && strncmp(next + length - 2, ".0", 2) == 0;
      if (is_whole && strncmp(next, "-0.0", length) == 0)
        add(&out, "0", 1);
      else
        add(&out, next, is_whole ? length - 2 : length);
      break;
    }
    next += length;
  }
  add(&out, "\n", 2); // with the zero at the end
  if (!out.ran_out) return out.text;
  free(out.text);
  return NULL;
}

// ---- Helpers ----

static void add(output_t* out, const char* text, size_t length)
{
  if (out->ran_out) return;
  if (out->length + length > out->room)
  {
    size_t room = (out->length + length) * 2 + 1024;
    char* larger = realloc(out->text, room);
    out->ran_out = larger == NULL;
    if (larger == NULL) return;
    out->text = larger;
    out->room = room;
  }
  memcpy(out->text + out->length, text, length);
  out->length += length;
}

static void start_line(output_t* out, int depth)
{
  add(out, "\n", 1);
  for (int i = 0; i < depth; i++)
    add(out, "  ", 2);
}

// With both of its quotes.
static size_t string_length(const char* start)
{
  size_t length = 1;
  while (start[length] != '"' && start[length] != '\0')
    length += start[length] == '\\' ? 2 : 1;
  return length + 1;
}

// Of a number, true, false or null.
static size_t plain_length(const char* start)
{
  return strcspn(start, ",:{}[]\"");
}
