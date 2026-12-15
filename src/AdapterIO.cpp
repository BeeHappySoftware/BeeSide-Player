/*
 * Copyright 2016 Dario Casalinuovo. All rights reserved.
 * Distributed under the terms of the MIT License.
 *
 * Vendored from Haiku's Media Kit, with two changes. The tracing macros come
 * from the private MediaDebug.h in the original, which an application cannot
 * include, so here they compile to nothing. And the buffer is a SlidingBuffer
 * instead of a BMallocIO: a live stream must not keep every byte it ever
 * received for as long as it plays.
 */

#include "AdapterIO.h"

#include <MediaIO.h>

#include <pthread.h>
#include <string.h>

#include <vector>

#define CALLED() do { } while (0)
#define TRACE(...) do { } while (0)


#define TIMEOUT_QUANTA 100000


// The original locks with RWLocker, but its reader/writer entry points are not
// exported from libbe, so a vendored copy cannot link them. A pthread rwlock
// provides the same exclusion with no link dependency.
class AdapterLock {
public:
	AdapterLock() { pthread_rwlock_init(&fLock, NULL); }
	~AdapterLock() { pthread_rwlock_destroy(&fLock); }

	void LockRead() { pthread_rwlock_rdlock(&fLock); }
	void UnlockRead() { pthread_rwlock_unlock(&fLock); }
	void LockWrite() { pthread_rwlock_wrlock(&fLock); }
	void UnlockWrite() { pthread_rwlock_unlock(&fLock); }

private:
	pthread_rwlock_t fLock;
};


class AutoReadLock {
public:
	AutoReadLock(AdapterLock& lock) : fLock(lock) { fLock.LockRead(); }
	~AutoReadLock() { fLock.UnlockRead(); }

private:
	AdapterLock& fLock;
};


class AutoWriteLock {
public:
	AutoWriteLock(AdapterLock& lock) : fLock(lock) { fLock.LockWrite(); }
	~AutoWriteLock() { fLock.UnlockWrite(); }

private:
	AdapterLock& fLock;
};


// How much already-read audio stays available behind the reader, so a small
// step back still finds data (we advertise B_MEDIA_SEEK_BACKWARD).
static const size_t kRewindAllowance = 256 * 1024;

// The ceiling for a stream nobody is draining. Past this the oldest unread
// audio is dropped: on a live stream a glitch is preferable to growing until
// the machine swaps.
static const size_t kHardLimit = 8 * 1024 * 1024;


// The buffer behind BAdapterIO. The original uses BMallocIO, which keeps every
// byte for the life of the stream — unbounded growth for a radio playing all
// evening (roughly 57 MB an hour at 128 kbps). This keeps only the window the
// reader can still ask for.
class SlidingBuffer : public BPositionIO {
public:
	SlidingBuffer(size_t rewind, size_t limit)
		: fBase(0),
		  fPosition(0),
		  fRewind(rewind),
		  fLimit(limit)
	{
	}

	virtual ssize_t ReadAt(off_t position, void* buffer, size_t size)
	{
		AutoWriteLock _(fLock);

		// Anything more than the rewind allowance behind the reader will not be
		// asked for again. _DropTo keeps the base inside the buffered data, and
		// that matters here: a read past the end must not empty the buffer, or
		// the writer would find its append position behind the base and every
		// later WriteAt would be refused, silently ending the stream.
		if (position > fBase)
			_DropTo(position - (off_t)fRewind);

		// The hard limit can discard data the reader had not reached yet. Carry
		// on from what is left rather than failing: a stalled consumer costs a
		// moment of audio, not the whole stream.
		if (position < fBase)
			position = fBase;

		const size_t offset = (size_t)(position - fBase);
		if (offset >= fData.size())
			return 0;

		size_t read = fData.size() - offset;
		if (read > size)
			read = size;

		memcpy(buffer, fData.data() + offset, read);
		return (ssize_t)read;
	}

	virtual ssize_t WriteAt(off_t position, const void* buffer, size_t size)
	{
		AutoWriteLock _(fLock);

		// A live stream is only ever appended to (BackWrite tracks the end), so
		// anything else is a bug rather than a request to fill a gap with
		// silence. Trimming cannot move this position: fBase and the length
		// change together, so the end stays put.
		const off_t end = fBase + (off_t)fData.size();
		if (position != end)
			return B_BAD_VALUE;

		const uint8* bytes = static_cast<const uint8*>(buffer);
		fData.insert(fData.end(), bytes, bytes + size);

		if (fData.size() > fLimit)
			_DropTo(fBase + (off_t)(fData.size() - fLimit));

		return (ssize_t)size;
	}

	virtual off_t Seek(off_t position, uint32 seekMode)
	{
		AutoWriteLock _(fLock);

		off_t absolute = position;
		if (seekMode == SEEK_CUR)
			absolute = fPosition + position;
		else if (seekMode == SEEK_END)
			absolute = fBase + (off_t)fData.size() + position;

		// Positions behind the window have been trimmed away. Report where the
		// data actually starts instead of failing: a seek to the beginning of a
		// live stream means "the oldest audio you still have".
		if (absolute < fBase)
			absolute = fBase;

		fPosition = absolute;
		return fPosition;
	}

	virtual off_t Position() const
	{
		AutoReadLock _(fLock);
		return fPosition;
	}

	virtual status_t SetSize(off_t size)
	{
		// A live stream has no size to set; only a reset means anything, and
		// that is what the seek machinery uses to restart the window.
		if (size != 0)
			return B_NOT_SUPPORTED;

		AutoWriteLock _(fLock);
		fData.clear();
		fBase = 0;
		fPosition = 0;
		return B_OK;
	}

	virtual status_t GetSize(off_t* size) const
	{
		AutoReadLock _(fLock);
		*size = fBase + (off_t)fData.size();
		return B_OK;
	}

private:
	void _DropTo(off_t newBase)
	{
		// Defensive: the base may only ever move to data that exists, never
		// beyond it, whatever the caller asks for.
		const off_t end = fBase + (off_t)fData.size();
		if (newBase > end)
			newBase = end;

		if (newBase <= fBase)
			return;

		const size_t drop = (size_t)(newBase - fBase);
		if (drop >= fData.size())
			fData.clear();
		else
			fData.erase(fData.begin(), fData.begin() + drop);

		fBase = newBase;
		if (fPosition < fBase)
			fPosition = fBase;
	}

	std::vector<uint8> fData;
	off_t fBase;
	off_t fPosition;
	mutable AdapterLock fLock;
	size_t fRewind;
	size_t fLimit;
};


class RelativePositionIO : public BPositionIO {
public:
	RelativePositionIO(BAdapterIO* owner, BPositionIO* buffer, bigtime_t timeout)
		: BPositionIO(),
		  fOwner(owner),
		  fBackPosition(0),
		  fStartOffset(0),
		  fBuffer(buffer),
		  fTimeout(timeout)
	{
	}

	virtual ~RelativePositionIO() { delete fBuffer; }

	status_t ResetStartOffset(off_t offset)
	{
		status_t ret = fBuffer->SetSize(0);
		if (ret != B_OK)
			return ret;

		fBackPosition = 0;
		fStartOffset = offset;
		return B_OK;
	}

	

	status_t EvaluatePosition(off_t position, off_t totalSize)
	{
		if (position < 0)
			return B_ERROR;

		if (position < fStartOffset)
			return B_RESOURCE_UNAVAILABLE;

		if (totalSize > 0 && position > totalSize) {
			// This is an endless stream, we don't know
			// how much data will come and when, we could
			// block on that.
			if (IsMutable())
				return B_WOULD_BLOCK;
			else
				return B_ERROR;
		}

		return B_OK;
	}

	status_t WaitForData(off_t position, off_t size)
	{
		off_t bufferSize = 0;
		status_t ret = GetSize(&bufferSize);
		if (ret != B_OK)
			return B_ERROR;

		bigtime_t totalTimeOut = 0;

		while (bufferSize < position + size) {
			// We are not running, no luck to receive
			// more data, let's return and avoid locking.
			if (!fOwner->IsRunning())
				return B_NOT_SUPPORTED;

			if (fTimeout != B_INFINITE_TIMEOUT && totalTimeOut >= fTimeout)
				return B_TIMED_OUT;

			snooze(TIMEOUT_QUANTA);

			totalTimeOut += TIMEOUT_QUANTA;
			GetSize(&bufferSize);
		}
		return B_OK;
	}

	virtual ssize_t ReadAt(off_t position, void* buffer, size_t size)
	{
		AutoReadLock _(fLock);

		return fBuffer->ReadAt(_PositionToRelative(position), buffer, size);
	}

	virtual ssize_t WriteAt(off_t position, const void* buffer, size_t size)
	{
		AutoWriteLock _(fLock);

		return fBuffer->WriteAt(_PositionToRelative(position), buffer, size);
	}

	virtual off_t Seek(off_t position, uint32 seekMode)
	{
		AutoWriteLock _(fLock);

		if (seekMode == SEEK_SET)
			return fBuffer->Seek(_PositionToRelative(position), seekMode);
		return fBuffer->Seek(position, seekMode);
	}

	virtual off_t Position() const
	{
		AutoReadLock _(fLock);

		return _RelativeToPosition(fBuffer->Position());
	}

	virtual status_t SetSize(off_t size)
	{
		AutoWriteLock _(fLock);

		return fBuffer->SetSize(_PositionToRelative(size));
	}

	virtual status_t GetSize(off_t* size) const
	{
		AutoReadLock _(fLock);

		// We use the backend position to make our buffer
		// independant of that.
		*size = _RelativeToPosition(fBackPosition);

		return B_OK;
	}

	ssize_t BackWrite(const void* buffer, size_t size)
	{
		AutoWriteLock _(fLock);

		off_t ret = fBuffer->WriteAt(fBackPosition, buffer, size);
		fBackPosition += ret;
		return ret;
	}

	bool IsStreaming() const
	{
		int32 flags = 0;
		fOwner->GetFlags(&flags);
		return ((flags & B_MEDIA_STREAMING) == B_MEDIA_STREAMING);
	}

	bool IsMutable() const
	{
		int32 flags = 0;
		fOwner->GetFlags(&flags);
		return ((flags & B_MEDIA_MUTABLE_SIZE) == B_MEDIA_MUTABLE_SIZE);
	}

	bool IsSeekable() const
	{
		int32 flags = 0;
		fOwner->GetFlags(&flags);
		return ((flags & B_MEDIA_SEEKABLE) == B_MEDIA_SEEKABLE);
	}

private:
	off_t _PositionToRelative(off_t position) const { return position - fStartOffset; }

	off_t _RelativeToPosition(off_t position) const { return position + fStartOffset; }

	BAdapterIO* fOwner;
	off_t fBackPosition;
	off_t fStartOffset;

	BPositionIO* fBuffer;

	mutable AdapterLock fLock;

	bigtime_t fTimeout;
};


BAdapterIO::BAdapterIO(int32 flags, bigtime_t timeout)
	: fFlags(flags),
	  fBuffer(NULL),
	  fTotalSize(0),
	  fOpened(false),
	  fSeekSem(-1),
	  fInputAdapter(NULL)
{
	CALLED();

	fBuffer = new RelativePositionIO(this,
		new SlidingBuffer(kRewindAllowance, kHardLimit), timeout);
}


BAdapterIO::BAdapterIO(const BAdapterIO&)
	: BMediaIO()
{
	// copying not allowed...
}


BAdapterIO::~BAdapterIO()
{
	CALLED();

	delete fInputAdapter;
	delete fBuffer;
}


void
BAdapterIO::GetFlags(int32* flags) const
{
	CALLED();

	*flags = fFlags;
}


ssize_t
BAdapterIO::ReadAt(off_t position, void* buffer, size_t size)
{
	CALLED();

	status_t ret = _EvaluateWait(position, size);
	if (ret != B_OK)
		return ret;

	return fBuffer->ReadAt(position, buffer, size);
}


ssize_t
BAdapterIO::WriteAt(off_t position, const void* buffer, size_t size)
{
	CALLED();

	return fBuffer->WriteAt(position, buffer, size);
}


off_t
BAdapterIO::Seek(off_t position, uint32 seekMode)
{
	CALLED();

	off_t absolutePosition = 0;
	off_t size = 0;

	if (seekMode == SEEK_CUR)
		absolutePosition = Position() + position;
	else if (seekMode == SEEK_END) {
		if (GetSize(&size) != B_OK)
			return B_NOT_SUPPORTED;

		absolutePosition = size - position;
	}

	status_t ret = _EvaluateWait(absolutePosition, 0);

	if (ret == B_RESOURCE_UNAVAILABLE && fBuffer->IsStreaming() && fBuffer->IsSeekable()) {
		fSeekSem = create_sem(0, "BAdapterIO seek sem");

		if (SeekRequested(absolutePosition) != B_OK)
			return B_NOT_SUPPORTED;

		TRACE("BAdapterIO::Seek: Locking on backend seek\n");
		acquire_sem(fSeekSem);
		TRACE("BAdapterIO::Seek: Seek completed!\n");
		fBuffer->ResetStartOffset(absolutePosition);
	} else if (ret != B_OK)
		return B_NOT_SUPPORTED;

	return fBuffer->Seek(position, seekMode);
}


off_t
BAdapterIO::Position() const
{
	CALLED();

	return fBuffer->Position();
}


status_t
BAdapterIO::SetSize(off_t size)
{
	CALLED();

	if (!fBuffer->IsMutable()) {
		fTotalSize = size;
		return B_OK;
	}

	return fBuffer->SetSize(size);
}


status_t
BAdapterIO::GetSize(off_t* size) const
{
	CALLED();

	if (!fBuffer->IsMutable()) {
		*size = fTotalSize;
		return B_OK;
	}

	return fBuffer->GetSize(size);
}


status_t
BAdapterIO::Open()
{
	CALLED();

	fOpened = true;
	return B_OK;
}


bool
BAdapterIO::IsRunning() const
{
	CALLED();

	return fOpened;
}


void
BAdapterIO::SeekCompleted()
{
	CALLED();
	release_sem(fSeekSem);
	delete_sem(fSeekSem);
	fSeekSem = -1;
}


BInputAdapter*
BAdapterIO::BuildInputAdapter()
{
	if (fInputAdapter != NULL)
		return fInputAdapter;

	fInputAdapter = new BInputAdapter(this);
	return fInputAdapter;
}


status_t
BAdapterIO::SeekRequested(off_t position)
{
	CALLED();
	(void)position;

	return B_ERROR;
}


ssize_t
BAdapterIO::BackWrite(const void* buffer, size_t size)
{
	return fBuffer->BackWrite(buffer, size);
}


status_t
BAdapterIO::_EvaluateWait(off_t pos, off_t size)
{
	CALLED();

	off_t totalSize = 0;
	if (GetSize(&totalSize) != B_OK)
		TRACE("BAdapterIO::ReadAt: Can't get our size!\n");

	TRACE("BAdapterIO::_EvaluateWait TS %lld P %lld S %lld\n", totalSize, pos, size);

	status_t err = fBuffer->EvaluatePosition(pos, totalSize);

	TRACE("BAdapterIO::_EvaluateWait: %s\n", strerror(err));

	if (err != B_OK && err != B_WOULD_BLOCK)
		return err;

	TRACE("BAdapterIO::_EvaluateWait: waiting for data\n");

	return fBuffer->WaitForData(pos, size);
}


BInputAdapter::BInputAdapter(BAdapterIO* io)
	: fIO(io)
{
}


BInputAdapter::~BInputAdapter() {}


ssize_t
BInputAdapter::Write(const void* buffer, size_t size)
{
	return fIO->BackWrite(buffer, size);
}


// FBC
void
BAdapterIO::_ReservedAdapterIO1()
{
}
void
BAdapterIO::_ReservedAdapterIO2()
{
}
void
BAdapterIO::_ReservedAdapterIO3()
{
}
void
BAdapterIO::_ReservedAdapterIO4()
{
}
void
BAdapterIO::_ReservedAdapterIO5()
{
}

void
BInputAdapter::_ReservedInputAdapter1()
{
}
void
BInputAdapter::_ReservedInputAdapter2()
{
}
