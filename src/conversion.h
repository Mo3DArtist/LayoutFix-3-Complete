#ifndef LAYOUTFIX_CONVERSION_H
#define LAYOUTFIX_CONVERSION_H
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

enum { LF_CONTEXT = 384, LF_LIMIT = 512, LF_TEXT = LF_LIMIT + 1, LF_MAP_CAP = 192 };
typedef struct { wchar_t from[4]; unsigned char size; wchar_t to; } KeyPair;
typedef struct { KeyPair pairs[LF_MAP_CAP]; int count; } KeyMap;
typedef struct { int start; wchar_t result[LF_TEXT]; } Suggestion;

size_t lf_len(const wchar_t *s);
bool lf_equal(const wchar_t *a, const wchar_t *b);
void lf_copy(wchar_t *dest, size_t cap, const wchar_t *src);
bool lf_boundary(wchar_t c);
void lf_add_key(KeyMap *map, const wchar_t *from, int len, wchar_t to);
typedef enum { TO_ENGLISH, TO_ARABIC } Direction;
bool lf_suggest(const KeyMap *map, const wchar_t *text, Direction direction,
                bool clipped_left, Suggestion *out);
#endif
