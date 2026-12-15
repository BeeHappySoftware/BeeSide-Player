#include "Player.h"
#include <random>
#include <system_error>
#include <algorithm>

#include <MediaFile.h>
#include <MediaTrack.h>
#include <SoundPlayer.h>
#include <Url.h>

#include "StreamSource.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <OS.h>

// The output format we ask BSoundPlayer for; everything is resampled to it.
static const int32 kOutputRate = 44100;
static const int32 kOutputChannels = 2;
// One second of buffered audio, plenty of headroom for a decoding hiccup.
static const size_t kRingFrames = 44100;
// Frames pulled from the decoder per iteration.
static const int64 kDecodeFrames = 2048;

// "radio.example.com:8000 - live" reads better on the LCD than a raw URL.
static BString
NameForStream(const BUrl& url)
{
	BString name(url.Host());
	if (url.HasPort()) {
		BString port;
		port.SetToFormat(":%d", url.Port());
		name << port;
	}

	if (url.HasPath()) {
		BString path(url.Path());
		const int32 slash = path.FindLast("/");
		if (slash >= 0)
			path.Remove(0, slash + 1);
		const int32 dot = path.FindLast(".");
		if (dot > 0)
			path.Truncate(dot);
		path.ReplaceAll("_", " ");
		if (path.Length() > 0)
			name << " - " << path;
	}

	return name;
}

static BString TitleFor(const entry_ref& file)
{
	BString title(file.name);
	const int32 dot = title.FindLast(".");
	if (dot > 0)
		title.Truncate(dot);
	title.ReplaceAll("_", " ");
	return title;
}

Player::Player()
	:
	fOutput(NULL),
	fMedia(NULL),
	fSource(NULL),
	fTrack(NULL),
	fIndex(-1),
	fStreaming(false),
	fSourceRate(44100.0f),
	fSourceChannels(2),
	fRingSize(kRingFrames * kOutputChannels),
	fRingRead(0),
	fRingWrite(0),
	fRingCount(0),
	fThread(0),
	fThreadRunning(false),
	fStopThread(false),
	fPlaying(false),
	fAtEnd(false),
	fFinished(false),
	fSeekPending(false),
	fSeekTarget(0.0),
	fBaseSeconds(0.0),
	fDuration(0.0),
	fFramesOut(0),
	fVolume(0.7f),
	fDecodeError(B_OK),
	fStall(0),
	fGain(0.0f),
	fPrevLeft(0.0f),
	fPrevRight(0.0f),
	fResamplePos(0.0)
{
	fRing.resize(fRingSize, 0.0f);
	fRaw.resize((size_t)kDecodeFrames * 8);
	fTemp.resize((size_t)kDecodeFrames * 2);
	pthread_mutex_init(&fRingLock, NULL);
	pthread_mutex_init(&fTextLock, NULL);
	SetTitle("");
	SetStatus("");
}

Player::~Player()
{
	FinishTuneForLocal();
	StopThread();
	Close();
	delete fOutput;
	fOutput = NULL;
	pthread_mutex_destroy(&fRingLock);
	pthread_mutex_destroy(&fTextLock);
}

BString
Player::Title() const
{
	pthread_mutex_lock(&fTextLock);
	BString title(fTitle);
	pthread_mutex_unlock(&fTextLock);
	return title;
}

BString
Player::Status() const
{
	pthread_mutex_lock(&fTextLock);
	BString status(fStatus);
	pthread_mutex_unlock(&fTextLock);
	return status;
}

void
Player::SetTitle(const BString& title)
{
	pthread_mutex_lock(&fTextLock);
	fTitle = title;
	pthread_mutex_unlock(&fTextLock);
}

void
Player::SetStatus(const BString& status)
{
	pthread_mutex_lock(&fTextLock);
	fStatus = status;
	pthread_mutex_unlock(&fTextLock);
}

status_t Player::Init()
{
	media_raw_audio_format format;
	memset(&format, 0, sizeof(format));
	format.frame_rate = (float)kOutputRate;
	format.channel_count = kOutputChannels;
	format.format = media_raw_audio_format::B_AUDIO_FLOAT;
	format.byte_order = B_MEDIA_HOST_ENDIAN;
	format.buffer_size = 4096;

	fOutput = new BSoundPlayer(&format, "Bee Side Player output", &Player::OutputProc, NULL, this);
	if (fOutput->InitCheck() != B_OK) {
		delete fOutput;
		fOutput = NULL;
		return B_ERROR;
	}

	// Our own gain stage handles volume, keep the node wide open.
	fOutput->SetVolume(1.0f);
	fOutput->Start();
	fOutput->SetHasData(true);
	return B_OK;
}

// ------------------------------------------------------------------ queue ---

void Player::Replace(const std::vector<entry_ref>& files)
{
	if (files.empty())
		return;
	fPodcast = false;
	fFiles = files;
	fShuffleRemaining.clear(); fShuffleStarted=false;
	Load(0, true);
}

void Player::Append(const std::vector<entry_ref>& files)
{
	if (files.empty())
		return;
	const bool hadNone = fFiles.empty();
	fFiles.insert(fFiles.end(), files.begin(), files.end());
	fShuffleRemaining.clear(); fShuffleStarted=false;
	if (hadNone)
		Load(0, true);
	else
		SetStatus("");
}

void Player::Play()
{
	if (fTuneThread.joinable()) { fWantPlay = true; return; }
	// An open track always plays, whether it came from the file queue or from
	// a stream — a stream has no queue entries at all, so checking that first
	// left streams never starting.
	if (!HasTrack()) {
		if (fFiles.empty())
			return;
		Load(fIndex < 0 ? 0 : fIndex, true);
		return;
	}
	fPlaying = true;
	if (fOutput != NULL)
		fOutput->SetHasData(true);
}

void Player::Pause()
{
	fWantPlay = false;
	fPlaying = false;
}

void Player::Toggle()
{
	if (IsPlaying() || (fTuneThread.joinable() && fWantPlay))
		Pause();
	else
		Play();
}

void Player::Next()
{
	if (IsStream() || fFiles.empty())
		return;
	int32 index = (fIndex + 1) % (int32)fFiles.size();
	if(fShuffle && !fPodcast && fFiles.size()>1) {
        if(fShuffleRemaining.empty()) { fShuffleStarted=true; for(int32 i=0;i<(int32)fFiles.size();++i) if(i!=fIndex)fShuffleRemaining.push_back(i); static std::mt19937 rng(std::random_device{}()); std::shuffle(fShuffleRemaining.begin(),fShuffleRemaining.end(),rng); }
        index=fShuffleRemaining.back(); fShuffleRemaining.pop_back();
    }
	Load(index, true);
}

void Player::AdvanceFinished()
{
 if(IsStream() || fFiles.empty()) return;
 if(fRepeat==2) { Load(fIndex,true); return; }
 if(fRepeat==0 && ((!fShuffle && fIndex==(int32)fFiles.size()-1) || (fShuffle && (fFiles.size()==1 || (fShuffleStarted && fShuffleRemaining.empty()))))) { Pause(); return; }
 Next();
}

void Player::Previous()
{
	if (IsStream() || fFiles.empty())
		return;
	int32 index = fIndex - 1;
	if (index < 0)
		index = (int32)fFiles.size() - 1;
	Load(index, true);
}

BString
Player::TrackTitle(int32 index) const
{
	if (IsStream())
		return index == 0 ? Title() : BString();
	if (index < 0 || index >= (int32)fFiles.size())
		return BString();
	return TitleFor(fFiles[index]);
}

void Player::PlayAt(int32 index)
{
	if (IsStream()) {
		// Tuning in again reconnects, useful when a stream has dropped. The URL
		// is copied first: PlayUrl() rewrites fStreamUrl, and it cannot read
		// from the buffer it is about to replace.
		if (index == 0) {
			const BString url(fStreamUrl);
			PlayUrl(url.String());
		}
		return;
	}
	if (index < 0 || index >= (int32)fFiles.size())
		return;
	Load(index, true);
}

void
Player::PlayUrl(const char* url)
{
	if (url == NULL || url[0] == '\0')
		return;

	BUrl parsed(url, false);
	if (!parsed.IsValid()) {
		SetStatus("BAD STREAM URL");
		return;
	}

	// Window thread only: keep the latest selection, never join a network
	// worker here. Cancellation only signals the source; cleanup is off-UI.
	const BString streamUrl(url);
	fPlaying = false;
	fReady = false;
	fFiles.clear();
	fIndex = 0;
	fStreamUrl = streamUrl;
	fPodcast = false;
	fStreaming = true;
	fFinished = false;
	fDuration = 0.0;
	fBaseSeconds = 0.0;
	fFramesOut = 0;
	SetTitle(NameForStream(parsed));
	SetStatus("CONNECTING...");
	fWantPlay = true;
	fTunePending = true;
	CancelTune();
	if (!fTuneThread.joinable()) BeginTune();
}

void Player::CancelTune()
{
	fTuneCancelled = true;
	std::lock_guard<std::mutex> lock(fSourceLock);
	if (fSource != NULL) fSource->SignalAbort();
}

void Player::BeginTune()
{
	fTunePending = false;
	fTuneCancelled = false;
	fTuneDone = false;
	const BString url(fStreamUrl);
	try {
		fTuneThread = std::thread([this, url]() {
			StopThread();
			Close();
			fAtEnd = false;
			fFinished = false;
			fSeekPending = false;
			fDecodeError = B_OK;
			fStall = 0;
			fPrevLeft = fPrevRight = 0.0f;
			fResamplePos = 0.0;
			ClearRing();
			fTuneOpened = !fTuneCancelled.load() && OpenUrl(url);
			if (fTuneCancelled.load()) { Close(); fTuneOpened = false; }
			fTuneDone = true;
		});
	} catch (const std::system_error&) {
		SetStatus("CANNOT START CONNECTION");
	}
}

void Player::PollTune()
{
	if (!fTuneThread.joinable() || !fTuneDone.load()) return;
	fTuneThread.join();
	if (fTunePending) { SetStatus("CONNECTING..."); BeginTune(); return; }
	if (!fTuneOpened || fTuneCancelled.load()) {
		SetStatus("NO STREAM CONNECTION");
		return;
	}
	SetStatus("");
	fReady = true;
	StartThread();
	if (fWantPlay) Play();
}

void Player::FinishTuneForLocal()
{
	fTunePending = false;
	if (fTuneThread.joinable()) {
		CancelTune();
		fTuneThread.join();
	}
}

void Player::Seek(double seconds)
{
	if (!HasTrack())
		return;
	// A live stream has no timeline to seek within. Podcasts over HTTP do
	// report a duration, and seeking those is left to the streamer.
	if (IsStream() && fDuration.load() <= 0.0)
		return;
	const double duration = fDuration.load();
	if (duration > 0.0) {
		if (seconds < 0.0)
			seconds = 0.0;
		if (seconds > duration)
			seconds = duration;
	}
	fSeekTarget = seconds;
	fBaseSeconds = seconds;
	fFramesOut = 0;
	fFinished = false;
	fAtEnd = false;
	ClearRing();
	fSeekPending = true;
}

void Player::SetVolume(float volume)
{
	if (volume < 0.0f)
		volume = 0.0f;
	if (volume > 1.0f)
		volume = 1.0f;
	fVolume = volume;
}

double Player::Position() const
{
	double position = fBaseSeconds.load()
		+ (double)fFramesOut.load() / (double)kOutputRate;
	const double duration = fDuration.load();
	if (duration > 0.0 && position > duration)
		position = duration;
	if (position < 0.0)
		position = 0.0;
	return position;
}

bool Player::ConsumeFinished()
{
	return fFinished.exchange(false);
}

// --------------------------------------------------------------- loading ---

void Player::Load(int32 index, bool startPlaying)
{
	FinishTuneForLocal();
	fTuneCancelled = false;
	if (index < 0 || index >= (int32)fFiles.size())
		return;

	StopThread();
	Close();

	const bool samePodcast = fPodcast && fIndex == index;
	const BString podcastTitle = samePodcast ? Title() : BString();
	fIndex = index;
	fStreamUrl.SetTo("");
	fPodcast = samePodcast;
	fStreaming = false;
	SetTitle(samePodcast ? podcastTitle : TitleFor(fFiles[index]));
	SetStatus("");
	fDuration = 0.0;
	fBaseSeconds = 0.0;
	fFramesOut = 0;
	fAtEnd = false;
	fFinished = false;
	fDecodeError = B_OK;
	fStall = 0;
	fPrevLeft = fPrevRight = 0.0f;
	fResamplePos = 0.0;
	ClearRing();

	if (!Open(fFiles[index])) {
		SetStatus("CAN'T PLAY THIS FILE");
		fPlaying = false;
		return;
	}

	fReady = true;
	StartThread();
	if (startPlaying)
		Play();
	else
		fPlaying = false;
}

bool Player::Open(const entry_ref& file)
{
	fprintf(stderr,"[player] Opening local file: %s\n",file.name);
	fMedia = new BMediaFile(&file);
	return OpenMedia();
}

bool Player::OpenUrl(const BString& url)
{
	// The URL is now fetched by this application, not by the Media Kit's
	// streamer, so https is worth trying first: BHttpRequest verifies
	// certificates the same way the station list already does. Plain http is
	// the fallback for hosts that refuse TLS.
	if (TryOpenUrl(url)) {
		fprintf(stderr, "bee-retuned: tuned %s\n", url.String());
		return true;
	}
	fprintf(stderr, "bee-retuned: failed %s\n", url.String());

	if (!fTuneCancelled.load() && url.ICompare("https://", 8) == 0) {
		BString plain("http://");
		plain << (url.String() + 8);
		if (TryOpenUrl(plain)) {
			fprintf(stderr, "bee-retuned: tuned %s\n", plain.String());
			return true;
		}
		fprintf(stderr, "bee-retuned: failed %s\n", plain.String());
	}

	return false;
}

bool Player::TryOpenUrl(const BString& url)
{
	// StreamSource does the HTTP(S) fetch with BHttpRequest and buffers it; the
	// Media Kit then reads that buffer like a file. Handing the URL to the
	// streamer add-on instead is what produced the TLS failures, and it passed
	// Icecast metadata straight to the decoder.
	if (fTuneCancelled.load()) return false;
	StreamSource* source = new StreamSource(url.String());
	{
		std::lock_guard<std::mutex> lock(fSourceLock);
		fSource = source;
		if (fTuneCancelled.load()) source->SignalAbort();
	}
	if (fTuneCancelled.load()) { Close(); return false; }
	source->SetLimiter(0x40000);

	const status_t started = source->Start();
	if (started != B_OK) {
		fprintf(stderr, "bee-retuned: cannot fetch %s: %s\n", url.String(),
			strerror(started));
		Close();
		return false;
	}

	// Bound the sniffing pass, then let it read freely once a track is open.
	fMedia = new BMediaFile(source);

	const bool opened = OpenMedia();
	if (opened)
		source->SetLimiter(0);
	return opened;
}

bool Player::OpenMedia()
{
	if (fMedia == NULL)
		return false;

	const status_t init=fMedia->InitCheck();
	if (init != B_OK) {
		fprintf(stderr,"[player] MediaFile InitCheck: %ld (%s)\n",(long)init,strerror(init));
		Close();
		return false;
	}

	const int32 tracks = fMedia->CountTracks();
	fprintf(stderr,"[player] Media tracks: %ld\n",(long)tracks);
	for (int32 i = 0; i < tracks; i++) {
		BMediaTrack* track = fMedia->TrackAt(i);
		if (track == NULL)
			continue;

		// Uncompressed PCM reports B_MEDIA_RAW_AUDIO, but compressed audio
		// (MP3, FLAC, AAC, Vorbis…) reports B_MEDIA_ENCODED_AUDIO. IsAudio()
		// accepts both while still rejecting video and subtitle tracks.
		media_format encoded;
		encoded.Clear();
		if (track->EncodedFormat(&encoded) != B_OK || !encoded.IsAudio()) {
			fMedia->ReleaseTrack(track);
			continue;
		}

		media_format wanted;
		wanted.Clear();
		wanted.type = B_MEDIA_RAW_AUDIO;
		wanted.u.raw_audio.frame_rate = (float)kOutputRate;
		wanted.u.raw_audio.channel_count = kOutputChannels;
		wanted.u.raw_audio.format = media_raw_audio_format::B_AUDIO_FLOAT;
		wanted.u.raw_audio.byte_order = B_MEDIA_HOST_ENDIAN;
		wanted.u.raw_audio.buffer_size = 4096;

		const status_t decoded=track->DecodedFormat(&wanted);
		if (decoded != B_OK) {
			fprintf(stderr,"[player] DecodedFormat: %ld (%s)\n",(long)decoded,strerror(decoded));
			fMedia->ReleaseTrack(track);
			continue;
		}

		fTrack = track;
		fFormat = wanted.u.raw_audio;
		fSourceRate = fFormat.frame_rate > 0.0f ? fFormat.frame_rate : (float)kOutputRate;
		fSourceChannels = fFormat.channel_count > 0 ? fFormat.channel_count : 2;

		// A station has no length. What the decoder reports here is only how
		// much of the buffer it could sniff, so taking it as a duration both
		// froze the clock at that value (Position() clamps to Duration()) and
		// filled the progress rail. A zero duration is the "live" the display
		// and the rail already expect.
		if (IsStream()) {
			fDuration = 0.0;
		} else {
			bigtime_t duration = track->Duration();
			if (duration <= 0) {
				const int64 frames = track->CountFrames();
				if (frames > 0)
					duration = (bigtime_t)(frames * 1000000LL / (int64)fSourceRate);
			}
			fDuration = duration > 0 ? (double)duration / 1000000.0 : 0.0;
		}
		return true;
	}

	Close();
	return false;
}

void Player::Close()
{
	fReady = false;
	// Stop the source before the media file that reads from it is destroyed:
	// its reader thread may still be inside a read, and that read must return
	// before the object it reads from goes away.
	if (fSource != NULL)
		fSource->Abort();

	if (fTrack != NULL && fMedia != NULL) {
		fMedia->ReleaseTrack(fTrack);
		fTrack = NULL;
	}

	delete fMedia;
	fMedia = NULL;

	// The source has to outlive the media file reading from it.
	StreamSource* oldSource;
	{
		std::lock_guard<std::mutex> lock(fSourceLock);
		oldSource = fSource;
		fSource = NULL;
	}
	delete oldSource;
}

// -------------------------------------------------------------- decoding ---

void Player::StartThread()
{
	fStopThread = false;
	if (pthread_create(&fThread, NULL, &Player::ThreadEntry, this) == 0)
		fThreadRunning = true;
}

void Player::StopThread()
{
	if (!fThreadRunning.load())
		return;
	fStopThread = true;
	// A stream read blocks until data arrives or the source is aborted. Without
	// this the join waits out the stream timeout, freezing the window every
	// time the station or file changes.
	if (fSource != NULL)
		fSource->Abort();
	pthread_join(fThread, NULL);
	fThreadRunning = false;
	fStopThread = false;
}

void* Player::ThreadEntry(void* self)
{
	static_cast<Player*>(self)->DecodeLoop();
	return NULL;
}

void Player::DecodeLoop()
{
	while (!fStopThread.load()) {
		if (fSeekPending.exchange(false)) {
			if (fTrack != NULL) {
				bigtime_t target = (bigtime_t)(fSeekTarget.load() * 1000000.0);
				if (fTrack->SeekToTime(&target) == B_OK) {
					ClearRing();
					fResamplePos = 0.0;
					fPrevLeft = fPrevRight = 0.0f;
					fAtEnd = false;
				}
			}
			continue;
		}

		if (!fPlaying.load()) {
			snooze(15000);
			continue;
		}

		if (fAtEnd.load()) {
			snooze(15000);
			continue;
		}

		size_t buffered = 0;
		pthread_mutex_lock(&fRingLock);
		buffered = fRingCount;
		pthread_mutex_unlock(&fRingLock);

		if (buffered + (size_t)kDecodeFrames > kRingFrames) {
			snooze(6000);
			continue;
		}

		const int64 decoded = DecodeChunk();
		if (decoded <= 0) {
			// A network stream needs buffering: the first reads can come back
			// empty without the stream being over. Only give up after a while,
			// or immediately for a local file that cannot be decoded.
			if (IsStream() && ++fStall < 600) {
				snooze(20000);
				continue;
			}
			// A stream that stops delivering is a failure, not an ending: say
			// so instead of falling silent behind a live title.
			if (IsStream()) {
				SetStatus(fDecodeError != B_OK
					? "STREAM DROPPED" : "NO AUDIO IN STREAM");
				fPlaying = false;
			}
			fAtEnd = true;
			continue;
		}

		fStall = 0;
	}
}

int64 Player::DecodeChunk()
{
	if (fTrack == NULL)
		return -1;

	const int64 channels = fSourceChannels > 0 ? fSourceChannels : 2;
	const size_t needed = (size_t)kDecodeFrames * (size_t)channels * 4;
	if (fRaw.size() < needed)
		fRaw.resize(needed);

	int64 frames = kDecodeFrames;
	media_header header;
	const status_t result = fTrack->ReadFrames(fRaw.data(), &frames, &header);
			if (result != B_OK) {
		// 0 means "nothing yet"; the decode loop decides whether that is a
		// stall it should wait out or the end of the track.
		if (fDecodeError != result) fprintf(stderr,"[player] ReadFrames: %ld (%s)\n",(long)result,strerror(result));
		fDecodeError = result;
		return 0;
	}
	if (frames <= 0) {
		// A clean read that produced nothing yet; not an error of its own.
		fDecodeError = B_OK;
	fStall = 0;
		return 0;
	}

	Convert(fRaw.data(), frames);
	return frames;
}

void Player::Convert(const void* raw, int64 frames)
{
	const int32 channels = fSourceChannels > 0 ? fSourceChannels : 2;
	fTemp.resize((size_t)frames * 2);

	if (fFormat.format == media_raw_audio_format::B_AUDIO_FLOAT) {
		const float* source = static_cast<const float*>(raw);
		for (int64 i = 0; i < frames; i++) {
			const float left = source[i * channels];
			const float right = channels > 1 ? source[i * channels + 1] : left;
			fTemp[i * 2] = left;
			fTemp[i * 2 + 1] = right;
		}
	} else if (fFormat.format == media_raw_audio_format::B_AUDIO_SHORT) {
		const int16* source = static_cast<const int16*>(raw);
		for (int64 i = 0; i < frames; i++) {
			const float left = source[i * channels] / 32768.0f;
			const float right = channels > 1 ? source[i * channels + 1] / 32768.0f : left;
			fTemp[i * 2] = left;
			fTemp[i * 2 + 1] = right;
		}
	} else {
		// Unsupported sample format: keep the timeline moving with silence.
		for (int64 i = 0; i < frames * 2; i++)
			fTemp[i] = 0.0f;
	}

	if (fabsf(fSourceRate - (float)kOutputRate) < 0.5f) {
		Push(fTemp.data(), (size_t)frames);
		return;
	}

	// Linear resampling from the file's rate to the output rate.
	const double step = (double)fSourceRate / (double)kOutputRate;
	std::vector<float> output;
	output.reserve((size_t)((double)frames / step) * 2 + 4);

	while (fResamplePos < (double)frames) {
		const int64 index = (int64)fResamplePos;
		const float fraction = (float)(fResamplePos - (double)index);
		const int64 next = index + 1;

		const float left0 = fTemp[index * 2];
		const float right0 = fTemp[index * 2 + 1];
		const float left1 = next < frames ? fTemp[next * 2] : left0;
		const float right1 = next < frames ? fTemp[next * 2 + 1] : right0;

		output.push_back(left0 + (left1 - left0) * fraction);
		output.push_back(right0 + (right1 - right0) * fraction);
		fResamplePos += step;
	}

	fResamplePos -= (double)frames;
	if (fResamplePos < 0.0)
		fResamplePos = 0.0;

	float* last = fTemp.data() + (frames - 1) * 2;
	fPrevLeft = last[0];
	fPrevRight = last[1];

	Push(output.data(), output.size() / 2);
}

void Player::Push(const float* interleaved, size_t frames)
{
	size_t done = 0;
	while (done < frames) {
		if (fStopThread.load())
			return;

		pthread_mutex_lock(&fRingLock);
		const size_t space = kRingFrames - fRingCount;
		size_t chunk = frames - done;
		if (chunk > space)
			chunk = space;
		for (size_t i = 0; i < chunk * 2; i++) {
			fRing[fRingWrite] = interleaved[done * 2 + i];
			fRingWrite = (fRingWrite + 1) % fRingSize;
		}
		fRingCount += chunk;
		pthread_mutex_unlock(&fRingLock);

		done += chunk;
		if (done < frames)
			snooze(2000);
	}
}

void Player::ClearRing()
{
	pthread_mutex_lock(&fRingLock);
	fRingRead = 0;
	fRingWrite = 0;
	fRingCount = 0;
	pthread_mutex_unlock(&fRingLock);
}

// ---------------------------------------------------------------- output ---

void Player::OutputProc(void* cookie, void* buffer, size_t size,
	const media_raw_audio_format& /*format*/)
{
	Player* self = static_cast<Player*>(cookie);
	float* out = static_cast<float*>(buffer);
	const size_t frames = size / (sizeof(float) * kOutputChannels);

	if (!self->fPlaying.load()) {
		memset(out, 0, size);
		return;
	}

	size_t available = 0;
	if (pthread_mutex_trylock(&self->fRingLock) == 0) {
		available = self->fRingCount < frames ? self->fRingCount : frames;
		for (size_t i = 0; i < available * kOutputChannels; i++) {
			out[i] = self->fRing[self->fRingRead];
			self->fRingRead = (self->fRingRead + 1) % self->fRingSize;
		}
		self->fRingCount -= available;
		pthread_mutex_unlock(&self->fRingLock);
	}

	for (size_t i = available * kOutputChannels; i < frames * kOutputChannels; i++)
		out[i] = 0.0f;

	// Gentle, click-free gain ramp.
	const float target = powf(self->fVolume.load(), 1.8f);
	for (size_t i = 0; i < frames * kOutputChannels; i++) {
		self->fGain += (target - self->fGain) * 0.0015f;
		out[i] *= self->fGain;
	}

	self->fFramesOut += (int64)available;

	// A live stream is never "finished": a dropped connection is the stream
	// source's to repair, and reporting the end here would re-open the station
	// from scratch instead. Only local files advance the playlist.
	if (available == 0 && self->fAtEnd.load() && !self->IsStream())
		self->fFinished = true;
}
