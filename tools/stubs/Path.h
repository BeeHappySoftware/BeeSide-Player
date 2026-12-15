/*
 * Path.h — hand-written subset of <Path.h> for the host-side syntax check.
 */

#ifndef BEATADDICT_STUB_PATH_H
#define BEATADDICT_STUB_PATH_H

#include "StubBe.h"

class BPath {
public:
	BPath();
	BPath(const BPath& path);
	BPath& operator=(const BPath& path);

	status_t SetTo(const char* path, const char* leaf = NULL,
		bool normalize = false);
	status_t Append(const char* leaf, bool normalize = false);
	const char* Path() const;
	status_t InitCheck() const;

private:
	char fPath[1024];
};

#endif // BEATADDICT_STUB_PATH_H
