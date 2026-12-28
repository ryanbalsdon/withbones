#ifndef EDITOR_DIALOGS_H
#define EDITOR_DIALOGS_H

// Everything that opens in front of the editor: files, questions and help. These also look
// after unsaved changes, so call them instead of project_open and project_new.

#include <stdbool.h>
#include <withbones/types.h>

void dialogs_new(void);
void dialogs_open(void);
// Opens a sprite or a picture, after asking about unsaved changes.
void dialogs_open_path(const char* path);
void dialogs_save(bool asks_for_name);
void dialogs_help(void);
void dialogs_welcome(void);
void dialogs_quit(void);

void dialogs_run(wb_rect_t window);
// Whether one is open, so that shortcuts should wait.
bool dialogs_are_open(void);
bool dialogs_should_quit(void);

#endif
