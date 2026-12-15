/*
 * Screen.h — hand-written subset of <Screen.h> for the host-side syntax check.
 * Only what the application uses; the real header lives on Haiku.
 */

#ifndef BEATADDICT_STUB_SCREEN_H
#define BEATADDICT_STUB_SCREEN_H

#include "StubBe.h"

class BWindow;

typedef int32 screen_id;

extern const screen_id B_MAIN_SCREEN_ID;

class BScreen {
public:
	BScreen(BWindow* window);
	BScreen(screen_id id);

	BRect Frame() const;
	status_t GetBitmap(BBitmap** bitmap, bool drawCursor = true,
		BRect* bounds = NULL);

	bool IsValid() const;
	status_t SetToNext();

	rgb_color DesktopColor() const;
	rgb_color DesktopColor(uint32 workspace) const;
};

#endif // BEATADDICT_STUB_SCREEN_H
