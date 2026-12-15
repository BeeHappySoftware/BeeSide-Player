#pragma once
#include <Window.h>
#include <Messenger.h>
#include "PodcastLibrary.h"
#include "PodcastIndex.h"
#include <future>
class BTextControl;
class BStringView;
class BMessageRunner;
class BListView;
class BTextView;
class ArtworkView;
class PodcastWindow : public BWindow {
public:
 explicit PodcastWindow(BMessenger target);
 ~PodcastWindow();
 void MessageReceived(BMessage*) override;
 bool QuitRequested() override;
 void ReloadSubscriptions();
private:
 void RefreshLists();
 void LoadFeed();
 void Start(bool download);
 void Poll();
 void Status(const std::string&);
 BMessenger target;
 BTextControl* url;
 BTextControl* query;
 BListView* results;
 std::vector<Podcasts::SearchResult> matches;
 bool searching=false;
 void Search();
 void ShowDetails();
 void UpdateArtwork();
 void PollArtwork();
 ArtworkView* artwork;
 BTextView* details;
 std::future<std::string> artJob;
 std::atomic<bool> artCancel{false};
 std::atomic<unsigned> artProgress{0};
 std::string desiredArt, activeArt;
 BStringView* status;
 BListView *feeds,*episodes;
 BMessageRunner* timer;
 std::string root;
 std::vector<std::string> subscriptions;
 Podcasts::Feed feed;
 std::future<std::string> job;
 std::atomic<bool> cancel{false};
 std::atomic<unsigned> progress{0};
 bool downloading=false;
 std::string pending;
};
