#ifndef EDITOR_TIDY_H
#define EDITOR_TIDY_H

// Lays out a sprite's JSON for people to read, and to give small differences in Git.

// Free the result. Returns NULL if memory runs out.
char* tidy_json(const char* compact);

#endif
