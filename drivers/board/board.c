/*
 * Which board this is (board/board.h): the row of the generated table whose name the loader put in
 * /chosen/darwin-board. Also as sysctls, for user space and for a person at a shell:
 *
 *   hw.board.name          the package's name; "unknown" when the loader named none or the table has not got it
 *   hw.board.soc           "sm7350"
 *   hw.board.description   "Maker Model"
 *   hw.board.features      "cpufreq-epss ddr-rpmh ..."
 *
 * The table is made when the kernel is built (tools/boards.py gen, by kernel/build.sh), with a row for
 * every device package that was there. A phone the kernel was not built with comes with the boot instead:
 * OpenCore puts its description into the boot image, the loader hands it over (/chosen/opencore-board), and
 * it is read here (opencore_import.c). When both are there, the boot's is taken, as a PC's config.plist is.
 *
 * The boot arguments can leave drivers out of one boot, the board's description unchanged, for finding the driver a
 * boot stops in. -x is safe mode, as on a Mac: none of the board's drivers is started.
 * driver_block=NAME[,NAME] leaves out the drivers named, as hw.board.features names them.
 * Every driver asks darwin_board_has(), so this is the one place.
 */
#include <libkern/libkern.h>
#include <machine/machine_routines.h>
#include <pexpert/device_tree.h>
#include <pexpert/pexpert.h>
#include <sys/sysctl.h>
#include <sys/systm.h>

#include "kernel.h"
#include "board.h"
#include "board_table.h"
#include "opencore_import.h"

static const struct darwin_board *found;
static bool looked;
static uint32_t blocked;                /* the features the boot arguments leave out */

/* the board of the boot's description, and what it says that this kernel does not know */
static struct darwin_board imported;
static char imported_strings[4096];
static unsigned imported_skipped;

/*
 * Is this the board the loader named (/chosen/darwin-board, a string with its end)? The name is the
 * loader's word and nothing else is: a board is never inferred from hw.machine, which is an iPhone's
 * for Darwin's sake, and a machine whose loader named none is no board at all -- which is not permission
 * to touch anything of a phone.
 */
static bool
loader_named(const char *name)
{
	DTEntry chosen;
	const void *value;
	unsigned int size;
	size_t length = strlen(name) + 1;

	return SecureDTLookupEntry(NULL, "/chosen", &chosen) == kSuccess &&
	       SecureDTGetProperty(chosen, "darwin-board", &value, &size) == kSuccess &&
	       size == length && memcmp(value, name, length) == 0;
}

/* the board the boot described, if it did and its name is the one the loader gave itself */
static const struct darwin_board *
board_of_the_boot(void)
{
	DTEntry chosen;
	const void *value;
	unsigned int size;

	if (SecureDTLookupEntry(NULL, "/chosen", &chosen) != kSuccess ||
	    SecureDTGetProperty(chosen, "opencore-board", &value, &size) != kSuccess ||
	    !darwin_board_import(value, size, &imported, imported_strings, sizeof(imported_strings), darwin_feature_names,
	    darwin_feature_count, &imported_skipped) || !loader_named(imported.name)) {
		return NULL;
	}
	return &imported;
}

/* the feature bit of NAME, length characters of it; 0 for a name no driver has */
static uint32_t
feature_called(const char *name, size_t length)
{
	for (unsigned bit = 0; bit < darwin_feature_count; bit++) {
		if (strlen(darwin_feature_names[bit]) == length && memcmp(darwin_feature_names[bit], name, length) == 0) {
			return 1u << bit;
		}
	}
	return 0;
}

static uint32_t
blocked_by_the_boot_args(void)
{
	char names[DARWIN_FEATURES_TEXT];
	uint32_t mask = 0;
	int safe;

	if (PE_parse_boot_argn("-x", &safe, sizeof(safe))) {
		return ~0u;
	}
	if (PE_parse_boot_arg_str("driver_block", names, sizeof(names))) {
		for (const char *at = names; *at != 0;) {
			size_t length = 0;

			while (at[length] != 0 && at[length] != ',') {
				length++;
			}
			mask |= feature_called(at, length);
			at += length + (at[length] == ',');
		}
	}
	return mask;
}

const struct darwin_board *
darwin_board(void)
{
	if (!looked) {
		/* (the first call is darwin_board_init's, early in the boot, on the one processor there is then) */
		found = board_of_the_boot();
		blocked = blocked_by_the_boot_args();
		for (unsigned i = 0; found == NULL && i < darwin_board_count; i++) {
			if (loader_named(darwin_boards[i].name)) {
				found = &darwin_boards[i];
				break;
			}
		}
		looked = true;
	}
	return found;
}

bool
darwin_board_has(uint32_t feature)
{
	const struct darwin_board *board = darwin_board();

	return board != NULL && (board->features & ~blocked & feature) != 0;
}

unsigned
darwin_board_cpu_groups(void)
{
	const struct darwin_board *board = darwin_board();
	unsigned groups = 0;

	while (board != NULL && groups < DARWIN_CPU_GROUPS && board->cpufreq.domain_cores[groups] != 0) {
		groups++;
	}
	return groups;
}

int
darwin_board_cpu_group_of(unsigned core)
{
	const struct darwin_board *board = darwin_board();
	unsigned first = 0;

	for (unsigned group = 0; board != NULL && group < DARWIN_CPU_GROUPS && board->cpufreq.domain_cores[group] != 0; group++) {
		if (core < first + board->cpufreq.domain_cores[group]) {
			return (int)group;
		}
		first += board->cpufreq.domain_cores[group];
	}
	return -1;
}

/* "cpufreq-epss ddr-rpmh", or "": the names of the features in MASK */
static void
features_text(uint32_t mask, char *text, size_t size)
{
	size_t at = 0;

	text[0] = 0;
	for (unsigned bit = 0; bit < darwin_feature_count; bit++) {
		if (mask & (1u << bit)) {
			at += (size_t)snprintf(text + at, size - at, "%s%s", at ? " " : "", darwin_feature_names[bit]);
			if (at >= size) {
				break;
			}
		}
	}
}

/* into the loader's log, and onto the console once it can be */
static void
board_say(const char *line)
{
	for (const char *c = line; *c != 0; c++) {
		loader_log_putc(*c);
	}
	if (ml_get_interrupts_enabled()) {
		printf("%s", line);
	}
}

void
darwin_board_init(void)
{
	const struct darwin_board *board = darwin_board();
	char features[DARWIN_FEATURES_TEXT], line[160 + DARWIN_FEATURES_TEXT];   /* (a board with every feature fits) */

	features_text(board != NULL ? board->features & ~blocked : 0, features, sizeof(features));
	if (board != NULL) {
		/* (the SoC only when it is named apart from the board: a package's soc.dtsi takes the board's name) */
		bool soc_of_its_own = strcmp(board->soc, board->name) != 0;

		snprintf(line, sizeof(line), "board: %s (%s%s%s): %s\n", board->name, board->description,
		    soc_of_its_own ? ", " : "", soc_of_its_own ? board->soc : "", features[0] ? features : "no features listed");
		if (board == &imported) {
			size_t at = strlen(line) - 1;           /* over the line's end */

			if (imported_skipped == 0) {
				snprintf(line + at, sizeof(line) - at, " (from OpenCore's boot data)\n");
			} else {
				snprintf(line + at, sizeof(line) - at, " (from OpenCore's boot data; %u of it not understood)\n",
				    imported_skipped);
			}
		}
	} else {
		snprintf(line, sizeof(line), "board: not one of the %u this kernel knows (/chosen/darwin-board): no device "
		    "of a phone is touched\n", darwin_board_count);
	}
	board_say(line);
	if (board != NULL && (board->features & blocked) != 0) {
		features_text(board->features & blocked, features, sizeof(features));
		snprintf(line, sizeof(line), "board: switched off for this boot by the boot arguments: %s\n", features);
		board_say(line);
	}
}

SYSCTL_NODE(_hw, OID_AUTO, board, CTLFLAG_RD | CTLFLAG_LOCKED, 0, "the board this kernel runs on");

static int
sysctl_board SYSCTL_HANDLER_ARGS
{
#pragma unused(oidp, arg1)
	const struct darwin_board *board = darwin_board();
	char features[DARWIN_FEATURES_TEXT];
	const char *text;

	switch (arg2) {
	case 0: text = board ? board->name : "unknown"; break;
	case 1: text = board ? board->soc : "unknown"; break;
	case 2: text = board ? board->description : "unknown"; break;
	default:
		features_text(board != NULL ? board->features & ~blocked : 0, features, sizeof(features));
		text = features;
		break;
	}
	return SYSCTL_OUT(req, text, strlen(text) + 1);
}

SYSCTL_PROC(_hw_board, OID_AUTO, name, CTLTYPE_STRING | CTLFLAG_RD | CTLFLAG_LOCKED, NULL, 0, sysctl_board, "A", "");
SYSCTL_PROC(_hw_board, OID_AUTO, soc, CTLTYPE_STRING | CTLFLAG_RD | CTLFLAG_LOCKED, NULL, 1, sysctl_board, "A", "");
SYSCTL_PROC(_hw_board, OID_AUTO, description, CTLTYPE_STRING | CTLFLAG_RD | CTLFLAG_LOCKED, NULL, 2, sysctl_board, "A", "");
SYSCTL_PROC(_hw_board, OID_AUTO, features, CTLTYPE_STRING | CTLFLAG_RD | CTLFLAG_LOCKED, NULL, 3, sysctl_board, "A", "");
