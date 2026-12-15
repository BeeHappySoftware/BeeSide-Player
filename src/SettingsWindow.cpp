#include "SettingsWindow.h"

#include "Theme.h"

#include <Font.h>
#include <Message.h>
#include <String.h>

#include <stdio.h>

namespace {

// Fixed sizes, in pixels: nothing here follows the cabinet's scale, which is
// the point of moving these controls out of the compartment.
const float kWidth = 420.0f;
const float kTitledHeight = 272.0f;
const float kBorderlessHeight = 302.0f;
const float kHeaderHeight = 30.0f;
const float kRowHeight = 46.0f;

enum {
	kRowCabinet = 0,
	kRowPageColour,
	kRowWindow,
	kRowCount
};

enum {
	kTabSettings = 0,
	kTabAbout
};

const rgb_color kBackground = { 18, 26, 24, 255 };
const rgb_color kLine = { 46, 64, 58, 255 };
const rgb_color kHover = { 30, 44, 40, 255 };
const rgb_color kText = { 207, 227, 216, 255 };
const rgb_color kDim = { 148, 172, 162, 255 };
const rgb_color kAccent = { 159, 216, 194, 255 };

const char* const kAboutLines[] = {
 "Bee Side Player 0.9.13 - Music, radio and podcasts.",
 "Freeware: free for personal and commercial use.",
 "Original source available at the owner's discretion.",
 "Third-party components retain their own licences.",
 "Thanks to Haiku, Radio Browser and Podcast Index.",
 "Hertz - Chief Listening Officer.",
 "See the installed Bee Side Player documentation for terms."
};

float
TabsTop(bool borderless)
{
	return borderless ? kHeaderHeight + 8.0f : 8.0f;
}

BRect
TabRect(int32 tab, bool borderless)
{
	const float top = TabsTop(borderless);
	const float left = tab == kTabSettings ? 16.0f : 132.0f;
	const float right = tab == kTabSettings ? 118.0f : 196.0f;
	return BRect(left, top, right, top + 24.0f);
}

float
RowsTop(bool borderless)
{
	return TabsTop(borderless) + 46.0f;
}

BRect
RowRect(int32 row, bool borderless)
{
	const float top = RowsTop(borderless) + (float)row * kRowHeight;
	return BRect(12.0f, top, kWidth - 12.0f, top + 40.0f);
}

BRect
CloseRect()
{
	return BRect(kWidth - 34.0f, 2.0f, kWidth - 8.0f, 28.0f);
}

} // namespace

// The whole panel is painted by this view: tab labels, value pills, the swatch
// and the about text. It is all fixed-size text, so it never goes illegible.
class SettingsView : public BView {
public:
	SettingsView(SettingsWindow* window, BRect frame)
		:
		BView(frame, "settings panel", B_FOLLOW_ALL, B_WILL_DRAW),
		fWindow(window),
		fHover(-1),
		fDragging(false)
	{
		SetViewColor(kBackground);
	}

	virtual void Draw(BRect)
	{
		SetDrawingMode(B_OP_COPY);
		SetHighColor(kBackground);
		FillRect(Bounds());

		const bool borderless = fWindow->Borderless();
		if (borderless)
			_DrawHeader();

		_DrawTabs(borderless);

		if (fWindow->Tab() == kTabSettings)
			_DrawRows(borderless);
		else
			_DrawAbout(borderless);
	}

	virtual void MouseDown(BPoint where)
	{
		if (fWindow->Borderless() && CloseRect().Contains(where)) {
			fWindow->PostMessage(B_QUIT_REQUESTED);
			return;
		}

		for (int32 tab = 0; tab < 2; tab++) {
			if (TabRect(tab, fWindow->Borderless()).Contains(where)) {
				fWindow->SelectTab(tab);
				return;
			}
		}

		if (!fWindow->Borderless() || where.y >= kHeaderHeight) {
			if (fWindow->Tab() == kTabSettings) {
				for (int32 row = 0; row < kRowCount; row++) {
					if (!RowRect(row, fWindow->Borderless()).Contains(where))
						continue;

					if (row == kRowCabinet)
						fWindow->CyclePalette();
					else if (row == kRowPageColour)
						fWindow->PickColour();
					else
						fWindow->ToggleLook();
					return;
				}
			}
			return;
		}

		// The header is this window's title bar: dragging it moves the window.
		fDragging = true;
		fDragStart = ConvertToScreen(where);
		fWindowStart = fWindow->Frame().LeftTop();
		SetMouseEventMask(B_POINTER_EVENTS);
	}

	virtual void MouseMoved(BPoint where, uint32, const BMessage*)
	{
		if (fDragging) {
			const BPoint screen = ConvertToScreen(where);
			fWindow->MoveTo(fWindowStart + (screen - fDragStart));
			return;
		}

		int32 hover = -1;
		if (fWindow->Tab() == kTabSettings) {
			for (int32 row = 0; row < kRowCount; row++) {
				if (RowRect(row, fWindow->Borderless()).Contains(where)) {
					hover = row;
					break;
				}
			}
		}

		if (hover != fHover) {
			fHover = hover;
			Invalidate();
		}
	}

	virtual void MouseUp(BPoint)
	{
		fDragging = false;
	}

private:
	void _DrawHeader()
	{
		SetHighColor(kLine);
		FillRect(BRect(0, kHeaderHeight - 1.0f, kWidth, kHeaderHeight));

		BFont title(*be_plain_font);
		title.SetSize(11.0f);
		SetFont(&title);
		SetHighColor(kText);
		DrawString("BEE RETUNED SETTINGS", BPoint(16.0f, 20.0f));

		// The close cross, because a borderless window has no system one.
		const BRect close = CloseRect();
		SetHighColor(kDim);
		SetPenSize(1.8f);
		StrokeLine(BPoint(close.left + 7.0f, close.top + 7.0f),
			BPoint(close.right - 7.0f, close.bottom - 7.0f));
		StrokeLine(BPoint(close.right - 7.0f, close.top + 7.0f),
			BPoint(close.left + 7.0f, close.bottom - 7.0f));
		SetPenSize(1.0f);
	}

	void _DrawTabs(bool borderless)
	{
		static const char* const kLabels[] = { "SETTINGS", "ABOUT" };

		BFont font(*be_plain_font);
		font.SetSize(11.0f);
		SetFont(&font);

		for (int32 tab = 0; tab < 2; tab++) {
			const BRect rect = TabRect(tab, borderless);
			SetHighColor(tab == fWindow->Tab() ? kAccent : kDim);
			DrawString(kLabels[tab], BPoint(rect.left, rect.bottom - 6.0f));
		}

		const BRect active = TabRect(fWindow->Tab(), borderless);
		SetHighColor(kAccent);
		FillRect(BRect(active.left, active.bottom + 2.0f, active.left + 30.0f,
			active.bottom + 4.0f));

		SetHighColor(kLine);
		FillRect(BRect(12.0f, active.bottom + 8.0f, kWidth - 12.0f,
			active.bottom + 9.0f));
	}

	void _DrawRows(bool borderless)
	{
		static const char* const kLabels[] = { "CABINET", "PAGE COLOUR", "WINDOW" };

		BString values[kRowCount];
		values[kRowCabinet] = Theme::PaletteName(fWindow->Palette());
		values[kRowCabinet] << "  >";
		const rgb_color page = fWindow->Page();
		values[kRowPageColour].SetToFormat("#%02X%02X%02X  PICK…",
			page.red, page.green, page.blue);
		values[kRowWindow] = fWindow->Borderless() ? "BORDERLESS  >" : "TITLED  >";

		BFont label(*be_plain_font);
		label.SetSize(10.5f);
		BFont value(*be_plain_font);
		value.SetSize(10.5f);

		for (int32 row = 0; row < kRowCount; row++) {
			const BRect rect = RowRect(row, borderless);
			const bool hovered = row == fHover;

			if (hovered) {
				SetHighColor(kHover);
				FillRoundRect(rect, 8.0f, 8.0f);
			}

			SetFont(&label);
			SetHighColor(kDim);
			DrawString(kLabels[row], BPoint(rect.left + 12.0f, rect.top + 25.0f));

			// The value sits in a pill at the right of the row.
			const BRect pill(rect.right - 176.0f, rect.top + 7.0f,
				rect.right - 8.0f, rect.bottom - 7.0f);
			SetHighColor(hovered ? kAccent : kLine);
			StrokeRoundRect(pill, 7.0f, 7.0f);

			SetFont(&value);
			SetHighColor(hovered ? kAccent : kText);
			const float width = value.StringWidth(values[row].String());
			DrawString(values[row].String(),
				BPoint(pill.left + (pill.Width() - width) / 2.0f, pill.top + 18.0f));

			if (row == kRowPageColour) {
				// A swatch, so the stored colour is visible at a glance.
				const BRect swatch(pill.left - 30.0f, rect.top + 13.0f,
					pill.left - 12.0f, rect.top + 27.0f);
				SetHighColor(page);
				FillRoundRect(swatch, 3.0f, 3.0f);
				SetHighColor(kLine);
				StrokeRoundRect(swatch, 3.0f, 3.0f);
			}
		}
	}

	void _DrawAbout(bool borderless)
	{
		const float top = RowsTop(borderless);

		BFont heading(*be_plain_font);
		heading.SetSize(13.0f);
		SetFont(&heading);
		SetHighColor(kAccent);
		DrawString("BEE RETUNED", BPoint(24.0f, top + 14.0f));

		BFont body(*be_plain_font);
		body.SetSize(10.5f);
		SetFont(&body);

		const int32 lines = (int32)(sizeof(kAboutLines) / sizeof(kAboutLines[0]));
		for (int32 i = 0; i < lines; i++) {
			SetHighColor(i == 0 ? kText : kDim);
			DrawString(kAboutLines[i], BPoint(24.0f, top + 42.0f + (float)i * 19.0f));
		}
	}

	SettingsWindow* fWindow;
	int32 fHover;
	bool fDragging;
	BPoint fDragStart;
	BPoint fWindowStart;
};

SettingsWindow::SettingsWindow(const BMessenger& target, int32 token,
	int32 palette, rgb_color page, bool borderless)
	:
	BWindow(BRect(0, 0, kWidth - 1.0f,
			(borderless ? kBorderlessHeight : kTitledHeight) - 1.0f),
		"Bee Side Player settings",
		borderless ? B_NO_BORDER_WINDOW_LOOK : B_TITLED_WINDOW_LOOK,
		B_FLOATING_APP_WINDOW_FEEL,
		B_NOT_RESIZABLE | B_NOT_ZOOMABLE | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target),
	fToken(token),
	fPalette(palette),
	fPage(page),
	fBorderless(borderless),
	fTab(kTabSettings),
	fView(NULL)
{
	fPage.alpha = 255;
	fView = new SettingsView(this, Bounds());
	AddChild(fView);
	CenterOnScreen();
}

void
SettingsWindow::MessageReceived(BMessage* message)
{
	if (message->what == kMsgPageColourChosen) {
		int32 rgb = 0;
		if (message->FindInt32("rgb", &rgb) == B_OK) {
			fPage.red = (rgb >> 16) & 0xFF;
			fPage.green = (rgb >> 8) & 0xFF;
			fPage.blue = rgb & 0xFF;
			fPage.alpha = 255;
			_Refresh();
		}
		return;
	}

	BWindow::MessageReceived(message);
}

bool
SettingsWindow::QuitRequested()
{
	// Lets the radio drop its pointer to us before we are deleted.
	BMessage closed(kMsgSettingsClosed);
	closed.AddInt32("token", fToken);
	fTarget.SendMessage(&closed);
	return true;
}

void
SettingsWindow::CyclePalette()
{
	fPalette = (fPalette + 1) % Theme::kPaletteCount;

	BMessage out(kMsgSetPalette);
	out.AddInt32("palette", fPalette);
	fTarget.SendMessage(&out);

	_Refresh();
}

void
SettingsWindow::PickColour()
{
	// The eyedropper belongs to the radio's window, so it runs there and
	// answers with kMsgPageColourChosen.
	_Send(kMsgStartColourPick);
}

void
SettingsWindow::ToggleLook()
{
	BMessage out(kMsgSettingsLook);
	out.AddBool("borderless", !fBorderless);
	fTarget.SendMessage(&out);
}

void
SettingsWindow::SelectTab(int32 tab)
{
	if (tab < 0 || tab > 1 || tab == fTab)
		return;

	fTab = tab;
	_Refresh();
}

void
SettingsWindow::_Send(int32 what)
{
	BMessage out(what);
	fTarget.SendMessage(&out);
}

void
SettingsWindow::_Refresh()
{
	if (fView == NULL)
		return;

	// Messages arrive on the window's own thread, which does not hold the lock.
	Lock();
	fView->Invalidate();
	Unlock();
}
