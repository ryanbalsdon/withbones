// How JSON is laid out
//
// tidy_json goes through the text once and only adds spaces. Each layer and each keyframe gets a
// line, with its numbers beside it. The lists of them are open, which means that everything in
// them starts a new line, and so are the whole file and the layers of an animation.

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

static bool should_open(const char* compact, const char* bracket, bool is_in_layers);
static bool ends_with(const char* start, const char* end, const char* words);
static void add(output_t* out, const char* text, size_t length);
static void start_line(output_t* out, int depth);
static size_t string_length(const char* start);
static size_t plain_length(const char* start);

char* tidy_json(const char* compact)
{
  output_t out = {0};
  // One letter for each bracket that has not ended: an 'o' if it is open, an 'l' if it is open and
  // holds the layers of an animation, or a '-' if it stays on one line.
  output_t brackets = {0};
  add(&brackets, "-", 1); // around the whole text
  int depth = 0;          // how many are open
  for (const char* next = compact; *next != '\0' && !brackets.ran_out;)
  {
    size_t length = 1;
    char around = brackets.text[brackets.length - 1];
    switch (*next)
    {
    case '{':
    case '[':
      bool opens = should_open(compact, next, around == 'l');
      bool holds_layers = opens && *next == '{' && next != compact;
      add(&brackets, holds_layers ? "l" : opens ? "o" : "-", 1);
      add(&out, next, 1);
      if (opens) start_line(&out, ++depth);
      break;
    case '}':
    case ']':
      if (around != '-') start_line(&out, --depth);
      brackets.length--;
      add(&out, next, 1);
      break;
    case ',':
      add(&out, ",", 1);
      if (around != '-') start_line(&out, depth);
      if (around == '-') add(&out, " ", 1);
      break;
    case ':':
      add(&out, ": ", 2);
      break;
    case '"':
      length = string_length(next);
      add(&out, next, length);
      break;
    default:
      length = plain_length(next);
      add(&out, next, length);
      break;
    }
    next += length;
  }
  add(&out, "\n", 2); // with the zero at the end
  bool worked = !out.ran_out && !brackets.ran_out;
  free(brackets.text);
  if (worked) return out.text;
  free(out.text);
  return NULL;
}

// ---- Helpers ----

// Whether what is in this bracket goes on lines of its own.
static bool should_open(const char* compact, const char* bracket, bool is_in_layers)
{
  if (bracket[1] == ']' || bracket[1] == '}') return false;
  if (bracket == compact) return true;
  if (is_in_layers) return true; // the keyframes of one layer
  return ends_with(compact, bracket, "\"layers\":") || ends_with(compact, bracket, "\"children\":") ||
         ends_with(compact, bracket, "\"animations\":");
}

static bool ends_with(const char* start, const char* end, const char* words)
{
  size_t length = strlen(words);
  return (size_t)(end - start) >= length && strncmp(end - length, words, length) == 0;
}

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
