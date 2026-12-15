/*
 * SettingsWindow.h — the settings and about panel, in a window of its own.
 *
 * It is drawn at fixed pixel sizes, so its text stays readable however small
 * the cabinet is: the cabinet now carries only the two lists, and everything
 * that used to shrink to a few pixels lives here instead.
 *
 * The window can be borderless, in which case it draws its own header and is
 * moved by it, or titled, in which case the system draws the title bar. A
 * window's look cannot change after construction, so the radio builds a new
 * window when the option is toggled.
 */

#ifndef BEATADDICT_SETTINGS_WINDOW_H
#define BEATADDICT_SETTINGS_WINDOW_H

#include <GraphicsDefs.h>
#include <Messenger.h>
#include <SupportDefs.h>
#include <Window.h>

// Sent to the radio.
enum {
	kMsgSetPalette = 'spal',
	kMsgStartColourPick = 'spck',
	kMsgSettingsLook = 'slok',
	kMsgSettingsClosed = 'scls'
};

// Sent to the window, after the eyedropper has picked a colour.
enum {
	kMsgPageColourChosen = 'spcc'
};

class SettingsView;

class SettingsWindow : public BWindow {
public:
	SettingsWindow(const BMessenger& target, int32 token, int32 palette,
		rgb_color page, bool borderless);

	virtual void MessageReceived(BMessage* message);
	virtual bool QuitRequested();

	// What the radio needs to recognize this window again.
	int32 Token() const { return fToken; }
	int32 Palette() const { return fPalette; }
	rgb_color Page() const { return fPage; }
	bool Borderless() const { return fBorderless; }
	int32 Tab() const { return fTab; }

	// Called by the view when something in it is clicked.
	void CyclePalette();
	void PickColour();
	void ToggleLook();
	void SelectTab(int32 tab);

private:
	void _Refresh();
	void _Send(int32 what);

	BMessenger fTarget;
	int32 fToken;
	int32 fPalette;
	rgb_color fPage;
	bool fBorderless;
	int32 fTab;
	SettingsView* fView;
};

#endif // BEATADDICT_SETTINGS_WINDOW_H
