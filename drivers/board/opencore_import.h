/*
 * The board as OpenCore hands it over: /chosen/opencore-board, the text tools/boarddata.py writes into the EFI folder,
 * read into a struct hakios_board (board.h). So one built kernel boots a phone it was not built with: the phone is
 * described beside it, as a PC's is beside OpenCore.
 *
 * Compiled by the host tests as well (workbench/opencore_import_test.c).
 */
#ifndef _HAKIOS_OPENCORE_IMPORT_H
#define _HAKIOS_OPENCORE_IMPORT_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

struct hakios_board;

#define HAKIOS_OPENCORE_MAGIC "hakios-board 1"

/* what a member of struct hakios_board is (board_fields.h) */
enum {
	HAKIOS_FIELD_UINT,
	HAKIOS_FIELD_INT,
	HAKIOS_FIELD_STRING,            /* a const char *: the text is kept beside the board */
	HAKIOS_FIELD_CHARS,             /* an array of characters within the board */
};

struct hakios_field {
	const char *path;               /* "gpu.speeds_khz[]": [] stands for an index */
	uint32_t offset;                /* of the first element */
	uint8_t kind;
	uint8_t size;                   /* of one element; of the whole array of characters */
	uint16_t count[2];              /* how many each [] may name ... */
	uint32_t stride[2];             /* ... and how far one is from the next */
};

/*
 * TEXT (SIZE bytes) into BOARD, whose strings are kept in STRINGS (ROOM bytes): both are written over. Lines the
 * loader reads ("loader.") are passed over; a line that names nothing this kernel has, or does not fit it, is counted
 * in *SKIPPED and passed over. FEATURES are the features' names by their bit. False for text that is not a board's:
 * no magic line, or no name.
 */
bool hakios_board_import(const char *text, size_t size, struct hakios_board *board, char *strings, size_t room,
    const char *const *features, unsigned feature_count, unsigned *skipped);

#endif /* _HAKIOS_OPENCORE_IMPORT_H */
