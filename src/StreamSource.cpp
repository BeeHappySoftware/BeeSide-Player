/*
 * StreamSource.cpp — see StreamSource.h.
 */

#include "StreamSource.h"

#include <HttpHeaders.h>
#include <HttpResult.h>
#include <Url.h>

#include <OS.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


// A read blocks for at most this long before the Media Kit is told the stream
// went quiet. Long enough to ride out a reconnect, short enough that a dead
// station does not hang the player.
static const bigtime_t kStreamTimeout = 30000000;

// Reconnect pacing, and how many times in a row a station may refuse us before
// we stop trying.
static const bigtime_t kReconnectDelay = 800000;
static const int32 kMaxFailedAttempts = 5;

// While the Media Kit sniffs a stream, how long to wait for the first byte
// before reporting the station as empty. A host that never answers must not
// keep the caller (the window thread) waiting out a full read timeout.
static const bigtime_t kSniffWait = 6000000;

// How far a reconnected body may be scanned for a frame header before the
// stream is treated as something other than MPEG audio and passed through.
// An MPEG frame is at most ~1.4 KB, so a few KB is plenty.
static const size_t kResyncLimit = 4096;

// A plausible MPEG audio frame header: sync bits set, no reserved version or
// layer, and a real bitrate and sample rate.
static bool
IsMpegFrameHeader(const unsigned char* p)
{
	if (p[0] != 0xFF || (p[1] & 0xE0) != 0xE0)
		return false;

	const int version = (p[1] >> 3) & 0x03;	// 01 is reserved
	const int layer = (p[1] >> 1) & 0x03;	// 00 is reserved
	const int bitrate = (p[2] >> 4) & 0x0F;	// 1111 is invalid, 0000 is free
	const int rate = (p[2] >> 2) & 0x03;		// 11 is reserved

	return version != 1 && layer != 0 && bitrate != 15 && bitrate != 0
		&& rate != 3;
}


StreamSource::StreamSource(const char* url)
	:
	BAdapterIO(B_MEDIA_STREAMING | B_MEDIA_SEEKABLE, kStreamTimeout),
	fRequest(NULL),
	fInput(NULL),
	fUrl(url != NULL ? url : ""),
	fStop(false),
	fThread(-1),
	fInitStatus(B_OK),
	fLimit(0),
	fBytes(0),
	fAttemptBytes(0),
	fFailedAttempts(0),
	fMetaInterval(0),
	fUntilMeta(0),
	fMetaLeft(0),
	fResync(false),
	fIsMpeg(false),
	fConnections(0),
	fSyncLength(0),
	fSyncDropped(0)
{
	pthread_mutex_init(&fLock, NULL);

	if (url == NULL || url[0] == '\0') {
		fInitStatus = B_BAD_VALUE;
		return;
	}

	BUrl parsed(url, false);
	if (!parsed.IsValid()) {
		fInitStatus = B_BAD_VALUE;
		return;
	}

	fInput = BuildInputAdapter();
	fInitStatus = _BuildRequest();
}


StreamSource::~StreamSource()
{
	Abort();

	if (fThread >= 0) {
		status_t status;
		wait_for_thread(fThread, &status);
		fThread = -1;
	}

	delete fRequest;
	fRequest = NULL;
	pthread_mutex_destroy(&fLock);
}


status_t
StreamSource::_BuildRequest()
{
	BUrl parsed(fUrl.String(), false);
	if (!parsed.IsValid())
		return B_BAD_VALUE;

	// The roster builds the request object for the URL's protocol. We are both
	// the output sink (BDataIO) and the listener, which is the arrangement the
	// Media Kit's own streamer uses.
	BUrlRequest* request = BUrlProtocolRoster::MakeRequest(parsed, this, this);
	BHttpRequest* http = dynamic_cast<BHttpRequest*>(request);
	if (http == NULL) {
		delete request;
		return B_NOT_SUPPORTED;
	}

	BHttpHeaders* headers = new BHttpHeaders();
	headers->AddHeader("Icy-MetaData", 1);
	headers->AddHeader("Icy-Reset", 1);
	headers->AddHeader("Accept", "audio/*");
	http->AdoptHeaders(headers);
	http->SetFollowLocation(true);
	http->SetMaxRedirections(3);
	http->SetStopOnError(true);
	http->SetUserAgent("Bee-Side-Player/0.9.12 (Haiku)");

	pthread_mutex_lock(&fLock);
	delete fRequest;
	fRequest = http;
	pthread_mutex_unlock(&fLock);

	// Every connection starts outside a metadata block, and its byte count is
	// tracked separately so a station that sends nothing can be recognized.
	// The interval itself is kept: it is a property of the station, and a
	// reconnect that omits the header would otherwise feed metadata into the
	// decoder as audio.
	fUntilMeta = fMetaInterval;
	fMetaLeft = 0;
	fAttemptBytes = 0;
	fResync = false;
	fSyncLength = 0;
	fSyncDropped = 0;

	return B_OK;
}


status_t
StreamSource::Start()
{
	if (fInitStatus != B_OK)
		return fInitStatus;

	if (fRequest == NULL)
		return B_ERROR;

	fThread = spawn_thread((thread_func)&StreamSource::_SupervisorThread,
		"bee-retuned stream", B_NORMAL_PRIORITY, this);
	if (fThread < 0) {
		fThread = -1;
		return fInitStatus = B_ERROR;
	}

	resume_thread(fThread);
	return BAdapterIO::Open();
}


status_t
StreamSource::_SupervisorThread(void* cookie)
{
	return static_cast<StreamSource*>(cookie)->_Supervise();
}


status_t
StreamSource::_Supervise()
{
	while (!fStop.load()) {
		if (fRequest == NULL && _BuildRequest() != B_OK)
			return B_ERROR;

		// The destructor may have stopped us while the request was rebuilt.
		if (fStop.load())
			break;

		pthread_mutex_lock(&fLock);
		if (fStop.load()) { pthread_mutex_unlock(&fLock); break; }
		const thread_id request = fRequest->Run();
		pthread_mutex_unlock(&fLock);
		if (request < 0) {
			fprintf(stderr, "bee-retuned: cannot request %s: %s\n", fUrl.String(),
				strerror((status_t)request));
			return (status_t)request;
		}

		status_t status;
		wait_for_thread(request, &status);

		if (fStop.load())
			break;

		// The connection dropped mid-stream. Stations do this routinely — some
		// cut after a few minutes — and because the audio buffer simply
		// continues, reconnecting is seamless apart from a small gap.
		if (fAttemptBytes == 0) {
			if (++fFailedAttempts > kMaxFailedAttempts) {
				fprintf(stderr, "bee-retuned: giving up on %s after %d attempts\n",
					fUrl.String(), (int)fFailedAttempts);
				break;
			}
		} else {
			fFailedAttempts = 0;
		}

		fprintf(stderr, "bee-retuned: reconnecting %s\n", fUrl.String());
		snooze(kReconnectDelay);

		if (_BuildRequest() != B_OK)
			break;
	}

	return B_OK;
}


void
StreamSource::SetLimiter(size_t limit)
{
	fSniffDeadline = limit ? system_time() + 15000000 : 0;
	fLimit = limit;
}


void
StreamSource::Abort()
{
	// fStop makes IsRunning() false, which releases a reader parked in
	// WaitForData instead of letting it sit out the stream timeout, and the
	// request Stop() ends the connection the supervisor is waiting on.
	fStop = true;

	// The lock keeps the supervisor from swapping the request out mid-Stop; it
	// is released straight away so the supervisor can finish its turn.
	pthread_mutex_lock(&fLock);
	if (fRequest != NULL)
		fRequest->Stop();
	pthread_mutex_unlock(&fLock);
}


void
StreamSource::GetFlags(int32* flags) const
{
	// A live stream: no fixed size, and it cannot be rewound past what is
	// still buffered.
	*flags = B_MEDIA_STREAMING | B_MEDIA_SEEK_BACKWARD | B_MEDIA_MUTABLE_SIZE;
}


bool
StreamSource::IsRunning() const
{
	// Stays true across a reconnect, so readers wait for the next connection
	// instead of being told the stream is over.
	const bigtime_t deadline = fSniffDeadline.load();
	return !fStop.load() && (!deadline || system_time() < deadline);
}


ssize_t
StreamSource::ReadAt(off_t position, void* buffer, size_t size)
{
	if (!IsRunning()) return 0;
	if (fLimit == 0)
		return BAdapterIO::ReadAt(position, buffer, size);

	// While the Media Kit sniffs the stream, stop it reading indefinitely: a
	// station that sends nothing must not wedge the caller. A read blocks until
	// the whole request is buffered, so the wait for the first byte happens
	// here, where it can be bounded.
	if (position >= (off_t)fLimit)
		return 0;

	bigtime_t waited = 0;
	while (true) {
		off_t received = 0;
		if (GetSize(&received) != B_OK)
			received = 0;
		if (received > position)
			break;
		if (!IsRunning() || waited >= kSniffWait)
			return 0;
		snooze(50000);
		waited += 50000;
	}

	return BAdapterIO::ReadAt(position, buffer, size);
}


ssize_t
StreamSource::WriteAt(off_t, const void*, size_t)
{
	return B_NOT_SUPPORTED;
}


status_t
StreamSource::SetSize(off_t)
{
	// The size of a live stream is whatever has arrived so far, and only this
	// class may say so; the client cannot set it.
	return B_NOT_SUPPORTED;
}


status_t
StreamSource::_WritePayload(const char* data, size_t size)
{
	if (fInput == NULL || size == 0)
		return B_OK;

	const ssize_t written = fInput->Write(data, size);
	if (written > 0) {
		fBytes += (size_t)written;
		fAttemptBytes += (size_t)written;
	}

	return B_OK;
}


ssize_t
StreamSource::Write(const void* buffer, size_t size)
{
	// This is the HTTP body arriving. Everything except Icecast metadata is
	// audio, and goes straight into the buffer the Media Kit reads from.
	if (fInput == NULL)
		return (ssize_t)size;

	const char* data = static_cast<const char*>(buffer);
	size_t left = size;

	if (fMetaInterval == 0) {
		_WriteAudio(data, left);
		return (ssize_t)size;
	}

	while (left > 0) {
		if (fMetaLeft > 0) {
			// Inside a metadata block: drop it.
			const size_t take = fMetaLeft < left ? fMetaLeft : left;
			fMetaLeft -= take;
			data += take;
			left -= take;
			if (fMetaLeft == 0)
				fUntilMeta = fMetaInterval;
			continue;
		}

		if (fUntilMeta == 0) {
			// The length byte: the block is that many 16-byte chunks.
			const size_t blocks = (size_t)(uint8)*data * 16;
			data++;
			left--;
			if (blocks > 4080) {
				// Too large to be metadata; assume we lost sync and keep
				// feeding, since dropped audio stutters and dropped tags do
				// not.
				fUntilMeta = fMetaInterval;
				continue;
			}
			fMetaLeft = blocks;
			if (fMetaLeft == 0)
				fUntilMeta = fMetaInterval;
			continue;
		}

		const size_t take = fUntilMeta < left ? fUntilMeta : left;
		_WriteAudio(data, take);
		data += take;
		left -= take;
		fUntilMeta -= take;
	}

	// Report the whole buffer as consumed. A short write would be treated as a
	// failed stream, and what we dropped was only metadata.
	return (ssize_t)size;
}


void
StreamSource::_WriteAudio(const char* data, size_t size)
{
	if (!fResync) {
		_WritePayload(data, size);
		return;
	}

	size_t at = 0;
	while (at < size) {
		// A frame header may straddle two body writes, so the window keeps the
		// last two bytes it has seen.
		while (fSyncLength < 3 && at < size)
			fSyncWindow[fSyncLength++] = (unsigned char)data[at++];

		if (fSyncLength < 3)
			return;

		if (IsMpegFrameHeader(fSyncWindow)) {
			// The window is the header itself, and belongs in the stream.
			const unsigned char header[3] = { fSyncWindow[0], fSyncWindow[1],
				fSyncWindow[2] };
			fSyncLength = 0;
			fResync = false;
			_WritePayload((const char*)header, 3);
			if (at < size)
				_WritePayload(data + at, size - at);
			fprintf(stderr, "bee-retuned: resynced to the next MPEG frame "
				"after %zu bytes\n", fSyncDropped);
			return;
		}

		// Not a header: drop one byte and look again from the next one.
		fSyncWindow[0] = fSyncWindow[1];
		fSyncWindow[1] = fSyncWindow[2];
		fSyncLength = 2;
		fSyncDropped++;

		if (fSyncDropped > kResyncLimit) {
			// Not MPEG audio after all: stop scanning rather than lose the
			// stream, and let the decoder sort itself out.
			fResync = false;
			_WritePayload((const char*)fSyncWindow, fSyncLength);
			fSyncLength = 0;
			if (at < size)
				_WritePayload(data + at, size - at);
			return;
		}
	}
}

void
StreamSource::HeadersReceived(BUrlRequest* request)
{
	const BHttpResult* result = dynamic_cast<const BHttpResult*>(&request->Result());
	if (result == NULL)
		return;

	const int16 status = result->StatusCode();

	// Everything about the response that decides whether the body can be
	// decoded: framing (a length or chunked transfer) and the metadata
	// interval we have to strip out of it.
	const char* contentType = result->Headers()["content-type"];
	const char* transfer = result->Headers()["transfer-encoding"];
	const char* length = result->Headers()["content-length"];
	const char* meta = result->Headers()["icy-metaint"];
	fprintf(stderr, "bee-retuned: HTTP %d, type=%s, transfer=%s, length=%s, "
		"metaint=%s\n", (int)status,
		contentType != NULL ? contentType : "-",
		transfer != NULL ? transfer : "-",
		length != NULL ? length : "-",
		meta != NULL ? meta : "-");

	if (status != 200) {
		fprintf(stderr, "bee-retuned: %s answered HTTP %d\n", fUrl.String(), (int)status);
		fInitStatus = B_ENTRY_NOT_FOUND;
		return;
	}

	if (meta != NULL) {
		const int32 interval = atoi(meta);
		if (interval > 0) {
			fMetaInterval = (size_t)interval;
			fUntilMeta = fMetaInterval;
		}
	}

	// Only MPEG audio is scanned for a frame header; AAC and the rest carry
	// enough framing of their own to recover.
	BString type(contentType != NULL ? contentType : "");
	const int32 semicolon = type.FindFirst(";");
	if (semicolon > 0)
		type.Truncate(semicolon);
	type.Trim();
	fIsMpeg = type.ICompare("audio/mpeg") == 0 || type.ICompare("audio/mp3") == 0
		|| type.ICompare("audio/x-mpeg") == 0;

	// The first connection is fed as it comes; a reconnected one starts at an
	// arbitrary byte and is walked forward to the next frame boundary.
	fConnections++;
	fResync = fConnections > 1 && fIsMpeg;
	fSyncLength = 0;
	fSyncDropped = 0;

	const char* name = result->Headers()["icy-name"];
	if (name != NULL && name[0] != '\0')
		fprintf(stderr, "bee-retuned: stream \"%s\" (%s)\n", name, fUrl.String());
}


void
StreamSource::RequestCompleted(BUrlRequest* request, bool success)
{
	(void)request;

	// How much audio arrived on this connection tells the supervisor whether
	// the station cut us off mid-stream or refused us outright.
	fprintf(stderr, "bee-retuned: connection %s after %zu bytes: %s\n",
		success ? "completed" : "failed", fAttemptBytes, fUrl.String());
}
