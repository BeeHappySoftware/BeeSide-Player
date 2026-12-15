/*
 * RadioWindow.h — the borderless window. It has no title tab, no border and
 * no resize corner; the view inside draws the whole cabinet.
 */

#ifndef BEATADDICT_RADIO_WINDOW_H
#define BEATADDICT_RADIO_WINDOW_H

#include <Window.h>

class BFilePanel;
class BMessageRunner;
class RadioView;
class StreamWindow;
class PodcastWindow;

enum {
	kMsgOpenPodcast = 'opcp',
	kMsgPodcastClosed = 'pccl',
	kMsgPlayPodcast = 'pcpy',
 kMsgPodcastStatus = 'pcst',
	kMsgTick = 'tick',
	kMsgAnimate = 'anim',
	kMsgOpenFiles = 'opfl',
	kMsgOpenPanel = 'opnl',
	kMsgOpenStream = 'opst',
	kMsgPlayUrl = 'purl',
	kMsgStreamClosed = 'strc',
	kMsgSearchStations = 'srch',
	kMsgSearchClosed = 'srcc',
	kMsgQuitApp = 'quit',
	kMsgColourChosen = 'clrc'
};

class RadioWindow : public BWindow {
public:
	RadioWindow();
	virtual ~RadioWindow();

	virtual void MessageReceived(BMessage* message);
	virtual bool QuitRequested();
    void FrameResized(float width, float height) override;
	bool NativeWindow() const { return fNativeWindow; }
	void ToggleWindowStyle();

	// Writes the frame out while the window still exists; called from the
	// application's quit request, which always runs.
	void RememberFrame();

private:
	bool fNativeWindow = false;
    bool fCorrectingSize = false;
    float fProportionalWidth = 0;
    float fProportionalHeight = 0;
	RadioView* fView;
	BFilePanel* fPanel;
	BMessageRunner* fRunner;
	StreamWindow* fStreamWindow;
	PodcastWindow* fPodcastWindow;
};

#endif // BEATADDICT_RADIO_WINDOW_H
