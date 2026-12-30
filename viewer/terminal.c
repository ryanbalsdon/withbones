// See terminal.h.
//
// A command to the terminal starts with ESC _G and ends with ESC \. Between those are its settings, such as
// a=T, and then the picture's pixels, compressed and in base64. A long one is split between several commands.
// The terminal answers each picture in the same way, with OK or a problem.
//
// The first picture is placed on the screen, and the later ones only change what is in it. That way the
// cursor can stay below it, where a phone scrolls to keep it above the keyboard.
//
// https://sw.kovidgoyal.net/kitty/graphics-protocol describes all of it.

#include "terminal.h"
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <zlib.h>

enum { PART_SIZE = 3072 };   // in bytes. That is 4096 letters of base64, the most in one command
enum { MOST_PICTURES = 30 }; // in a second
// In a second too. The terminal may take pictures faster than it can show them, and then stop to catch up.
enum { MOST_BYTES = 3000000 };
enum { ANSWER_SECONDS = 30 }; // how long a slow connection has to take one picture

// What the terminal sends us. Keys arrive between its answers.
typedef enum { NOTHING, PICTURE_WORKED, PICTURE_FAILED, DESCRIPTION, KEY } answer_t;

static int terminal = -1;
static FILE* output;
static struct termios old_settings;
static bool has_picture, has_key;
static unsigned int* shown; // the last picture's pixels
static int written;         // how many bytes it took
static double last_wait;    // when it ended, in seconds

static bool ask_for_pictures(void);
static double get_seconds(void);
static int count_rows(int width, int height);
static unsigned int* find_changes(const unsigned char* pixels, size_t count);
static unsigned char* compress_picture(const unsigned int* pixels, int width, int height, int* length);
static void write_picture(const char* settings, const char* later_settings, const unsigned char* bytes,
                          int size);
static void write_base64(const unsigned char* bytes, int count);
static answer_t read_answer(void);
static char read_letter(void);

bool terminal_open(void)
{
  terminal = open("/dev/tty", O_RDWR);
  // A program in the background would be stopped if it used the terminal.
  const bool is_ours = terminal >= 0 && tcgetpgrp(terminal) == getpgrp();
  if (is_ours && tcgetattr(terminal, &old_settings) == 0) output = fdopen(dup(terminal), "w");
  if (output != NULL && ask_for_pictures()) return true;
  terminal_close();
  return false;
}

static bool ask_for_pictures(void)
{
  // Get keys and answers at once, without showing them. Ctrl+C is a key too, so that we can clean up.
  struct termios settings = old_settings;
  settings.c_lflag &= ~(ICANON | ECHO | ISIG);
  tcsetattr(terminal, TCSAFLUSH, &settings);

  // Ask whether a picture of one pixel would work. Terminals that do not know what that means say nothing, so
  // also ask for a description, which they all have.
  fprintf(output, "\033_Ga=q,i=1,s=1,v=1,f=24;AAAA\033\\\033[c");
  fflush(output);
  bool works = false;
  answer_t answer;
  do
  {
    answer = read_answer();
    if (answer == PICTURE_WORKED) works = true;
  } while (answer != DESCRIPTION && answer != NOTHING);
  return works;
}

bool terminal_show(const unsigned char* pixels, int width, int height)
{
  unsigned int* changes = find_changes(pixels, (size_t)width * height);
  if (changes == NULL) return false;
  int length;
  unsigned char* picture = compress_picture(changes, width, height, &length);
  free(changes);
  if (picture == NULL) return false;
  char settings[96];
  if (!has_picture)
  {
    // Make room first, because the screen scrolls if there is not enough below.
    const int rows = count_rows(width, height);
    for (int i = 0; i < rows; i++)
      fprintf(output, "\n");
    fprintf(output, "\r\033[%dA", rows);
    snprintf(settings, sizeof(settings), "a=T,i=1,C=1,r=%d,f=32,o=z,s=%d,v=%d,", rows, width, height);
    write_picture(settings, "", picture, length);
    fprintf(output, "\r\033[%dB", rows);
  }
  else
  {
    snprintf(settings, sizeof(settings), "a=f,i=1,r=1,f=32,o=z,s=%d,v=%d,", width, height);
    write_picture(settings, "a=f,", picture, length);
  }
  free(picture);
  has_picture = true;
  written = length / 3 * 4; // in base64
  fflush(output);

  // Always wait for the answer, or it would end up in the shell after we have gone.
  answer_t answer = read_answer();
  while (answer == KEY || answer == DESCRIPTION)
  {
    if (answer == KEY) has_key = true;
    answer = read_answer();
  }
  return answer == PICTURE_WORKED;
}

void terminal_wait(void)
{
  const double least = 1.0 / MOST_PICTURES, needed = (double)written / MOST_BYTES;
  const double left = last_wait + (needed > least ? needed : least) - get_seconds();
  if (left > 0) nanosleep(&(struct timespec){.tv_sec = left, .tv_nsec = (left - (int)left) * 1e9}, NULL);
  last_wait = get_seconds();
}

static double get_seconds(void)
{
  struct timespec now;
  clock_gettime(CLOCK_MONOTONIC, &now);
  return now.tv_sec + now.tv_nsec / 1e9;
}

bool terminal_has_key(void)
{
  return has_key;
}

void terminal_close(void)
{
  if (output != NULL)
  {
    fclose(output);
    tcsetattr(terminal, TCSAFLUSH, &old_settings);
  }
  if (terminal >= 0) close(terminal);
  output = NULL;
  terminal = -1;
  free(shown);
  shown = NULL;
  has_picture = has_key = false;
}

// ---- Write ----

// How many the largest picture with this shape covers, with room for the command above it and the next one
// below.
static int count_rows(int width, int height)
{
  struct winsize screen = {0};
  ioctl(terminal, TIOCGWINSZ, &screen);
  int rows = screen.ws_row > 3 ? screen.ws_row - 2 : 1;
  // Letters are about twice as high as they are wide, if the terminal does not say.
  float across = screen.ws_col / 2.0f;
  if (screen.ws_xpixel > 0 && screen.ws_ypixel > 0)
    across = (float)screen.ws_xpixel * screen.ws_row / screen.ws_ypixel;
  // That was for a square.
  across = across * height / width;
  if (across >= 1 && rows > across) rows = across;
  return rows;
}

// Leaves every pixel that is already on the screen transparent, because that takes almost no space. The
// terminal draws the rest over the last picture. Free the result afterwards.
static unsigned int* find_changes(const unsigned char* pixels, size_t count)
{
  if (shown == NULL) shown = calloc(count, sizeof(*shown));
  unsigned int* changes = malloc(count * sizeof(*changes));
  if (shown == NULL || changes == NULL)
  {
    free(changes);
    return NULL;
  }
  for (size_t i = 0; i < count; i++)
  {
    unsigned char color[4] = {[3] = 255};
    // Keep 32 shades of 256, which halves the size. The brightest one stays 255.
    for (int part = 0; part < 3; part++)
      color[part] = (pixels[i * 4 + part] & 0xF8) | pixels[i * 4 + part] >> 5;
    unsigned int pixel;
    memcpy(&pixel, color, sizeof(pixel));
    changes[i] = pixel == shown[i] ? 0 : pixel;
    shown[i] = pixel;
  }
  return changes;
}

// Puts the top row first. Free the result afterwards.
static unsigned char* compress_picture(const unsigned int* pixels, int width, int height, int* length)
{
  const uInt row = width * sizeof(*pixels);
  z_stream stream = {0};
  if (deflateInit2(&stream, Z_BEST_SPEED, Z_DEFLATED, MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK) return NULL;
  stream.avail_out = deflateBound(&stream, (uLong)row * height);
  unsigned char* result = malloc(stream.avail_out);
  stream.next_out = result;
  for (int y = height - 1; y >= 0 && result != NULL; y--)
  {
    stream.next_in = (Bytef*)(pixels + (size_t)y * width);
    stream.avail_in = row;
    deflate(&stream, y == 0 ? Z_FINISH : Z_NO_FLUSH);
  }
  *length = stream.total_out;
  deflateEnd(&stream);
  return result;
}

static void write_picture(const char* settings, const char* later_settings, const unsigned char* bytes,
                          int size)
{
  for (int start = 0; start < size; start += PART_SIZE)
  {
    const int left = size - start;
    fprintf(output, "\033_G%sm=%d;", start == 0 ? settings : later_settings, left > PART_SIZE);
    write_base64(bytes + start, left > PART_SIZE ? PART_SIZE : left);
    fprintf(output, "\033\\");
  }
}

// Every three bytes become four letters, and = fills up the last four.
static void write_base64(const unsigned char* bytes, int count)
{
  static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  for (int i = 0; i < count; i += 3)
  {
    const int second = i + 1 < count ? bytes[i + 1] : 0, third = i + 2 < count ? bytes[i + 2] : 0;
    const int bits = bytes[i] << 16 | second << 8 | third;
    fputc(letters[bits >> 18], output);
    fputc(letters[bits >> 12 & 63], output);
    fputc(i + 1 < count ? letters[bits >> 6 & 63] : '=', output);
    fputc(i + 2 < count ? letters[bits & 63] : '=', output);
  }
}

// ---- Read ----

static answer_t read_answer(void)
{
  char letter = read_letter();
  if (letter == '\0') return NOTHING;
  if (letter != '\033') return KEY;
  letter = read_letter();
  if (letter == '[')
  {
    // A description ends with c. Arrows and other special keys end with something else.
    do
      letter = read_letter();
    while (letter != '\0' && (letter < '@' || letter > '~'));
    return letter == 'c' ? DESCRIPTION : KEY;
  }
  if (letter != '_') return KEY;

  char text[256] = "";
  int length = 0;
  while ((letter = read_letter()) != '\0' && letter != '\033')
    if (length < (int)sizeof(text) - 1) text[length++] = letter;
  read_letter(); // the end of the ESC \.
  if (letter == '\0') return NOTHING;
  return strstr(text, ";OK") != NULL ? PICTURE_WORKED : PICTURE_FAILED;
}

// Returns '\0' if nothing comes.
static char read_letter(void)
{
  struct pollfd input = {.fd = terminal, .events = POLLIN};
  char letter;
  if (poll(&input, 1, ANSWER_SECONDS * 1000) <= 0 || read(terminal, &letter, 1) != 1) return '\0';
  return letter;
}
