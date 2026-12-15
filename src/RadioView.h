/*
 * RadioView.h — draws the cabinet and handles every interaction: the play,
 * previous and next keys, the volume knob, the progress rail, window dragging,
 * the resize grip and file drops. Hovering the speaker grille wipes it open to
 * reveal the playlist and options.
 *
 * All drawing is expressed in design units and scaled to the window size.
 */

#ifndef BEATADDICT_RADIO_VIEW_H
#define BEATADDICT_RADIO_VIEW_H

#include <Entry.h>
#include <Messenger.h>
#include <String.h>
#include <View.h>

#include <vector>
#include <future>
#include "PodcastLibrary.h"
#include "PodcastHistory.h"
#include <chrono>
#include "PodcastIndex.h"
#include "RadioBrowser.h"

#include "Theme.h"

class BBitmap;
class BMessageRunner;
class ColourPickWindow;
class Player;
class RadioBrowser;
class SettingsWindow;

class RadioView : public BView {
public:
	RadioView();
	virtual ~RadioView();

	virtual void AttachedToWindow();
	virtual void Draw(BRect updateRect);
	virtual void MouseDown(BPoint where);
	virtual void MouseMoved(BPoint where, uint32 transit,
		const BMessage* dragMessage);
	virtual void MouseUp(BPoint where);
	virtual void MessageReceived(BMessage* message);
	virtual void KeyDown(const char* bytes, int32 numBytes);
 virtual void KeyUp(const char* bytes, int32 numBytes) override;
 virtual void WindowActivated(bool active) override;
	virtual void FrameResized(float width, float height);

	void Tick();
	void ImportFiles(const std::vector<entry_ref>& files);
	void ImportFromMessage(BMessage* message);
	void MusicAction(const char* action);
	// Tunes in an internet stream; it replaces the local queue.
	void PlayUrl(const char* url);

	Player* GetPlayer() const { return fPlayer; }

private:
	void BuildArtwork();
	void RebuildKnob();
	void DrawChassisLayer();
	void DrawLogo();
	void DrawKnobLayer();
	void DrawDisplay();
	void DrawPanel();
	void DrawRows(float scale);
 void DrawPodcastRows(float scale);
 void PodcastPage(int page);
 void PodcastSelect(int32 index);
 void PodcastAction(int option);
 void PodcastPoll();
 void PodcastRefreshAll();
 void PodcastOpml(bool import);
 void StartEpisodeDownload(const Podcasts::Episode& episode);
 std::vector<Podcasts::Episode> fDownloadQueue;
 std::string fDownloadingUrl;
 std::chrono::steady_clock::time_point fSleepUntil{};

 void PodcastQuery(const char* query, bool rss);
 void PodcastSubscribe(const std::string& url);
 void OpenPodcastInput(bool rss);
 bool PodcastEpisodePage() const { return fPodcastPage==2 || fPodcastPage==3 || fPodcastPage==7 || fPodcastPage==8; }
 int fPodcastJobKind=0;
 std::string fPodcastFeedUrl;
 std::vector<std::string> fPodcastDetails;
 int fPodcastReturn=3;
 int32 fPodcastDetailIndex=-1;
 void PodcastDetails();
 void PodcastManage();
 std::vector<Podcasts::SearchResult> fPodcastMatches;
 std::string fPodcastPending;
 int32 PodcastCount() const;
 int fPodcastPage=0;
 int32 fPodcastOffset=0;
 std::string fPodcastRoot, fPodcastStatus;
 std::vector<std::string> fPodcastTitles;
 std::vector<Podcasts::Episode> fPodcastEpisodes;
 std::vector<std::string> fPodcastFeeds;
 int32 fPodcastSelection=-1;
 std::string fLastClickedEpisode;
 int32 fLastClickedPodcastPage=-1;
 std::future<std::string> fPodcastJob;
 std::atomic<bool> fPodcastCancel{false};
 std::atomic<unsigned> fPodcastProgress{0};
public:
 void PodcastPlaybackResult(bool playing);
 void BeginPodcast(const char* url);
 void SavePodcastProgress(bool completed=false);
 void PodcastFinished();
private:
 void LoadPodcastHistory();
 Podcasts::History fListening;
 std::string fActivePodcast;
 bool fHistoryLoaded=false;
 bool fPodcastCompleted=false;
 std::chrono::steady_clock::time_point fLastProgressSave{};
	void DrawPlaylistRows(float scale);
	void DrawStationRows(float scale);
 bool fShuffleMusic=false;
 int32 fRepeatMusic=1;
 std::vector<RadioBrowser::Station> fRecentStations;
 bool fFavouritesView=false;
 bool fTunedFromFavourites=false;
 RadioBrowser::Station fTunedStation;
 std::vector<RadioBrowser::Station> fFavourites;
 std::string fFavouritesPath;
 int32 StationCount() const;
 RadioBrowser::Station StationAt(int32 index) const;
 bool IsFavourite(const RadioBrowser::Station& station) const;
 void LoadFavourites();
 void ToggleFavourite();
 void TuneStation(const RadioBrowser::Station& station, bool favouriteList);

	// SETTINGS is a link in the compartment that opens the settings window,
	// which also carries ABOUT.
	void OpenSettings(int32 tab = 0);
	void DrawNavigation(float scale);
	Rect NavigationRect(int32 row) const;
	int32 NavigationAt(const Point& design) const;
	void ScrollNavigation(int32 steps);
	// SEARCH STATION: a name, and the compartment lists matching stations.
	void OpenSearch();
	void SearchStations(const char* query);

	// The eyedropper: freeze the screen into a full-screen window and let the
	// click that picks the colour land anywhere on it.
	void StartColourPick();
	void UsePalette(int32 preset);
	// The compartment's choices survive a restart.
	void LoadSettings();
	void SaveSettings();
	// The play and skip keys carry their glyphs here so they can show state.
	void DrawKeyGlyphs();
	void DrawPressedKey();
	void DrawGrip();

	void SetVolume(float volume);
	void Activate(int32 hit);
	// Walks the file queue, or the station list while a stream is playing.
	void StepTrack(int32 direction);
	void ShowMenu(BPoint where);
	int32 HitTest(BPoint where) const;
	float RatioAt(BPoint where) const;
	Point ToDesign(BPoint where) const;

	void UpdateHover(BPoint where);
	void AnimateReveal();
	void ScrollPlaylist(int32 steps);
	int32 PanelRowAt(const Point& design) const;
	int32 PanelOptionAt(const Point& design) const;
	Rect PanelPillRect(int32 option) const;
	void SelectTab(int32 tab);

	// Compartment magnification for small windows.
	float PanelZoom() const;
	float PanelRowHeight() const;
	int32 PanelVisibleRows() const;
	void ClampPanelOffsets();

	Player* fPlayer;
	std::chrono::steady_clock::time_point fLastResize{};
    BBitmap* fChassis;
	BBitmap* fKnob;
	float fKnobVolume;
	float fScale;

	int32 fPressed;
	int32 fDragMode;
	BPoint fWindowDragStart;
	BPoint fWindowAnchor;
	Point fKnobDragStart;
	float fVolumeAtDrag;

	BMessageRunner* fAnimator;
	float fReveal;
	float fRevealTarget;
	bool fGrilleHovered;
	int32 fPlaylistOffset;
	int32 fHoverIndex;
	int32 fHoverOption;

	RadioBrowser* fRadio;
	int32 fPanelTab;
	bool fNavigation;
	int32 fNavigationOffset;
	int32 fPalette;
	rgb_color fPageColour;
	ColourPickWindow* fPickWindow;
	BMessenger fSearchWindow;
 long long fHertzLastMinute=-1;
 std::chrono::steady_clock::time_point fHertzStart{};
 bool fHertzVisible=false, fHertzHDown=false, fHertzJDown=false;
 void DrawHertz();
 void ShowHertz();
 BBitmap* fHertzSprites[2]={};
 int fHertzFrames[2]={-1,-1};
 bool fHertzRest=false, fHertzNextRest=false;
 int32 fHertzMode=0;
 bool fHertzSettled=false;
 void UpdateHertzMode(int32 mode);
 bool HertzHit(const Point& point) const;
	SettingsWindow* fSettingsWindow;
	// Distinguishes this window's close message from an earlier one's.
	int32 fSettingsToken;
	bool fSettingsBorderless;
	int32 fStationOffset;
	int32 fLastRadioState;

	BString fLastTime;
	BString fLastTitle;
	BString fLastStatus;
	bool fLastPodcast = false;
	bool fLastPlaying;
	bool fLastHasTrack;

};

#endif // BEATADDICT_RADIO_VIEW_H
