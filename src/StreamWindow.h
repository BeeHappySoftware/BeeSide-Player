/*
 * StreamWindow.h — a small floating window for pasting an internet radio or
 * podcast URL. It talks to the main window in messages only, so the radio
 * never has to know how the URL was obtained.
 */

#ifndef BEATADDICT_STREAM_WINDOW_H
#define BEATADDICT_STREAM_WINDOW_H

#include <Messenger.h>
#include <Window.h>

class BTextControl;

class StreamWindow : public BWindow {
public:
	explicit StreamWindow(BMessenger target);

	virtual void MessageReceived(BMessage* message);
	virtual bool QuitRequested();

private:
	void _TuneIn();

	BMessenger fTarget;
	BTextControl* fField;
};

#endif // BEATADDICT_STREAM_WINDOW_H
