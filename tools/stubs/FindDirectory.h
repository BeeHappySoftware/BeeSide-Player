/*
 * FindDirectory.h — hand-written subset of <FindDirectory.h> for the
 * host-side syntax check.
 */

#ifndef BEATADDICT_STUB_FIND_DIRECTORY_H
#define BEATADDICT_STUB_FIND_DIRECTORY_H

#include "Path.h"

#include <sys/types.h>

enum directory_which {
	B_USER_SETTINGS_DIRECTORY = 1
};

status_t find_directory(directory_which which, BPath* path,
	bool createIt = false, dev_t device = -1);

#endif // BEATADDICT_STUB_FIND_DIRECTORY_H
