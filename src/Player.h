/*
 * Player.h — audio engine: Media Kit decoding into a ring buffer that a
 * BSoundPlayer drains. One decoding thread per loaded file.
 */

#ifndef BEATADDICT_PLAYER_H
#define BEATADDICT_PLAYER_H

#include <atomic>
#include <thread>
#include <mutex>
#include <pthread.h>
#include <vector>

#include <Entry.h>
#include <MediaDefs.h>
#include <String.h>
#include <SupportDefs.h>

class BSoundPlayer;
class BMediaFile;
class BMediaTrack;

class StreamSource;

class Player {
public:
	Player();
	~Player();

	status_t Init();

	void Replace(const std::vector<entry_ref>& files);
	void Append(const std::vector<entry_ref>& files);

	void SetPodcastTitle(const char* title) { fPodcast = true; SetTitle(BString(title)); }
	void Play();
	void Pause();
	void Toggle();
	void Next();
	void AdvanceFinished();
	void SetShuffle(bool value) { fShuffle=value; fShuffleRemaining.clear(); fShuffleStarted=false; }
	void SetRepeat(int value) { fRepeat=value; }
	const std::vector<entry_ref>& Files() const { return fFiles; }
	void Previous();
	// Replaces the queue with a single network stream (radio, podcast URL).
	void PlayUrl(const char* url);
	void PollTune();
	void Seek(double seconds);
	void SetVolume(float volume);

	bool HasTrack() const { return fReady.load(); }
	bool IsPlaying() const { return fPlaying.load(); }
	bool IsPodcast() const { return fPodcast; }
	bool IsStream() const { return fStreaming.load(); }
	int32 Count() const { return IsStream() ? 1 : (int32)fFiles.size(); }
	int32 Index() const { return IsStream() ? 0 : fIndex; }
	float Volume() const { return fVolume.load(); }
	double Position() const;
	double Duration() const { return fDuration.load(); }
	// Both return a copy: the decode thread writes them while the window thread
	// reads them, and a BString cannot be shared that way.
	BString Title() const;
	BString Status() const;
	// Display name for any queued entry, without opening it.
	BString TrackTitle(int32 index) const;
	void PlayAt(int32 index);

	// Clears and reports the "track ended" flag exactly once.
	bool ConsumeFinished();

private:
	static void OutputProc(void* cookie, void* buffer, size_t size,
		const media_raw_audio_format& format);
	static void* ThreadEntry(void* self);

	void SetTitle(const BString& title);
	void SetStatus(const BString& status);

	void Load(int32 index, bool startPlaying);
	void BeginTune();
	void CancelTune();
	void FinishTuneForLocal();
	std::thread fTuneThread;
	std::mutex fSourceLock;
	std::atomic<bool> fTuneCancelled{false}, fTuneDone{false};
	std::atomic<bool> fReady{false};
	bool fTuneOpened = false; // read after joining worker
	bool fWantPlay = true; // window thread only
	bool fTunePending = false;
	void DecodeLoop();
	void StartThread();
	void StopThread();
	bool Open(const entry_ref& file);
	bool OpenUrl(const BString& url);
	bool TryOpenUrl(const BString& url);
	bool OpenMedia();
	void Close();
	int64 DecodeChunk();
	void Convert(const void* raw, int64 frames);
	void Push(const float* interleaved, size_t frames);
	void ClearRing();

	BSoundPlayer* fOutput;
	BMediaFile* fMedia;
	StreamSource* fSource;
	BMediaTrack* fTrack;

	std::vector<entry_ref> fFiles;
	int32 fIndex;
	BString fTitle;
	BString fStatus;
	// Set only while an internet stream is loaded; Count()/Index() then
	// describe that single entry instead of the local file queue. Only the
	// window thread touches this string.
	BString fStreamUrl;
	// The same fact without the string: the sound and decode threads ask
	// IsStream() continuously, and must never read a BString the window thread
	// is rewriting as the station changes.
	std::atomic<bool> fStreaming;
	bool fPodcast = false;
	bool fShuffle=false;
	std::vector<int32> fShuffleRemaining;
	bool fShuffleStarted=false;
	int fRepeat=1;
	// Guards fTitle and fStatus, which the decode thread writes too.
	mutable pthread_mutex_t fTextLock;

	media_raw_audio_format fFormat;
	float fSourceRate;
	int32 fSourceChannels;

	std::vector<uint8> fRaw;
	std::vector<float> fTemp;
	std::vector<float> fRing;
	size_t fRingSize;
	size_t fRingRead;
	size_t fRingWrite;
	size_t fRingCount;
	pthread_mutex_t fRingLock;

	pthread_t fThread;
	std::atomic<bool> fThreadRunning;
	std::atomic<bool> fStopThread;
	std::atomic<bool> fPlaying;
	std::atomic<bool> fAtEnd;
	std::atomic<bool> fFinished;
	std::atomic<bool> fSeekPending;
	std::atomic<double> fSeekTarget;
	std::atomic<double> fBaseSeconds;
	std::atomic<double> fDuration;
	std::atomic<int64> fFramesOut;
	std::atomic<float> fVolume;
	std::atomic<status_t> fDecodeError;

	// Consecutive decode calls that returned no data; only meaningful for
	// network streams, which need buffering time.
	int32 fStall;

	float fGain;
	float fPrevLeft;
	float fPrevRight;
	double fResamplePos;
};

#endif // BEATADDICT_PLAYER_H
