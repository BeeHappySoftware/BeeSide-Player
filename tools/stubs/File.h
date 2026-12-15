/*
 * File.h — hand-written subset of <File.h> for the host-side syntax check.
 * BFile has to live here rather than in StubBe.h because it derives from
 * BPositionIO, which only exists once DataIO.h is in scope.
 */

#ifndef BEATADDICT_STUB_FILE_H
#define BEATADDICT_STUB_FILE_H

#include "DataIO.h"

class BFile : public BPositionIO {
public:
	BFile();
	BFile(const char* path, uint32 openMode);
	BFile(const entry_ref* ref, uint32 openMode);
	status_t SetTo(const char* path, uint32 openMode);
	status_t SetTo(const entry_ref* ref, uint32 openMode);
	status_t InitCheck() const;

	virtual ssize_t ReadAt(off_t position, void* buffer, size_t size);
	virtual ssize_t WriteAt(off_t position, const void* buffer, size_t size);
	virtual off_t Seek(off_t position, uint32 seekMode);
	virtual off_t Position() const;
	virtual status_t SetSize(off_t size);
	virtual status_t GetSize(off_t* size) const;
};

#endif // BEATADDICT_STUB_FILE_H
