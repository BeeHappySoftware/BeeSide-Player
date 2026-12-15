/*
 * RadioBrowser.h — fetches a station list from radio-browser.info, a free and
 * open directory of internet radio stations (https://api.radio-browser.info).
 *
 * The fetch runs on its own thread and the UI polls State(); no network code
 * ever runs on the interface thread. Requests are HTTPS through BSecureSocket.
 */

#ifndef BEATADDICT_RADIO_BROWSER_H
#define BEATADDICT_RADIO_BROWSER_H

#include <atomic>
#include <pthread.h>
#include <vector>

#include <String.h>

class RadioBrowser {
public:
	enum {
		kIdle = 0,
		kLoading,
		kReady,
		kFailed
	};

	struct Station {
		BString name;
		BString url;
		BString detail;
		BString uuid;
	};

	RadioBrowser();
	~RadioBrowser();

	// Asks the worker for a fresh list; does nothing while one is running.
	void Fetch();

	// Same, but for stations whose name matches `query`; an empty query asks
	// for the top list again.
	void Search(const BString& query);
	// The text the current list was asked for, empty for the top list.
	BString Query() const;

	int32 State() const { return fState.load(); }
	// Only meaningful after State() == kFailed.
	BString Error() const;

	int32 Count() const;
	// Returns a copy, so the UI never touches shared state directly.
	Station At(int32 index) const;

	// radio-browser asks apps to report which station was played.
	void NoteClick(const BString& uuid);

private:
	static void* _Entry(void* self);
	void _Run();
	bool _FetchOnce(int32& stationCount);
	bool _HttpGet(const BString& urlString, BString& body, int32 hop);
	void _Parse(const char* json, size_t length);
	void _SendClick(const BString& uuid);
	void _SetError(const char* text);

	std::vector<Station> fStations;
	mutable pthread_mutex_t fLock;
	BString fError;
	BString fPendingClick;
	// Guarded by fLock: written from the interface thread, read by the worker.
	BString fQuery;

	pthread_t fThread;
	std::atomic<bool> fStop;
	std::atomic<bool> fFetchRequested;
	std::atomic<int32> fState;
};

#endif // BEATADDICT_RADIO_BROWSER_H
