/* Minimal stand-in for Haiku's <DataIO.h>: BDataIO lives in StubBe.h. */
#ifndef BEATADDICT_STUB_DATA_IO_H
#define BEATADDICT_STUB_DATA_IO_H

#include "StubBe.h"

class BPositionIO : public BDataIO {
public:
	virtual ssize_t ReadAt(off_t position, void* buffer, size_t size) = 0;
	virtual ssize_t WriteAt(off_t position, const void* buffer, size_t size) = 0;
	virtual off_t Seek(off_t position, uint32 seekMode) = 0;
	virtual off_t Position() const = 0;
	virtual status_t SetSize(off_t size) = 0;
	virtual status_t GetSize(off_t* size) const;
	virtual ssize_t Read(void* buffer, size_t size);
	virtual ssize_t Write(const void* buffer, size_t size);
};

class BMallocIO : public BPositionIO {
public:
	BMallocIO();

	virtual ssize_t ReadAt(off_t position, void* buffer, size_t size);
	virtual ssize_t WriteAt(off_t position, const void* buffer, size_t size);
	virtual off_t Seek(off_t position, uint32 seekMode);
	virtual off_t Position() const;
	virtual status_t SetSize(off_t size);
	virtual status_t GetSize(off_t* size) const;

	void* Buffer() const;
	size_t BufferLength() const;
};

#endif
