/* Minimal stand-in for Haiku's <RWLocker.h>. */
#ifndef BEATADDICT_STUB_RW_LOCKER_H
#define BEATADDICT_STUB_RW_LOCKER_H

#include "StubBe.h"

class RWLocker {
public:
	RWLocker();
	virtual ~RWLocker();

	void Lock();
	void Unlock();

	status_t LockRead();
	status_t LockWrite();

	bool IsLocked() const;
	bool IsReadLocked() const;
	bool IsWriteLocked() const;
};

class AutoReadLocker {
public:
	AutoReadLocker(RWLocker& locker);
	AutoReadLocker(RWLocker* locker);
	virtual ~AutoReadLocker();
};

class AutoWriteLocker {
public:
	AutoWriteLocker(RWLocker& locker);
	AutoWriteLocker(RWLocker* locker);
	virtual ~AutoWriteLocker();
};

#endif
