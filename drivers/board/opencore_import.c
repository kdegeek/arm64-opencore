/*
 * Reading the board OpenCore handed over (opencore_import.h). The members of struct darwin_board and where they lie
 * are board_fields.h, made from board.h when the kernel is built (tools/boards.py gen), so a member added to the
 * struct is imported without anything written here.
 *
 * The text is the boot image's: whoever made the image describes the phone, as whoever builds a kernel does in its
 * table. It is read with every length held to what is there; nothing is allocated, for this runs before there is
 * anything to allocate from.
 */
#include <libkern/libkern.h>
#include <sys/systm.h>

#include "board.h"
#include "opencore_import.h"
#include "board_fields.h"

#define FIELDS (sizeof(darwin_fields) / sizeof(darwin_fields[0]))

static bool
digit_of(char c, unsigned base, unsigned *value)
{
	unsigned v = c >= '0' && c <= '9' ? (unsigned)(c - '0') : c >= 'a' && c <= 'f' ? (unsigned)(c - 'a' + 10) :
	    c >= 'A' && c <= 'F' ? (unsigned)(c - 'A' + 10) : 16;

	*value = v;
	return v < base;
}

/* The whole of TEXT (LENGTH characters) as a number: decimal or 0x, with a minus. */
static bool
number_of(const char *text, size_t length, uint64_t *value, bool *negative)
{
	size_t at = 0;
	unsigned base = 10, digit;
	uint64_t n = 0;

	*negative = length > 0 && text[0] == '-';
	at += *negative ? 1 : 0;
	if (at + 2 <= length && text[at] == '0' && text[at + 1] == 'x') {
		base = 16;
		at += 2;
	}
	if (at == length) {
		return false;
	}
	for (; at < length; at++) {
		if (!digit_of(text[at], base, &digit) || n > (UINT64_MAX - digit) / base) {
			return false;
		}
		n = n * base + digit;
	}
	*value = n;
	return true;
}

/* Whether KEY names FIELD, and how far from its first element: "a.b[2].c[0]" against "a.b[].c[]". */
static bool
names_field(const struct darwin_field *field, const char *key, size_t length, size_t *offset)
{
	const char *pattern = field->path;
	size_t at = 0, from = field->offset;
	unsigned level = 0;

	while (*pattern != 0) {
		if (pattern[0] == '[' && pattern[1] == ']') {
			size_t index = 0, digits = 0;
			unsigned digit;

			if (level >= 2 || at >= length || key[at] != '[') {
				return false;
			}
			for (at++; at < length && digit_of(key[at], 10, &digit); at++, digits++) {
				index = index * 10 + digit;
				if (index > UINT16_MAX) {
					return false;
				}
			}
			if (digits == 0 || at >= length || key[at] != ']' || index >= field->count[level]) {
				return false;
			}
			from += index * field->stride[level];
			at++;
			pattern += 2;
			level++;
		} else if (at < length && key[at] == *pattern) {
			at++;
			pattern++;
		} else {
			return false;
		}
	}
	*offset = from;
	return at == length;
}

static bool
set_field(const struct darwin_field *field, char *to, const char *value, size_t length, char *strings, size_t room,
    size_t *used)
{
	uint64_t n;
	bool negative;

	switch (field->kind) {
	case DARWIN_FIELD_STRING:
		if (*used >= room || length >= room - *used) {
			return false;
		}
		memcpy(strings + *used, value, length);
		strings[*used + length] = 0;
		*(const char **)(void *)to = strings + *used;
		*used += length + 1;
		return true;
	case DARWIN_FIELD_CHARS:
		if (length >= field->size) {
			return false;
		}
		memset(to, 0, field->size);
		memcpy(to, value, length);
		return true;
	case DARWIN_FIELD_UINT:
	case DARWIN_FIELD_INT: {
		if (field->size == 0 || field->size > 8 || !number_of(value, length, &n, &negative)) {
			return false;
		}
		unsigned bits = 8u * field->size;

		if (field->kind == DARWIN_FIELD_UINT) {
			if (negative || (bits < 64 && (n >> bits) != 0)) {
				return false;
			}
		} else {
			uint64_t most = (1ULL << (bits - 1)) - (negative ? 0 : 1);

			if (n > most) {
				return false;
			}
			n = negative ? 0 - n : n;
		}
		memcpy(to, &n, field->size);    /* (little-endian, as every machine this runs on) */
		return true;
	}
	default:
		return false;
	}
}

/* "features a b c": the bits of the names this kernel knows */
static unsigned
set_features(struct darwin_board *board, const char *value, size_t length, const char *const *features,
    unsigned feature_count)
{
	unsigned unknown = 0;

	for (size_t at = 0; at < length;) {
		size_t end = at;
		unsigned bit;

		while (end < length && value[end] != ' ') {
			end++;
		}
		if (end > at) {
			for (bit = 0; bit < feature_count && bit < 32; bit++) {
				if (strlen(features[bit]) == end - at && memcmp(features[bit], value + at, end - at) == 0) {
					board->features |= 1u << bit;
					break;
				}
			}
			unknown += bit >= feature_count || bit >= 32;
		}
		at = end + 1;
	}
	return unknown;
}

bool
darwin_board_import(const char *text, size_t size, struct darwin_board *board, char *strings, size_t room,
    const char *const *features, unsigned feature_count, unsigned *skipped)
{
	size_t magic = strlen(DARWIN_OPENCORE_MAGIC), used = 0;

	*skipped = 0;
	memset(board, 0, sizeof(*board));
	if (size <= magic || memcmp(text, DARWIN_OPENCORE_MAGIC, magic) != 0 || text[magic] != '\n') {
		return false;
	}
	for (size_t at = magic + 1; at < size;) {
		size_t end = at, key_end;

		while (end < size && text[end] != '\n' && text[end] != 0) {
			end++;
		}
		for (key_end = at; key_end < end && text[key_end] != ' '; key_end++) {
		}
		const char *key = text + at, *value = text + (key_end < end ? key_end + 1 : end);
		size_t key_length = key_end - at, value_length = (size_t)(text + end - value);

		if (key_length == 8 && memcmp(key, "features", 8) == 0) {
			*skipped += set_features(board, value, value_length, features, feature_count);
		} else if (key_length != 0 && !(key_length > 7 && memcmp(key, "loader.", 7) == 0)) {
			size_t offset = 0;
			unsigned i;

			for (i = 0; i < FIELDS && !names_field(&darwin_fields[i], key, key_length, &offset); i++) {
			}
			if (i == FIELDS || !set_field(&darwin_fields[i], (char *)board + offset, value, value_length, strings,
			    room, &used)) {
				(*skipped)++;
			}
		}
		if (end < size && text[end] == 0) {
			break;
		}
		at = end + 1;
	}
	return board->name != NULL && board->name[0] != 0 && board->soc != NULL && board->description != NULL;
}
