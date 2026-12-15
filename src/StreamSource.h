/*
 * StreamSource.h — fetches an internet stream with BHttpRequest and feeds the
 * Media Kit from the buffer, instead of handing the URL to the Media Kit's
 * streamer add-on.
 *
 * Two things make this necessary. The streamer add-on frequently fails TLS
 * against real stations (the "SSL rv -1" handshake errors), while BHttpRequest
 * — the stack the station list already uses — connects and follows redirects
 * fine. And Icecast inserts metadata blocks inside the audio byte stream
 * ("icy-metaint"), which has to be stripped before the decoder sees it.
 *
 * The same object is both ends of the pipe, which is how the Haiku Media Kit
 * itself expects to be used: BUrlProtocolRoster::MakeRequest takes it as the
 * output sink, and BMediaFile takes it as the source.
 *
 * A live station drops its connection sooner or later — some cut every few
 * minutes — so a supervisor thread reconnects and keeps writing into the same
 * buffer. The decoder resumes on the next frame boundary.
 */

#ifndef BEATADDICT_STREAM_SOURCE_H
#define BEATADDICT_STREAM_SOURCE_H

#include <OS.h>
#include <String.h>
#include <SupportDefs.h>

#include <HttpRequest.h>
#include <UrlProtocolListener.h>
#include <UrlProtocolRoster.h>

#include <atomic>
#include <pthread.h>

#include "AdapterIO.h"

using namespace BPrivate::Network;

class StreamSource : public BAdapterIO, public BUrlProtocolListener {
public:
	// Takes the URL as given: https is fine, BHttpRequest handles TLS.
	StreamSource(const char* url);
	virtual ~StreamSource();

	// Starts fetching; B_OK once the supervisor thread is running.
	status_t Start();

	// Caps how far the Media Kit may read while it sniffs the stream, so a
	// station that never sends anything cannot wedge the caller.
	void SetLimiter(size_t limit);

	// Stops the fetch and releases a reader waiting for data, without waiting
	// for this object's threads. Called before the media file that reads from
	// us is destroyed, so its reader is not left inside a read on freed memory.
	void Abort();
	// Non-blocking cancellation, safe on the UI thread.
	void SignalAbort() { fStop = true; }

	// BAdapterIO
	virtual bool IsRunning() const;
	virtual void GetFlags(int32* flags) const;
	virtual ssize_t ReadAt(off_t position, void* buffer, size_t size);
	virtual ssize_t WriteAt(off_t position, const void* buffer, size_t size);
	virtual status_t SetSize(off_t size);

	// BDataIO: the HTTP body arrives here.
	virtual ssize_t Write(const void* buffer, size_t size);

	// BUrlProtocolListener
	virtual void HeadersReceived(BUrlRequest* request);
	virtual void RequestCompleted(BUrlRequest* request, bool success);

private:
	status_t _BuildRequest();
	status_t _Supervise();
	status_t _WritePayload(const char* data, size_t size);
	// Payload with the frame-boundary scan applied, which _WritePayload is not.
	void _WriteAudio(const char* data, size_t size);

	static status_t _SupervisorThread(void* cookie);

	BHttpRequest* fRequest;
	// Guards fRequest against being rebuilt under the destructor's Stop().
	pthread_mutex_t fLock;
	BInputAdapter* fInput;
	BString fUrl;
	std::atomic<bool> fStop;
	thread_id fThread;
	status_t fInitStatus;
	std::atomic<size_t> fLimit;
	std::atomic<bigtime_t> fSniffDeadline{0};
	size_t fBytes;
	size_t fAttemptBytes;
	int32 fFailedAttempts;

	// Icecast in-band metadata: every fMetaInterval bytes of audio, one length
	// byte and that many 16-byte blocks of metadata follow.
	size_t fMetaInterval;
	size_t fUntilMeta;
	size_t fMetaLeft;

	// A reconnected body may begin anywhere inside an MPEG frame; the decoder
	// logs "Header missing" and skips when it is handed one. While fResync is
	// set, audio is scanned for the next frame header before it is written.
	bool fResync;
	bool fIsMpeg;
	int32 fConnections;
	unsigned char fSyncWindow[3];
	size_t fSyncLength;
	size_t fSyncDropped;
};

#endif // BEATADDICT_STREAM_SOURCE_H
