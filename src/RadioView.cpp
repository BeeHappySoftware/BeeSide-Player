#include "RadioView.h"
#include "HertzDance.h"
#include "HertzRest.h"
#include <cmath>

#include "Canvas.h"
#include "Player.h"
#include "RadioBrowser.h"
#include "RadioWindow.h"
#include "Settings.h"
#include "SettingsWindow.h"
#include "Theme.h"

#include <Bitmap.h>
#include <Button.h>
#include <Font.h>
#include <MenuItem.h>
#include <Message.h>
#include <MessageRunner.h>
#include <Messenger.h>
#include <PopUpMenu.h>
#include <Region.h>
#include <Screen.h>
#include <TextControl.h>
#include <Window.h>

#include <math.h>
#include <FindDirectory.h>
#include <Path.h>
#include <Entry.h>
#include <set>
#include <cctype>
#include <unistd.h>
#include <sys/stat.h>
#include <dirent.h>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <chrono>
#include <ctime>
#include <stdexcept>
#include <stdio.h>
#include <string.h>

namespace {

enum {
	kHitNone = 0,
	kHitPlay,
	kHitPower,
	kHitPrevious,
	kHitNext,
	kHitKnob,
	kHitProgress,
	kHitGrip,
	kHitNavigation,
	kHitNavigationUp,
	kHitNavigationDown,
	kHitNavigationBack,
	kHitPanelRow,
	kHitPanelOpen,
	kHitPanelSearch,
	kHitPanelStream,
	
	kHitDrag
};

enum {
	kDragNone = 0,
	kDragWindow,
	kDragProgress,
	kDragKnob,
	kDragResize
};

inline BRect
ToBRect(const Rect& rect)
{
	return BRect(rect.left, rect.top, rect.right, rect.bottom);
}

inline BRect
ToPixels(const Rect& rect, float scale)
{
	return BRect(rect.left * scale, rect.top * scale, rect.right * scale,
		rect.bottom * scale);
}

inline rgb_color
ToColor(const Color& color)
{
	rgb_color result;
	result.red = (uint8)(color.r * 255.0f + 0.5f);
	result.green = (uint8)(color.g * 255.0f + 0.5f);
	result.blue = (uint8)(color.b * 255.0f + 0.5f);
	result.alpha = (uint8)(color.a * 255.0f + 0.5f);
	return result;
}

BString
FormatClock(double seconds)
{
	if (seconds < 0 || !isfinite(seconds))
		seconds = 0;
	const int total = (int)floor(seconds + 0.5);
	BString result;
	result.SetToFormat("%d:%02d", total / 60, total % 60);
	return result;
}

const float kPanelRowTop = 142.0f;
const float kPanelRowHeight = 36.0f;
const int32 kPanelVisibleRows = 7;
const float kPanelDivider = 134.0f;
// The compartment's contents are measured from this edge rather than from the
// grille, so the grille can grow without dragging the text out of place.
const float kPanelRight = 494.0f;
// Both lists start their text here: the playlist leaves the space to the left
// for its track numbers, and the station list keeps the same margin so the two
// tabs line their titles up.
const float kPanelTextLeft = 96.0f;
// Row text stops just short of the highlight's edge, matching the top rule
// and the tab line above it.
const float kPanelTextRight = kPanelRight - 8.0f;
// Track numbers are right-aligned against the column beside the titles, so a
// long list's three-digit index cannot run into the title on a small window.
const float kPanelNumberRight = kPanelTextLeft - 8.0f;
// A station row splits between the name and the genre. The genre keeps at
// least this share of the row, so a very long name cannot squeeze it away;
// otherwise each column takes only what the other does not need.
const float kPanelDetailShare = 0.4f;
// Gap kept between a station name and the genre that follows it.
const float kPanelDetailGap = 12.0f;

// Below this effective scale the compartment magnifies its own contents: rows
// grow to keep their pixel height readable and fewer of them are shown at once.
const float kPanelReadScale = 0.85f;
const float kPanelMaxZoom = 2.0f;
const float kPanelPillTop = 91.0f;
const float kPanelPillBottom = 127.0f;

// Shortens a string with an ellipsis until it fits, without splitting UTF-8.
// The ellipsis is measured as part of the line, so the result never spills past
// maxWidth. A mid-word cut is kept: backing up to the previous word would drop
// more text than it saves in reading.
BString
FitString(const BFont& font, const char* text, float maxWidth)
{
	BString result(text);
	if (maxWidth <= 0 || font.StringWidth(result.String()) <= maxWidth)
		return result;

	const char* const kEllipsis = "…";
	const float bodyWidth = maxWidth - font.StringWidth(kEllipsis);
	while (result.Length() > 0 && font.StringWidth(result.String()) > bodyWidth) {
		// Drop the last character, not its trailing bytes: a multi-byte
		// character is removed from its first byte.
		int32 length = result.Length() - 1;
		while (length > 0 && ((uint8)result.ByteAt(length) & 0xC0) == 0x80)
			length--;
		result.Truncate(length);
	}

	result.Append(kEllipsis);
	return result;
}

Rect
KeyDesignRect(int32 hit)
{
	switch (hit) {
		case kHitPlay:
			return Theme::kKeyPlay;
		case kHitPower:
			return Theme::kKeyPower;
		case kHitPrevious:
			return Theme::kKeyPrevious;
		case kHitNext:
			return Theme::kKeyNext;
		default:
			return Rect();
	}
}

// Pixel placement of the knob layer, rounded consistently so the baked bitmap
// and the point it is drawn at agree exactly.
struct KnobPlacement {
	int32 x;
	int32 y;
	int32 width;
	int32 height;
};

KnobPlacement
KnobPlacementFor(float scale)
{
	KnobPlacement placement;
	placement.x = (int32)floorf(Theme::kKnobHousing.left * scale + 0.5f);
	placement.y = (int32)floorf(Theme::kKnobHousing.top * scale + 0.5f);
	placement.width = (int32)ceilf(Theme::kKnobHousing.Width() * scale);
	placement.height = (int32)ceilf(Theme::kKnobHousing.Height() * scale);
	return placement;
}

} // namespace

RadioView::RadioView()
	:
	BView(BRect(0, 0, Theme::kWindowWidth - 1, Theme::kWindowHeight - 1), "radio",
		B_FOLLOW_ALL, B_WILL_DRAW | B_FRAME_EVENTS),
	fPlayer(NULL),
	fChassis(NULL),
	fKnob(NULL),
	fKnobVolume(-1.0f),
	fScale(1.0f),
	fPressed(kHitNone),
	fDragMode(kDragNone),
	fWindowDragStart(0, 0),
	fWindowAnchor(0, 0),
	fKnobDragStart(0, 0),
	fVolumeAtDrag(0.7f),
	fAnimator(NULL),
	fReveal(0.0f),
	fRevealTarget(0.0f),
	fGrilleHovered(false),
	fPlaylistOffset(0),
	fHoverIndex(-1),
	fHoverOption(-1),
	fRadio(NULL),
	fPanelTab(0),
	fNavigation(true),
	fNavigationOffset(0),
	fPalette(0),
	fPageColour{ 0, 0, 0, 255 },
	fPickWindow(NULL),
	fSearchWindow(),
	fSettingsWindow(NULL),
	fSettingsToken(0),
	fSettingsBorderless(false),
	fStationOffset(0),
	fLastRadioState(0),
	fLastPlaying(false),
	fLastHasTrack(false)
{
	// Everything outside the cabinet is transparent, so the desktop shows
	// through the rounded corners and around the feet.
	SetViewColor(B_TRANSPARENT_COLOR);
}

RadioView::~RadioView()
{
	SavePodcastProgress();
 fPodcastCancel=true;
 if(fPodcastJob.valid()) fPodcastJob.wait();
 delete fAnimator;
	delete fRadio;
	delete fPlayer;
	delete fChassis;
	delete fKnob;
 for(auto* sprite:fHertzSprites) delete sprite;
}

void
RadioView::AttachedToWindow()
{
	BView::AttachedToWindow();

	MakeFocus(true);

	if (fPlayer == NULL) {
		fPlayer = new Player();
		fPlayer->Init();
	}

	// Palette and level both have to be in place before the artwork is baked
	// below, and the level needs a player to be applied to.
	LoadSettings();

	const float width = Bounds().Width();
	fScale = width > 1.0f ? width / Theme::kWindowWidth : 1.0f;

	fKnobVolume = fPlayer->Volume();
	BuildArtwork();
	RebuildKnob();

	// Drives the grille reveal animation.
	fAnimator = new BMessageRunner(BMessenger(this), new BMessage(kMsgAnimate), 25000);

	// Station directory; its worker thread only starts on the first Fetch().
	fRadio = new RadioBrowser();
 LoadFavourites();
 MusicAction("Load music preferences");
}

void
RadioView::FrameResized(float, float)
{
    fLastResize = std::chrono::steady_clock::now();
	const float width = Bounds().Width();
	if (width > 1.0f)
		fScale = width / Theme::kWindowWidth;

	// A new scale can change how many rows the compartment shows, so the
	// scroll offsets have to stay inside the list again.
	ClampPanelOffsets();

	// The artwork is re-baked once the drag ends; meanwhile the existing
	// bitmaps are stretched, which keeps live resizing smooth.
	Invalidate();
}

// ---------------------------------------------------------------- artwork ---

void
RadioView::BuildArtwork()
{
	delete fChassis;
	fChassis = NULL;
	delete fKnob;
	fKnob = NULL;

	const BRect bounds = Bounds();
	fChassis = new BBitmap(bounds, B_RGBA32);
	if (fChassis->InitCheck() != B_OK) {
		delete fChassis;
		fChassis = NULL;
		return;
	}

	Canvas canvas((uint8_t*)fChassis->Bits(), (int)(bounds.Width() + 1.0f),
		(int)(bounds.Height() + 1.0f), fChassis->BytesPerRow(), fScale);

	// The page is baked in with the artwork rather than painted into the view.
	// An opaque fill drawn into a transparent view has to survive per-pixel
	// compositing, which is where it kept disappearing; inside the bitmap the
	// colour is just pixels.
	canvas.clear(Color(fPageColour.red / 255.0f, fPageColour.green / 255.0f,
		fPageColour.blue / 255.0f, 1.0f));
	RenderChassis(canvas);

	const KnobPlacement placement = KnobPlacementFor(fScale);
	fKnob = new BBitmap(
		BRect(0, 0, placement.width - 1, placement.height - 1), B_RGBA32);
	if (fKnob->InitCheck() != B_OK) {
		delete fKnob;
		fKnob = NULL;
	}
}

void
RadioView::RebuildKnob()
{
	KnobPlacement placement = KnobPlacementFor(fScale);

	// The knob samples the cabinet behind it, so make sure that bitmap is
	// present and large enough for the current window size before reading it.
	if (fKnob == NULL || fChassis == NULL
		|| fChassis->Bounds().Width() + 1.0f < placement.x + placement.width
		|| fChassis->Bounds().Height() + 1.0f < placement.y + placement.height) {
		BuildArtwork();
		if (fKnob == NULL)
			return;
		placement = KnobPlacementFor(fScale);
	}

	// The knob layer is opaque: start from the cabinet pixels behind it so the
	// rounded corners of the housing blend into the sage body without fringes.
	if (fChassis != NULL) {
		const uint8* source = (const uint8*)fChassis->Bits();
		uint8* target = (uint8*)fKnob->Bits();
		for (int32 y = 0; y < placement.height; y++) {
			memcpy(target + y * fKnob->BytesPerRow(),
				source + (y + placement.y) * fChassis->BytesPerRow() + placement.x * 4,
				(size_t)placement.width * 4);
		}
	}

	Canvas canvas((uint8_t*)fKnob->Bits(), placement.width, placement.height,
		fKnob->BytesPerRow(), fScale);
	RenderKnob(canvas, fKnobVolume);
}

// ------------------------------------------------------------------ drawing ---

void
RadioView::Draw(BRect)
{
	DrawChassisLayer();
	DrawLogo();
	DrawPanel();
	DrawKnobLayer();
	DrawDisplay();
	DrawKeyGlyphs();
	DrawPressedKey();
	DrawGrip();
	DrawHertz();
}

void
RadioView::DrawChassisLayer()
{
	// The page colour, when there is one, is part of the baked artwork (see
	// BuildArtwork): the bitmap is what gets painted, so nothing here can be
	// composited away.
	if (fChassis == NULL)
		return;

	// Blend the artwork's own alpha over the desktop instead of copying it
	// through, which would paint the transparent page as a solid block.
	SetDrawingMode(B_OP_ALPHA);
	SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	DrawBitmap(fChassis, Bounds());
	SetDrawingMode(B_OP_COPY);
}

void
RadioView::DrawLogo()
{
	const float scale = fScale;

	BFont font(*be_plain_font);
	const char* families[] = { "DejaVu Serif", "Noto Serif", "Liberation Serif",
		"serif" };
	bool haveSerif = false;
	for (size_t i = 0; i < sizeof(families) / sizeof(families[0]); i++) {
		font = *be_plain_font;
		if (font.SetFamilyAndFace(families[i], B_ITALIC_FACE) == B_OK) {
			haveSerif = true;
			break;
		}
	}
	if (!haveSerif) {
		font = *be_plain_font;
		font.SetFace(B_ITALIC_FACE);
	}
	font.SetSize(39.0f * scale);
	SetFont(&font);

	const char* name = "Bee Side Player";
	const float maxBrandWidth = (Theme::kCabinetStyle == 2 ? 275.0f : 420.0f) * scale;
	const float brandWidth = font.StringWidth(name);
	if (brandWidth > maxBrandWidth) {
		font.SetSize(39.0f * scale * maxBrandWidth / brandWidth);
		SetFont(&font);
	}
	const BPoint at((Theme::kCabinetStyle==2?125.0f:64.0f) * scale, (Theme::kCabinetStyle==2?286.0f:366.0f) * scale);

	SetDrawingMode(B_OP_ALPHA);
	SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);

	// Engraved look: a soft dark underlay, then the warm metal face.
	SetHighColor(18, 32, 28, 120);
	DrawString(name, at + BPoint(1.6f * scale, 1.6f * scale));
	SetHighColor(245, 233, 205, 255);
	DrawString(name, at);

	SetDrawingMode(B_OP_COPY);
}

void
RadioView::DrawKnobLayer()
{
	if (fKnob == NULL)
		return;

	const KnobPlacement placement = KnobPlacementFor(fScale);
	DrawBitmap(fKnob, BRect(placement.x, placement.y,
		placement.x + placement.width - 1, placement.y + placement.height - 1));
}

void
RadioView::DrawDisplay()
{
	SetDrawingMode(B_OP_COPY);

	const float scale = fScale;
	const BRect display = ToPixels(Theme::kDisplay, scale);
	const float pad = Theme::kLcdPad * scale;
	const float left = display.left + pad;
	const float right = display.right - pad;

	Player* player = fPlayer;
	const bool hasTrack = player != NULL && player->HasTrack();

	const bool stream = player != NULL && player->IsStream();

	BString clock("--:--");
	BString total;
	BString counter("NO TRACK");
	BString title("DROP AUDIO FILES HERE");

	if (player != NULL && player->Count() > 0) {
		if (stream)
			counter.SetTo("LIVE RADIO");
		else if (player->IsPodcast())
			counter.SetTo("PODCAST");
		else
			counter.SetToFormat("TRACK %d / %d", player->Index() + 1,
				player->Count());
		if (hasTrack) {
			clock = FormatClock(player->Position());
			total = stream && player->Duration() <= 0.0
				? BString("LIVE") : FormatClock(player->Duration());
			title = player->Title();
		}
		// A failure outranks the track name: a stream that opened and then
		// died must not keep displaying a live title.
		const BString status = player->Status();
		if (status.Length() > 0)
			title = status;
	}

	// The clock stays proportional, but the labels hold a readable pixel floor
	// and the title line is dropped when the display is too narrow for it:
	// three big facts beat four unreadable ones.
	if(fSleepUntil!=std::chrono::steady_clock::time_point{}) {auto mins=std::chrono::duration_cast<std::chrono::minutes>(fSleepUntil-std::chrono::steady_clock::now()).count()+1; counter.SetToFormat("SLEEP %d MIN",int(std::max(0LL,(long long)mins)));}
	const bool showTitle = display.Width() >= 150.0f;

	BFont small(*be_plain_font);
	const float smallSize = 10.5f * scale;
	small.SetSize(smallSize < 9.0f ? 9.0f : smallSize);
	SetFont(&small);
	SetHighColor(ToColor(Theme::kLcdDim));
	DrawString(counter.String(), BPoint(left, 64.0f * scale));
	const float totalWidth = small.StringWidth(total.String());
	DrawString(total.String(), BPoint(right - totalWidth, 64.0f * scale));

	BFont big(*be_plain_font);
	big.SetSize(35.0f * scale);
	SetFont(&big);
	SetHighColor(hasTrack ? ToColor(Theme::kLcdText) : ToColor(Theme::kLcdDim));
	const float clockWidth = big.StringWidth(clock.String());
	DrawString(clock.String(), BPoint(right - clockWidth, 111.0f * scale));

	if (showTitle) {
		BFont titleFont(*be_plain_font);
		const float titleSize = 18.0f * scale;
		titleFont.SetSize(titleSize < 9.0f ? 9.0f : titleSize);
		SetFont(&titleFont);
		SetHighColor(ToColor(Color(0.74f, 0.87f, 0.81f, 1.0f)));
		BString first(title);
        BString second;
        if (titleFont.StringWidth(first.String()) > right - left) {
            int32 cut = first.Length();
            while (cut > 0 && titleFont.StringWidth(first.String()) > right - left) {
                --cut;
                while (cut > 0 && ((uint8)title.ByteAt(cut) & 0xC0) == 0x80) --cut;
                first.Truncate(cut);
            }
            int32 word = cut;
            while (word > 0 && title.ByteAt(word) != ' ') --word;
            if (word > cut / 2) cut = word;
            first = title;
            first.Truncate(cut);
            while (cut < title.Length() && title.ByteAt(cut) == ' ') ++cut;
            second.SetTo(title.String() + cut);
        }
        DrawString(first.String(), BPoint(left, 143.0f * scale));
        if (second.Length() > 0) {
            const BString fitted = FitString(titleFont, second.String(), right - left);
            DrawString(fitted.String(), BPoint(left, 166.0f * scale));
        }
	}

	// progress rail
	const BRect bar = ToPixels(Theme::kProgress, scale);
	SetDrawingMode(B_OP_ALPHA);
	SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
	SetHighColor(255, 255, 255, 28);
	FillRoundRect(bar, 2.5f * scale, 2.5f * scale);

	if (hasTrack && player->Duration() > 0.0) {
		float ratio = (float)(player->Position() / player->Duration());
		if (ratio < 0.0f)
			ratio = 0.0f;
		if (ratio > 1.0f)
			ratio = 1.0f;
		if (ratio > 0.002f) {
			SetHighColor(ToColor(Theme::kAccent));
			FillRoundRect(BRect(bar.left, bar.top, bar.left + bar.Width() * ratio,
				bar.bottom), 2.5f * scale, 2.5f * scale);
		}
	}

	SetDrawingMode(B_OP_COPY);
}

void
RadioView::DrawPressedKey()
{
	if (fPressed == kHitNone || fPressed == kHitKnob || fPressed == kHitGrip)
		return;

	const Rect design = KeyDesignRect(fPressed);
	if (design.Width() <= 0.0f || design.Height() <= 0.0f)
		return;

	const BRect scaled = ToPixels(design, fScale);

	SetDrawingMode(B_OP_ALPHA);
	SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
	SetHighColor(60, 48, 26, 30);
	FillRoundRect(scaled, Theme::kKeyRadius * fScale, Theme::kKeyRadius * fScale);
	SetDrawingMode(B_OP_COPY);
}

void
RadioView::DrawGrip()
{
	const float scale = fScale;

	SetDrawingMode(B_OP_ALPHA);
	SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
	SetHighColor(ToColor(Theme::kGripInk));
	SetPenSize(1.6f * scale);

	// Three ribs in the window's bottom-right corner, on the page and clear of
	// the cabinet, so the resize affordance never covers a control. They stop
	// short of the very corner so they stay clear of the window edge.
	for (int i = 0; i < 3; i++) {
		const float offset = 6.0f * (float)i;
		StrokeLine(BPoint((770.0f + offset) * scale, 464.0f * scale),
			BPoint((784.0f + offset) * scale, 450.0f * scale));
	}

	SetDrawingMode(B_OP_COPY);
}

// -------------------------------------------------------------- interaction ---

Point
RadioView::ToDesign(BPoint where) const
{
	const float scale = fScale > 0.01f ? fScale : 1.0f;
	return Point(where.x / scale, where.y / scale);
}

int32
RadioView::HitTest(BPoint where) const
{
	const Point design = ToDesign(where);

	// The grip and the cabinet both move and resize this radio's own window.
	if (Theme::kGrip.Contains(design))
		return kHitGrip;

	// The compartment is only interactive once it is essentially open; the
	// empty parts of it still move the window.
	if (fReveal > 0.85f && Theme::kGrille.Contains(design)) {
		if (fNavigation) {
            if (NavigationAt(design) >= 0) return kHitNavigation;
            if (Rect(50, 354, 260, 400).Contains(design)) return kHitNavigationUp;
            if (Rect(280, 354, 490, 400).Contains(design)) return kHitNavigationDown;
            return kHitNone;
        }
        if (Rect(48, 50, 145, 90).Contains(design)) return kHitNavigationBack;
		if (PanelRowAt(design) >= 0)
			return kHitPanelRow;
		// Section-specific actions.
		const int32 option = PanelOptionAt(design);
		if (option == 0)
			return kHitPanelOpen;
		if (option == 1)
			return kHitPanelSearch;
		if (option == 2)
			return kHitPanelStream;
	}
	if (Theme::kKeyPower.Contains(design))
		return kHitPower;
	if (Theme::kKeyPlay.Contains(design))
		return kHitPlay;
	if (Theme::kKeyPrevious.Contains(design))
		return kHitPrevious;
	if (Theme::kKeyNext.Contains(design))
		return kHitNext;
	if (Theme::kKnobHousing.Contains(design))
		return kHitKnob;

	Rect strip = Theme::kProgress;
	strip.top -= 14.0f;
	strip.bottom += 10.0f;
	if (strip.Contains(design))
		return kHitProgress;

	if (Theme::kBody.Contains(design))
		return kHitDrag;

	return kHitNone;
}

float
RadioView::RatioAt(BPoint where) const
{
	const Point design = ToDesign(where);
	const BRect bar = ToBRect(Theme::kProgress);
	if (bar.Width() <= 0)
		return 0.0f;
	float ratio = (design.x - bar.left) / bar.Width();
	if (ratio < 0.0f)
		ratio = 0.0f;
	if (ratio > 1.0f)
		ratio = 1.0f;
	return ratio;
}

void
RadioView::MouseDown(BPoint where)
{
	MakeFocus(true);

	int32 buttons = 0;
	int32 clicks = 1;
	if (Window()->CurrentMessage() != NULL) {
		Window()->CurrentMessage()->FindInt32("buttons", &buttons);
		Window()->CurrentMessage()->FindInt32("clicks", &clicks);
	}
    const auto lastEpisode = fLastClickedEpisode;
    const int32 lastPage = fLastClickedPodcastPage;
    fLastClickedEpisode.clear();
    fLastClickedPodcastPage = -1;

	if ((buttons & B_SECONDARY_MOUSE_BUTTON) != 0) {
		ShowMenu(where);
		return;
	}

	if(fHertzVisible && fReveal<=0.01f && HertzHit(ToDesign(where))){
        if(clicks==2){fHertzVisible=false; fHertzSettled=false; fHertzLastMinute=std::time(nullptr)/60; Invalidate(ToPixels(Theme::kHertzArea,fScale));}
        return;
    }
    const int32 hit = HitTest(where);
	switch (hit) {
		case kHitPower:
		case kHitPlay:
		case kHitPrevious:
		case kHitNext:
		{
			fPressed = hit;
			Invalidate(ToPixels(KeyDesignRect(hit), fScale));
			break;
		}

		case kHitProgress:
			fDragMode = kDragProgress;
			SetMouseEventMask(B_POINTER_EVENTS);
			if (fPlayer != NULL && fPlayer->Duration() > 0.0) {
                fPodcastCompleted=false;
				fPlayer->Seek(fPlayer->Duration() * RatioAt(where));
            }
			break;

		case kHitKnob:
			fDragMode = kDragKnob;
			fKnobDragStart = ToDesign(where);
			fVolumeAtDrag = fPlayer != NULL ? fPlayer->Volume() : 0.7f;
			SetMouseEventMask(B_POINTER_EVENTS);
			break;

		case kHitGrip:
			fDragMode = kDragResize;
			SetMouseEventMask(B_POINTER_EVENTS);
			break;

		case kHitNavigation:
        {
            const int32 index = NavigationAt(ToDesign(where));
            if (index == 0 || index == 1) {
                fNavigation = false;
                fFavouritesView=false; fStationOffset=0;
                SelectTab(index == 0 ? 1 : 0);
                Invalidate(ToPixels(Theme::kGrille, fScale));
            } else if (index == 2) { fNavigation=false; SelectTab(2); PodcastPage(0); }
            else if (index == 3) {fNavigation=false; fFavouritesView=true; fPanelTab=1; fStationOffset=0; fHoverIndex=-1; Invalidate();}
            else if (index == 4) {fNavigation=false; fPanelTab=3; fHoverIndex=-1; Invalidate();}
 else if(index==5) OpenSettings(1);
            break;
        }
        case kHitNavigationUp: ScrollNavigation(-1); break;
        case kHitNavigationDown: ScrollNavigation(1); break;
        case kHitNavigationBack:
            if(fPanelTab==2 && fPodcastJob.valid()){fPodcastStatus="Cancel or wait for transfer";Invalidate();break;}
            if(fPanelTab==2 && fPodcastPage!=0){ if(fPodcastPage==5 || fPodcastPage==6){fPodcastPage=fPodcastReturn;fPodcastSelection=fPodcastDetailIndex;fPodcastOffset=std::max(int32(0),fPodcastSelection-PanelVisibleRows()+1);fPodcastStatus.clear();Invalidate();}else PodcastPage(fPodcastPage==3?1:0); break; }
            fNavigation = true;
            fHoverIndex = -1;
            fHoverOption = -1;
            Invalidate(ToPixels(Theme::kGrille, fScale));
            break;
		case kHitPanelRow:
		{
			const int32 index = PanelRowAt(ToDesign(where));
			if (index < 0)
				break;

			if(fPanelTab==3){
 if(index==0)UsePalette((fPalette+1)%Theme::kPaletteCount);
 else if(index==1)static_cast<RadioWindow*>(Window())->ToggleWindowStyle();
 else if(index==2){Theme::kCabinetStyle=(Theme::kCabinetStyle+1)%Theme::kCabinetCount;UsePalette(fPalette);}
 else if(index==3)UpdateHertzMode((fHertzMode+1)%3);
 else if(index==4)OpenSettings();
 Invalidate();
 } else if (fPanelTab == 2) {
                if (PodcastEpisodePage() && size_t(index) < fPodcastEpisodes.size()) {
                    const auto& episode = fPodcastEpisodes[index];
                    if (clicks == 2 && lastPage == fPodcastPage && lastEpisode == episode.url) {
                        fPodcastSelection = index;
                        // A second click must never invoke the Cancel action.
                        if (fPodcastJob.valid()) {
                            if(fPodcastJobKind==0 && episode.url!=fDownloadingUrl && access(Podcasts::AudioPath(fPodcastRoot,episode).c_str(),R_OK)!=0 && std::none_of(fDownloadQueue.begin(),fDownloadQueue.end(),[&](const auto& e){return e.url==episode.url;}) && fDownloadQueue.size()<50) {fDownloadQueue.push_back(episode);fPodcastStatus="Queued";}else fPodcastStatus="Wait for current transfer";
                            Invalidate();
                        } else {
                            const auto path = Podcasts::AudioPath(fPodcastRoot, episode);
                            PodcastAction(access(path.c_str(), R_OK) == 0 ? 2 : 1);
                        }
                    } else if (clicks <= 1) {
                        fLastClickedEpisode = episode.url;
                        fLastClickedPodcastPage = fPodcastPage;
                        PodcastSelect(index);
                    }
                } else if (clicks <= 1) PodcastSelect(index);
            } else if (fPanelTab == 1 && fRadio != NULL) {
                const auto station = StationAt(index);
                // Radio already tunes on a single click; avoid reconnecting on double-click.
                if (clicks <= 1 || station.url != fTunedStation.url)
                    TuneStation(station, fFavouritesView);
			} else {
				if(fPlayer->IsPodcast()) { fPlayer->Seek(0); fPlayer->Play(); fPodcastCompleted=false; SavePodcastProgress(); } else fPlayer->PlayAt(index);
			}
			break;
		}

		case kHitPanelOpen:
            if(fPanelTab==2){PodcastManage();break;}
            if(fPanelTab==1){ToggleFavourite();break;}
			Window()->PostMessage(kMsgOpenPanel);
			break;

		case kHitPanelSearch:
            if(fPanelTab==2) { PodcastAction(1); break; }
			OpenSearch();
			break;


		case kHitPanelStream:
            if(fPanelTab==2) { PodcastAction(2); break; }
			Window()->PostMessage(kMsgOpenStream);
			break;

		case kHitDrag:
			fDragMode = kDragWindow;
			fWindowDragStart = ConvertToScreen(where);
			fWindowAnchor = Window()->Frame().LeftTop();
			SetMouseEventMask(B_POINTER_EVENTS);
			break;

		default:
			break;
	}
}

void
RadioView::MouseMoved(BPoint where, uint32, const BMessage*)
{
	if (fDragMode == kDragNone) {
		UpdateHover(where);
		return;
	}

	switch (fDragMode) {
		case kDragWindow:
		{
			const BPoint screen = ConvertToScreen(where);
			Window()->MoveTo(fWindowAnchor + (screen - fWindowDragStart));
			break;
		}

		case kDragKnob:
		{
			const Point design = ToDesign(where);
			const float delta = (fKnobDragStart.y - design.y) / 130.0f;
			SetVolume(fVolumeAtDrag + delta);
			break;
		}

		case kDragProgress:
			if (fPlayer != NULL && fPlayer->Duration() > 0.0) {
                fPodcastCompleted=false;
				fPlayer->Seek(fPlayer->Duration() * RatioAt(where));
            }
			break;

		case kDragResize:
		{
			const BPoint screen = ConvertToScreen(where);
			float width = screen.x - Window()->Frame().left;
			const float minWidth = Theme::kWindowWidth * Theme::kMinScale;
			const float maxWidth = Theme::kWindowWidth * Theme::kMaxScale;
			if (width < minWidth)
				width = minWidth;
			if (width > maxWidth)
				width = maxWidth;

			// Keep the cabinet's proportions: the design scale is uniform.
			const float height = width * Theme::kWindowHeight / Theme::kWindowWidth;
			Window()->ResizeTo(floorf(width + 0.5f), floorf(height + 0.5f));
			break;
		}

		default:
			break;
	}
}

void
RadioView::MouseUp(BPoint where)
{
	if (fPressed != kHitNone) {
		const int32 hit = fPressed;
		fPressed = kHitNone;
		const Rect design = KeyDesignRect(hit);
		Invalidate(ToPixels(design, fScale));
		if (design.Contains(ToDesign(where)))
			Activate(hit);
	}

	const int32 mode = fDragMode;
	fDragMode = kDragNone;

	if (mode == kDragResize) {
        fLastResize = {};
		// Re-render the cabinet crisply at the final size.
		BuildArtwork();
		RebuildKnob();
		Invalidate();
	}

	// The level changes continuously while dragging, so it is stored once the
	// hand comes off, not on every step. The window frame is written by the
	// application's quit hook instead; there is only one path for it.
	if (mode == kDragKnob)
		SaveSettings();

	BView::MouseUp(where);
}

void
RadioView::Activate(int32 hit)
{
	if (hit == kHitPower) {
		Window()->PostMessage(kMsgQuitApp);
		return;
	}
	if (fPlayer == NULL)
		return;

	switch (hit) {
		case kHitPlay:
			if(fPlayer->IsPodcast() && fPodcastCompleted){fPlayer->Seek(0);fPodcastCompleted=false;}
			fPlayer->Toggle();
			SavePodcastProgress();
			break;

		case kHitPrevious:
			StepTrack(-1);
			break;

		case kHitNext:
			StepTrack(1);
			break;

		default:
			return;
	}

	Invalidate(ToPixels(Theme::kDisplay, fScale));
}

// Next/previous works on whatever is playing: the file queue, or — for a
// stream, which has no queue — the directory list the RADIO page shows.
void
RadioView::StepTrack(int32 direction)
{
	if (fPlayer == NULL || direction == 0)
		return;

	if (fPlayer->IsPodcast()) {
        if (!fPlayer->HasTrack()) return;
        const double position=fPlayer->Position(), duration=fPlayer->Duration();
        const double target=Podcasts::SkipPosition(position,duration,direction);
        if (target==position) return;
        // Seeking should preserve paused/playing state. At the end, stop and
        // record completion rather than repeatedly seeking past the decoder.
        fPlayer->Seek(target);
        fPodcastCompleted=duration>0 && target>=duration;
        if(fPodcastCompleted) fPlayer->Pause();
        SavePodcastProgress();
        Invalidate(ToPixels(Theme::kDisplay,fScale));
        return;
    }
	if (!fPlayer->IsStream()) {
		if (direction > 0)
			fPlayer->Next();
		else
			fPlayer->Previous();
		return;
	}

	if (fRadio == NULL)
		return;

 const bool saved=fTunedFromFavourites;
 const int32 count=saved ? (int32)fFavourites.size() : fRadio->Count();
 if(count<=0)return;
 int32 index=-1;
 for(int32 i=0;i<count;++i){auto station=saved?fFavourites[i]:fRadio->At(i);if(station.url==fTunedStation.url){index=i;break;}}
 index=index<0?(direction>0?0:count-1):(index+direction+count)%count;
 TuneStation(saved?fFavourites[index]:fRadio->At(index),saved);
}

void
RadioView::SetVolume(float volume)
{
	if (volume < 0.0f)
		volume = 0.0f;
	if (volume > 1.0f)
		volume = 1.0f;

	if (fPlayer != NULL)
		fPlayer->SetVolume(volume);

	if (fabsf(volume - fKnobVolume) > 0.002f) {
		fKnobVolume = volume;
		RebuildKnob();
		Invalidate(ToPixels(Theme::kKnobHousing, fScale));
	}
}

void
RadioView::Tick()
{
    // Native decorator resizing has no view MouseUp; refresh the artwork once
    // the size settles, rather than permanently stretching the old bitmap.
    if (fLastResize != std::chrono::steady_clock::time_point{}
        && fDragMode != kDragResize
        && std::chrono::steady_clock::now() - fLastResize >= std::chrono::milliseconds(200)) {
        fLastResize = {};
        BuildArtwork();
        RebuildKnob();
        Invalidate();
    }
 PodcastPoll();
 const auto hertzNow=std::chrono::steady_clock::now();
 const std::time_t wall=std::time(nullptr);
 std::tm local{};
 if(fHertzMode!=2 && localtime_r(&wall,&local) && local.tm_min==30 && wall/60!=fHertzLastMinute){
  if((!fHertzVisible || fHertzSettled) && fReveal<0.01f && !fGrilleHovered){fHertzLastMinute=wall/60;ShowHertz();}
 }
 if(fHertzVisible && !fHertzSettled && hertzNow-fHertzStart>=std::chrono::seconds(6)){
  if(fHertzMode==1){fHertzSettled=true;fHertzRest=true;}else fHertzVisible=false;
  Invalidate(ToPixels(Theme::kHertzArea,fScale));
 }

 if(fSleepUntil!=std::chrono::steady_clock::time_point{}) Invalidate(ToPixels(Theme::kDisplay,fScale));
 if(fSleepUntil!=std::chrono::steady_clock::time_point{} && std::chrono::steady_clock::now()>=fSleepUntil){fSleepUntil={};if(fPlayer){fPlayer->Pause();SavePodcastProgress();}Invalidate();}
 if (fPlayer == NULL)
		return;

	fPlayer->PollTune();
	if(std::chrono::steady_clock::now()-fLastProgressSave>=std::chrono::seconds(5)) SavePodcastProgress();
	const bool hasTrack = fPlayer->HasTrack();
	const bool playing = fPlayer->IsPlaying();
	const BString time = hasTrack ? FormatClock(fPlayer->Position()) : BString("--:--");
	const BString title = fPlayer->Title();
	const BString status = fPlayer->Status();

	const bool podcast = fPlayer->IsPodcast();
    if (podcast != fLastPodcast) {
        fLastPodcast = podcast;
        Invalidate(ToPixels(Theme::kKeyPrevious, fScale));
        Invalidate(ToPixels(Theme::kKeyNext, fScale));
    }

	// The transport key carries the play state, so it repaints when that moves.
	if (playing != fLastPlaying)
		Invalidate(ToPixels(Theme::kKeyPlay, fScale));

	if (time != fLastTime || playing != fLastPlaying || hasTrack != fLastHasTrack
		|| fLastTitle != title || fLastStatus != status) {
		fLastTime = time;
		fLastPlaying = playing;
		fLastHasTrack = hasTrack;
		fLastTitle = title;
		fLastStatus = status;
		Invalidate(ToPixels(Theme::kDisplay, fScale));
	}

	// The directory list lands on its own thread; redraw when it does.
	if (fRadio != NULL) {
		const int32 state = fRadio->State();
		if (state != fLastRadioState) {
			fLastRadioState = state;
			if (fPanelTab == 1 && !fFavouritesView) {
				fStationOffset = 0;
				fHoverIndex = -1;
				Invalidate(ToPixels(Theme::kGrille, fScale));
			}
		}
	}
}

void
RadioView::ImportFiles(const std::vector<entry_ref>& files)
{
	if (fPlayer == NULL || files.empty())
		return;

	SavePodcastProgress(); fActivePodcast.clear(); fPodcastCompleted=false;
	fPlayer->Replace(files);
	fKnobVolume = fPlayer->Volume();
	fPlaylistOffset = 0;
	RebuildKnob();
	Invalidate();
}

void
RadioView::PlayUrl(const char* url)
{
	if (fPlayer == NULL || url == NULL)
		return;

	SavePodcastProgress(); fActivePodcast.clear(); fPodcastCompleted=false;
 fTunedStation=RadioBrowser::Station(); fTunedFromFavourites=false;
 if(Podcasts::IsHttp(url)){fTunedStation.url=url;fTunedStation.name=url;fTunedStation.detail="Custom stream";}
	fPlayer->PlayUrl(url);
	fPlaylistOffset = 0;
	Invalidate();
}

namespace {
bool MusicExtension(const std::string& path) {
 auto dot=path.find_last_of('.'); if(dot==std::string::npos) return false;
 auto ext=path.substr(dot); for(auto& c:ext)c=std::tolower((unsigned char)c);
 static const std::set<std::string> extensions={".mp3",".m4a",".aac",".ogg",".opus",".flac",".wav",".aiff",".aif",".wma"};
 return extensions.count(ext)!=0;
}
void ScanMusic(const std::string& path,std::vector<std::string>& paths,int depth) {
 if(depth>24 || paths.size()>=10000) return;
 struct stat info{}; if(lstat(path.c_str(),&info)!=0)return;
 if(S_ISREG(info.st_mode)){if(MusicExtension(path))paths.push_back(path);return;}
 if(!S_ISDIR(info.st_mode))return;
 auto* dir=opendir(path.c_str());if(!dir)return;
 std::vector<std::string> children;
 while(auto* entry=readdir(dir)){std::string name=entry->d_name;if(name.empty()||name[0]=='.')continue;children.push_back(path+"/"+name);}
 closedir(dir);std::sort(children.begin(),children.end());
 for(const auto& child:children){if(paths.size()>=10000)break;ScanMusic(child,paths,depth+1);}
}
std::string MusicPlaylistPath(){BPath path;if(find_directory(B_USER_SETTINGS_DIRECTORY,&path)!=B_OK||path.Append("Audioaddict")!=B_OK)return {};mkdir(path.Path(),0700);if(path.Append("music-playlist.m3u8")!=B_OK)return {};return path.Path();}
}
void
RadioView::ImportFromMessage(BMessage* message)
{
	int32 count = 0;
	type_code type = 0;
	if (message->GetInfo("refs", &type, &count) != B_OK || count <= 0)
		return;

	std::vector<entry_ref> files;
	for (int32 i = 0; i < count; i++) {
		entry_ref ref;
		if (message->FindRef("refs", i, &ref) == B_OK) {
            BEntry entry(&ref,true); BPath path; struct stat info{};
            if(entry.GetPath(&path)==B_OK && stat(path.Path(),&info)==0 && S_ISDIR(info.st_mode)) {
                std::vector<std::string> paths; ScanMusic(path.Path(),paths,0);
                for(const auto& item:paths){entry_ref audio;if(files.size()>=10000)break;if(get_ref_for_path(item.c_str(),&audio)==B_OK)files.push_back(audio);}
            } else files.push_back(ref);
        }
	}
	ImportFiles(files);
}

void
RadioView::ShowMenu(BPoint where)
{
	BPopUpMenu* menu = new BPopUpMenu("menu", false, false);

	BMenuItem* open = new BMenuItem("Open Audio Files…", new BMessage(kMsgOpenPanel));
	open->SetTarget(this);
	menu->AddItem(open);

	BMenuItem* stream = new BMenuItem("Tune In to a Stream…",
		new BMessage(kMsgOpenStream));
	stream->SetTarget(this);
	menu->AddItem(stream);
	BMenuItem* podcasts = new BMenuItem("Podcasts…", new BMessage(kMsgOpenPodcast));
	podcasts->SetTarget(this);
	menu->AddItem(podcasts);

    menu->AddSeparatorItem();
    for(auto option: {"Save music playlist", "Load music playlist", "Toggle music shuffle", "Cycle music repeat"}) {auto msg=new BMessage('msac');msg->AddString("action",option); BString label(option);if(std::string(option)=="Toggle music shuffle") label.SetTo(fShuffleMusic?"Music shuffle: ON":"Music shuffle: OFF");if(std::string(option)=="Cycle music repeat")label.SetTo(fRepeatMusic==2?"Music repeat: ONE":fRepeatMusic==1?"Music repeat: ALL":"Music repeat: OFF");auto item=new BMenuItem(label.String(),msg);item->SetTarget(this);menu->AddItem(item);}
    if(!fRecentStations.empty()){menu->AddSeparatorItem();for(size_t i=0;i<fRecentStations.size();++i){auto msg=new BMessage('rcnt');msg->AddInt32("index",i); BString label("Recent: ");label<<fRecentStations[i].name;auto item=new BMenuItem(label.String(),msg);item->SetTarget(this);menu->AddItem(item);}}
	menu->AddSeparatorItem();
 for(int minutes: {15,30,45,60,0}) { BString label; if(minutes)label.SetToFormat("Sleep timer: %d min",minutes);else label.SetTo("Cancel sleep timer"); auto msg=new BMessage('slpt');msg->AddInt32("minutes",minutes);auto item=new BMenuItem(label.String(),msg);item->SetTarget(this);menu->AddItem(item); }
 for(auto option: {"Refresh all podcasts", "Import OPML", "Export OPML", "Podcast storage"}) {auto msg=new BMessage('pcop');msg->AddString("action",option);auto item=new BMenuItem(option,msg);item->SetTarget(this);menu->AddItem(item);}
 menu->AddSeparatorItem();
 BMenuItem* quit = new BMenuItem("Quit", new BMessage(kMsgQuitApp), 'Q');
	quit->SetTarget(this);
	menu->AddItem(quit);

	menu->SetFont(be_plain_font);
	menu->Go(ConvertToScreen(where), true, true, true);
	delete menu;
}

void
RadioView::MessageReceived(BMessage* message)
{
	switch (message->what) {
 case 'msac': {const char* action=nullptr;if(message->FindString("action",&action)==B_OK)MusicAction(action);break;}
 case 'rcnt': {int32 i=-1;if(message->FindInt32("index",&i)==B_OK && i>=0 && i<(int32)fRecentStations.size()){auto station=fRecentStations[i];TuneStation(station,false);}break;}
 case 'slpt': {int32 minutes=0;if(message->FindInt32("minutes",&minutes)==B_OK){fSleepUntil=minutes>0?std::chrono::steady_clock::now()+std::chrono::minutes(minutes):std::chrono::steady_clock::time_point{};Invalidate();}break;}
 case 'pcop': {const char* action=nullptr;if(message->FindString("action",&action)==B_OK){if(fPodcastJob.valid()){fPodcastStatus="Wait for transfer";Invalidate();break;}PodcastPage(0);fNavigation=false;SelectTab(2);fRevealTarget=1; if(std::string(action)=="Refresh all podcasts")PodcastRefreshAll();else if(std::string(action)=="Podcast storage"){unsigned long long bytes=0;unsigned count=0;if(auto dir=opendir(fPodcastRoot.c_str())){while(auto entry=readdir(dir)){std::string name=entry->d_name;auto dot=name.find_last_of('.');if(dot==std::string::npos)continue;auto ext=name.substr(dot);if(ext!=".mp3"&&ext!=".m4a"&&ext!=".aac"&&ext!=".ogg"&&ext!=".flac"&&ext!=".wav")continue;struct stat info{};if(stat((fPodcastRoot+"/"+name).c_str(),&info)==0&&S_ISREG(info.st_mode)){bytes+=info.st_size;++count;}}closedir(dir);}fPodcastStatus=std::to_string(count)+" saved / "+std::to_string(bytes/1048576)+" MiB";Invalidate();}else PodcastOpml(std::string(action)=="Import OPML");}break;}
		case kMsgOpenPodcast:
		case kMsgOpenPanel:
		case kMsgOpenStream:
		case kMsgQuitApp:
			if (Window() != NULL)
				Window()->PostMessage(message);
			break;

		case kMsgAnimate:
			AnimateReveal();
            if(fHertzVisible && !fHertzSettled) Invalidate(ToPixels(Theme::kHertzArea,fScale));
			break;

		case kMsgSearchStations:
		{
			const char* query = NULL;
			if (message->FindString("query", &query) == B_OK)
				{ bool podcast=false, rss=false; message->FindBool("podcast", &podcast); message->FindBool("rss", &rss); if(podcast) PodcastQuery(query,rss); else SearchStations(query); }
			break;
		}

		case kMsgSearchClosed:
			// Messenger invalidates automatically when its target closes.
			break;

		case kMsgSetPalette:
		{
			int32 palette = 0;
			if (message->FindInt32("palette", &palette) == B_OK
				&& palette >= 0 && palette < Theme::kPaletteCount)
				UsePalette(palette);
			break;
		}

		case kMsgStartColourPick:
			StartColourPick();
			break;

		case kMsgSettingsLook:
		{
			bool borderless = false;
			if (message->FindBool("borderless", &borderless) != B_OK)
				break;

			fSettingsBorderless = borderless;
			SaveSettings();

			// A window's look is fixed when it is built, so it is replaced.
			if (fSettingsWindow != NULL) {
				fSettingsWindow->PostMessage(B_QUIT_REQUESTED);
				fSettingsWindow = NULL;
			}
			OpenSettings();
			break;
		}

		case kMsgSettingsClosed:
		{
			int32 token = 0;
			if (message->FindInt32("token", &token) == B_OK
				&& token == fSettingsToken)
				fSettingsWindow = NULL;
			break;
		}

		case B_MOUSE_WHEEL_CHANGED:
		{
			float delta = 0.0f;
			if (message->FindFloat("be:wheel_delta_y", &delta) == B_OK)
				if (fGrilleHovered) {
                    const int32 steps = delta > 0.0f ? 1 : (delta < 0.0f ? -1 : 0);
                    if (fNavigation) ScrollNavigation(steps);
                    else ScrollPlaylist(steps);
                }
			break;
		}

		case kMsgColourChosen:
		{
			int32 rgb = 0;
			if (message->FindInt32("rgb", &rgb) == B_OK) {
				fPageColour.red = (rgb >> 16) & 0xFF;
				fPageColour.green = (rgb >> 8) & 0xFF;
				fPageColour.blue = rgb & 0xFF;
				fPageColour.alpha = 255;
				BuildArtwork();
				RebuildKnob();
				Invalidate();
				SaveSettings();

				// Keep the settings window's swatch in step with the pick.
				if (fSettingsWindow != NULL) {
					BMessage update(kMsgPageColourChosen);
					update.AddInt32("rgb", rgb);
					fSettingsWindow->PostMessage(&update);
				}
			}
			break;
		}

		case B_REFS_RECEIVED:
		case B_SIMPLE_DATA:
			ImportFromMessage(message);
			break;

		default:
			BView::MessageReceived(message);
			break;
	}
}

void
RadioView::KeyDown(const char* bytes, int32 numBytes)
{
	if (fPlayer == NULL || numBytes < 1) {
		BView::KeyDown(bytes, numBytes);
		return;
	}

	switch (bytes[0]) {
		case 'h': case 'H': case 'j': case 'J': {
            const bool wasBoth=fHertzHDown && fHertzJDown;
            if(bytes[0]=='h' || bytes[0]=='H')fHertzHDown=true;else fHertzJDown=true;
            if(!wasBoth && fHertzHDown && fHertzJDown)ShowHertz();
            break;
        }
        case 's': case 'S': fNavigation=false;fPanelTab=3;fRevealTarget=1;Invalidate();break;
        case B_SPACE:
			if(fPlayer->IsPodcast() && fPodcastCompleted){fPlayer->Seek(0);fPodcastCompleted=false;}
			fPlayer->Toggle();
			SavePodcastProgress();
			break;

		case B_RIGHT_ARROW:
			SetVolume(fPlayer->Volume() + 0.05f);
			SaveSettings();
			break;

		case B_LEFT_ARROW:
			SetVolume(fPlayer->Volume() - 0.05f);
			SaveSettings();
			break;

		case 'n':
		case 'N':
			StepTrack(1);
			break;

		case 'p':
		case 'P':
			StepTrack(-1);
			break;

		default:
			BView::KeyDown(bytes, numBytes);
			return;
	}

	Invalidate(ToPixels(Theme::kDisplay, fScale));
}

void RadioView::KeyUp(const char* bytes, int32 numBytes){
 if(numBytes>0){if(bytes[0]=='h'||bytes[0]=='H')fHertzHDown=false;if(bytes[0]=='j'||bytes[0]=='J')fHertzJDown=false;}
 BView::KeyUp(bytes,numBytes);
}
void RadioView::WindowActivated(bool active){
 if(!active)fHertzHDown=fHertzJDown=false;
 BView::WindowActivated(active);
}

// ------------------------------------------------- compartment behind grille ---

Rect
RadioView::PanelPillRect(int32 option) const
{
    if(fPanelTab==1 || (fPanelTab==2 && (PodcastEpisodePage() || fPodcastPage==5 || fPodcastPage==6))) {
        float left=50+option*150; return Rect(left,kPanelPillTop,left+144,kPanelPillBottom);
    }
    if (option == 0)
        return Rect(50, kPanelPillTop, kPanelRight, kPanelPillBottom);
    if (option == 1)
        return Rect(50, kPanelPillTop, 270, kPanelPillBottom);
    return Rect(280, kPanelPillTop, kPanelRight, kPanelPillBottom);
}

int32
RadioView::PanelRowAt(const Point& design) const
{
	if (design.x < 44.0f || design.x > kPanelRight)
		return -1;

	// Rows are laid out in pixels, not design units, because their height has
	// a readable floor that does not follow the window scale.
	const float top = kPanelRowTop * fScale;
	const float bottom = (kPanelRowTop + kPanelRowHeight * (float)kPanelVisibleRows)
		* fScale;
	const float y = design.y * fScale;
	if (y < top || y >= bottom)
		return -1;

	if(fPanelTab==3){int32 r=int32((y-top)/(50.f*fScale));return r>=0&&r<5?r:-1;}
 const int32 row = (int32)((y - top) / PanelRowHeight());
	if (row < 0 || row >= PanelVisibleRows())
		return -1;

	if(fPanelTab==2) return fPodcastOffset+row<PodcastCount()?fPodcastOffset+row:-1;
	if (fPanelTab == 1) {
		const int32 count = StationCount();
		const int32 station = fStationOffset + row;
		return station < count ? station : -1;
	}

	if (fPlayer == NULL)
		return -1;
	const int32 index = fPlaylistOffset + row;
	return index < fPlayer->Count() ? index : -1;
}

// The compartment magnifies itself when the window gets too small for its text
// to read: the rows band then holds fewer, larger rows instead of shrinking
// every glyph down to a few pixels.
float
RadioView::PanelZoom() const
{
	if (fScale <= 0.0f || fScale >= kPanelReadScale)
		return 1.0f;

	const float zoom = kPanelReadScale / fScale;
	return zoom > kPanelMaxZoom ? kPanelMaxZoom : zoom;
}

float
RadioView::PanelRowHeight() const
{
	return kPanelRowHeight * fScale * PanelZoom();
}

int32
RadioView::PanelVisibleRows() const
{
	const int32 rows = (int32)((float)kPanelVisibleRows / PanelZoom());
	return rows < 1 ? 1 : rows;
}

void
RadioView::ClampPanelOffsets()
{
	const int32 visible = PanelVisibleRows();
 fPodcastOffset=std::min(fPodcastOffset,std::max(int32(0),PodcastCount()-visible));

	const int32 tracks = fPlayer != NULL ? fPlayer->Count() : 0;
	if (fPlaylistOffset > tracks - visible)
		fPlaylistOffset = tracks > visible ? tracks - visible : 0;

	const int32 stations = StationCount();
	if (fStationOffset > stations - visible)
		fStationOffset = stations > visible ? stations - visible : 0;
}

void
RadioView::SelectTab(int32 tab)
{
	if (tab == fPanelTab) {
		// Clicking RADIO again refreshes the list.
		if (tab == 1 && fRadio != NULL
			&& fRadio->State() != RadioBrowser::kLoading) {
			fRadio->Fetch();
		}
		return;
	}

	fPanelTab = tab;
	fHoverIndex = -1;

	if (tab == 1 && fRadio != NULL
		&& fRadio->State() == RadioBrowser::kIdle)
		fRadio->Fetch();

	Invalidate(ToPixels(Theme::kGrille, fScale));
}

int32
RadioView::PanelOptionAt(const Point& design) const
{
 if(fPanelTab==3)return -1;
	for (int32 i = (fPanelTab == 1 || (fPanelTab == 2 && (PodcastEpisodePage() || fPodcastPage==5 || fPodcastPage==6))) ? 0 : fPanelTab != 0 ? 1 : 0; i < (fPanelTab != 0 ? 3 : 1); i++) {
		if (PanelPillRect(i).Contains(design))
			return i;
	}
	return -1;
}

void
RadioView::UpdateHover(BPoint where)
{
	const Point design = ToDesign(where);
	const bool inside = Bounds().Contains(where);
	const bool overGrille = inside && Theme::kGrille.Contains(design) && !(fHertzVisible && fReveal<=0.01f && HertzHit(design));

	if (overGrille != fGrilleHovered) {
		fGrilleHovered = overGrille;
		fRevealTarget = overGrille ? 1.0f : 0.0f;
	}

	int32 hoverIndex = -1;
	int32 hoverOption = -1;
	if (fReveal > 0.85f && overGrille) {
		hoverIndex = fNavigation ? NavigationAt(design) : PanelRowAt(design);
		hoverOption = fNavigation ? -1 : PanelOptionAt(design);
	}

	if (hoverIndex != fHoverIndex || hoverOption != fHoverOption) {
		fHoverIndex = hoverIndex;
		fHoverOption = hoverOption;
		Invalidate(ToPixels(Theme::kGrille, fScale));
	}
}

void
RadioView::AnimateReveal()
{
	if (fReveal == fRevealTarget)
		return;

	const float step = 0.18f;
	if (fReveal < fRevealTarget) {
		fReveal += step;
		if (fReveal > fRevealTarget)
			fReveal = fRevealTarget;
	} else {
		fReveal -= step;
		if (fReveal < fRevealTarget)
			fReveal = fRevealTarget;
	}

	if (fReveal <= 0.001f) {
		fHoverIndex = -1;
		fHoverOption = -1;
	}

	Invalidate(ToPixels(Theme::kGrille, fScale));
 if(fHertzVisible)Invalidate(ToPixels(Theme::kHertzArea,fScale));
}

void
RadioView::ScrollPlaylist(int32 steps)
{
	if (fReveal < 0.5f)
		return;

	if(fPanelTab==3)return;
 if(fPanelTab==2){fPodcastOffset=std::max(int32(0),std::min(fPodcastOffset+steps,PodcastCount()-PanelVisibleRows())); Invalidate(ToPixels(Theme::kGrille,fScale));return;}
 const bool stations = fPanelTab == 1;
	if (!stations && fPlayer == NULL)
		return;

	const int32 total = stations
		? (StationCount()) : fPlayer->Count();
	const int32 visible = PanelVisibleRows();
	const int32 maxOffset = total > visible ? total - visible : 0;

	const int32 current = stations ? fStationOffset : fPlaylistOffset;
	int32 offset = current + steps;
	if (offset < 0)
		offset = 0;
	if (offset > maxOffset)
		offset = maxOffset;

	if (offset == current)
		return;

	if (stations)
		fStationOffset = offset;
	else
		fPlaylistOffset = offset;

	Invalidate(ToPixels(Theme::kGrille, fScale));
}

Rect
RadioView::NavigationRect(int32 row) const
{
    const float top = 82.0f + row * 91.0f;
    return Rect(50, top, 486, top + 84);
}

int32
RadioView::NavigationAt(const Point& design) const
{
    for (int32 row = 0; row < 3; ++row)
        if (NavigationRect(row).Contains(design)) return fNavigationOffset + row;
    return -1;
}

void
RadioView::ScrollNavigation(int32 steps)
{
    int32 next = fNavigationOffset + steps;
    if (next < 0) next = 0;
    if (next > 3) next = 3;
    if (next == fNavigationOffset) return;
    fNavigationOffset = next;
    fHoverIndex = -1;
    Invalidate(ToPixels(Theme::kGrille, fScale));
}

void
RadioView::DrawNavigation(float scale)
{
    static const char* const labels[] = {"RADIO", "MP3 / MUSIC", "PODCASTS", "FAVOURITES", "SETTINGS", "ABOUT"};
    static const char* const details[] = {"Internet stations", "Local files and playlists", "Subscribe, download, listen", "Saved radio stations", "Cabinet and preferences", "Version and credits"};
    BFont font(*be_plain_font);
    const float textScale = scale * PanelZoom();
    font.SetSize(12 * textScale);
    SetFont(&font);
    SetHighColor(ToColor(Theme::kAccent));
    DrawString("AUDIO CENTRE", BPoint(52 * scale, 67 * scale));
    for (int32 row = 0; row < 3; ++row) {
        const int32 index = fNavigationOffset + row;
        const BRect bar = ToPixels(NavigationRect(row), scale);
        SetDrawingMode(B_OP_ALPHA);
        SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
        SetHighColor(255, 255, 255, index == fHoverIndex ? 45 : 20);
        FillRoundRect(bar, 9 * scale, 9 * scale);
        SetHighColor(255, 255, 255, 22);
        FillRect(BRect(bar.left + 8 * scale, bar.top + 2 * scale, bar.right - 8 * scale, bar.top + 3 * scale));
        SetDrawingMode(B_OP_COPY);
        SetHighColor(ToColor(Theme::kAccent));
        FillRoundRect(BRect(bar.left + 8 * scale, bar.top + 14 * scale, bar.left + 12 * scale, bar.bottom - 14 * scale), 2 * scale, 2 * scale);
        font.SetSize(15 * textScale); SetFont(&font);
        SetHighColor(ToColor(Theme::kPanelText));
        DrawString(labels[index], BPoint(bar.left + 25 * scale, bar.top + 34 * scale));
        DrawString(">", BPoint(bar.right - 27 * scale, bar.top + 43 * scale));
        font.SetSize(10 * textScale); SetFont(&font);
        SetHighColor(ToColor(Theme::kPanelDim));
        DrawString(details[index], BPoint(bar.left + 25 * scale, bar.top + 59 * scale));
    }
    SetDrawingMode(B_OP_ALPHA);
    SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
    SetHighColor(255, 255, 255, 25);
    FillRoundRect(ToPixels(Rect(496, 82, 501, 348), scale), 2 * scale, 2 * scale);
    SetDrawingMode(B_OP_COPY);
    SetHighColor(ToColor(Theme::kAccent));
    const float thumb = 266.0f * 3 / 6;
    const float top = 82 + (266 - thumb) * fNavigationOffset / 3;
    FillRoundRect(ToPixels(Rect(496, top, 501, top + thumb), scale), 2 * scale, 2 * scale);
    font.SetSize(std::max(12.f, 16 * textScale)); SetFont(&font);
    SetHighColor(ToColor(fNavigationOffset > 0 ? Theme::kAccent : Theme::kPanelDim));
    DrawString("^  UP", BPoint(65 * scale, 384 * scale));
    SetHighColor(ToColor(fNavigationOffset < 3 ? Theme::kAccent : Theme::kPanelDim));
    DrawString("v  MORE", BPoint(380 * scale, 384 * scale));
}

void
RadioView::DrawPanel()
{
	if (fReveal <= 0.001f || fPlayer == NULL)
		return;

	const float scale = fScale;
	const BRect grille = ToPixels(Theme::kGrille, scale);

	const BRect wipe(grille.left, grille.top,
		grille.left + grille.Width() * fReveal, grille.bottom);

	BRegion clip(wipe);
	ConstrainClippingRegion(&clip);
	SetDrawingMode(B_OP_COPY);

	// The compartment itself, darker than the grille so it reads as depth.
	SetHighColor(ToColor(Theme::kPanelBottom));
	FillRoundRect(grille, Theme::kGrilleRadius * scale, Theme::kGrilleRadius * scale);

	// Shadow falling from the top edge.
	SetDrawingMode(B_OP_ALPHA);
	SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
	const BRect shadow(grille.left + 2 * scale, grille.top + 2 * scale,
		grille.right - 2 * scale, grille.top + 26 * scale);
	for (float y = shadow.top; y < shadow.bottom; y += 1.0f) {
		const float t = (y - shadow.top) / shadow.Height();
		SetHighColor(0, 0, 0, (uint8)(80.0f * (1.0f - t)));
		FillRect(BRect(shadow.left, y, shadow.right, y));
	}
	SetDrawingMode(B_OP_COPY);

	if (fNavigation) {
        DrawNavigation(scale);
        ConstrainClippingRegion(NULL);
        return;
    }

    if(fPanelTab==3){
 BFont font(*be_plain_font); font.SetSize(18*scale*PanelZoom()); SetFont(&font);SetHighColor(ToColor(Theme::kAccent));DrawString("< BACK",BPoint(50*scale,76*scale));DrawString("SETTINGS",BPoint(365*scale,76*scale));
 BString palette("Cabinet: ");palette<<Theme::PaletteName(fPalette);
 BString cabinet("Style: ");cabinet<<Theme::CabinetName(Theme::kCabinetStyle);
 BString hertz("Hertz: ");hertz<<Theme::HertzModeName(fHertzMode);
 const char* labels[]={palette.String(),static_cast<RadioWindow*>(Window())->NativeWindow()?"Window style: NATIVE":"Window style: CLASSIC",cabinet.String(),hertz.String(),"More settings"};
 font.SetSize(std::max(12.f,20*scale*PanelZoom()));SetFont(&font);
 for(int i=0;i<5;++i){float top=kPanelRowTop*scale+i*50.f*scale;SetHighColor(ToColor(i==fHoverIndex||i==4?Theme::kPanelTop:Theme::kPanelBottom));FillRoundRect(BRect(50*scale,top,486*scale,top+46*scale),5*scale,5*scale);SetHighColor(ToColor(i==4?Theme::kAccent:Theme::kPanelText));DrawString(labels[i],BPoint(60*scale,top+32*scale));if(i==4)DrawString(">",BPoint(460*scale,top+32*scale));}
 ConstrainClippingRegion(NULL);return;
 }
 // Navigation lives in the audio centre. Only BACK and a section heading
    // remain here, with no duplicate tabs or settings link.
    BFont small(*be_plain_font);
    small.SetSize(18.0f * scale * PanelZoom());
    SetFont(&small);
    SetHighColor(ToColor(Theme::kAccent));
    DrawString("< BACK", BPoint(50 * scale, 76 * scale));
    const char* heading = fPanelTab == 2 ? (fPodcastPage==0?"PODCASTS":fPodcastPage==1?"SUBSCRIPTIONS":fPodcastPage==2?"DOWNLOADED":fPodcastPage==4?"SEARCH RESULTS":fPodcastPage==5?"EPISODE DETAILS":fPodcastPage==6?"MANAGE FEED":fPodcastPage==7?"CONTINUE LISTENING":fPodcastPage==8?"LISTENING HISTORY":"EPISODES") : fPanelTab == 1 ? (fFavouritesView?"FAVOURITES":"RADIO") : "MP3 / MUSIC";
    SetHighColor(ToColor(Theme::kPanelText));
    const float headerLeft = std::max(150.0f * scale,
        50.0f * scale + small.StringWidth("< BACK") + 14.0f * scale);
    const bool showingStatus = fPanelTab == 2 && !fPodcastStatus.empty();
    const BString header = FitString(small,
        showingStatus ? fPodcastStatus.c_str() : heading,
        kPanelRight * scale - headerLeft);
    DrawString(header.String(), BPoint(showingStatus ? headerLeft
        : kPanelRight * scale - small.StringWidth(header.String()), 76 * scale));

	// The rows magnify on their own, so confine them to the band they occupy.
	const BRect band(grille.left, kPanelRowTop * scale, grille.right,
		(kPanelRowTop + kPanelRowHeight * (float)kPanelVisibleRows) * scale);
	BRegion bandClip(band);
	bandClip.IntersectWith(&clip);
	ConstrainClippingRegion(&bandClip);
	DrawRows(scale);
	ConstrainClippingRegion(&clip);

	// Divider below the section actions.
	SetDrawingMode(B_OP_ALPHA);
	SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
	SetHighColor(255, 255, 255, 18);
	FillRect(BRect(50 * scale, kPanelDivider * scale, kPanelRight * scale,
		(kPanelDivider + 1.0f) * scale));
	SetDrawingMode(B_OP_COPY);

	// Options.
	BFont labelFont(*be_plain_font);
	labelFont.SetSize(10.0f * scale * PanelZoom());
	SetFont(&labelFont);

	static const char* const kOptionLabels[] = {
		"OPEN FILES / FOLDERS…", "SEARCH STATIONS", "ADD STREAM URL"
	};

	// Only actions belonging to the current section.
	for (int32 i = (fPanelTab == 1 || (fPanelTab == 2 && (PodcastEpisodePage() || fPodcastPage==5 || fPodcastPage==6))) ? 0 : fPanelTab != 0 ? 1 : 0; i < (fPanelTab != 0 ? 3 : 1); i++) {
		const BRect pill = ToPixels(PanelPillRect(i), scale);
		const bool hovered = i == fHoverOption;
		const char* text = fPanelTab==1 && i==0 ? (!fPlayer->IsStream() || !fTunedStation.url.Length()?"TUNE TO SAVE":IsFavourite(fTunedStation)?"REMOVE FAVOURITE":"SAVE STATION") : fPanelTab==2 && i==0 ? (fPodcastPage==3?(fPodcastSelection<0?"MANAGE FEED":"DETAILS"):fPodcastPage==6?"BACK":fPodcastPage==5?"DELETE":"DETAILS") : fPanelTab==2 && fPodcastPage==5 ? (i==1?(fPodcastJob.valid()?"CANCEL":"DOWNLOAD"):"PLAY") : fPanelTab==2 && fPodcastPage==6 ? (i==1?(fPodcastJob.valid()?"CANCEL":"REFRESH"):"UNSUBSCRIBE") : fPanelTab==2 ? (i==1 ? (fPodcastJob.valid()?"CANCEL":PodcastEpisodePage()?"DOWNLOAD":"SEARCH PODCASTS") : (PodcastEpisodePage()?"PLAY":fPodcastPage==4?"SUBSCRIBE":"ADD RSS FEED")) : kOptionLabels[i];

		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
		SetHighColor(255, 255, 255, hovered ? 34 : 16);
		FillRoundRect(pill, 8 * scale, 8 * scale);
		SetDrawingMode(B_OP_COPY);

		// A long label shrinks to stay inside its pill: the compartment
		// magnifies its text in a small window, which would otherwise spill
		// it over the neighbouring pills.
		BFont pillFont(labelFont);
		float size = 10.0f * scale * PanelZoom();
		const float available = pill.Width() - 12.0f * scale;
		while (size > 6.0f * scale && pillFont.StringWidth(text) > available) {
			size -= 0.5f * scale;
			pillFont.SetSize(size);
		}
		SetFont(&pillFont);

		SetHighColor(ToColor(hovered ? Theme::kPanelText : Theme::kPanelDim));
		const float width = pillFont.StringWidth(text);
		DrawString(text, BPoint(pill.left + (pill.Width() - width) / 2.0f,
			pill.top + 21 * scale));
	}

	// Scrollbar, only when the list overflows the visible rows. There are two
	// pages to scroll: the playlist and the station directory.
	const int32 visible = PanelVisibleRows();
	const int32 total = fPanelTab == 2 ? PodcastCount() : fPanelTab == 1
		? (StationCount()) : fPlayer->Count();
	if (total > visible) {
		const float trackTop = kPanelRowTop * scale;
		const float trackHeight = PanelRowHeight() * (float)visible;
		const float thumbHeight = trackHeight * (float)visible / (float)total;
		const float span = trackHeight - thumbHeight;
		const int32 offset = fPanelTab == 2 ? fPodcastOffset : fPanelTab == 1 ? fStationOffset : fPlaylistOffset;
		const float maxOffset = (float)(total - visible);
		const float thumbTop = trackTop
			+ (maxOffset > 0 ? span * ((float)offset / maxOffset) : 0);

		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
		SetHighColor(255, 255, 255, 20);
		FillRoundRect(BRect(498 * scale, trackTop, 501 * scale, trackTop + trackHeight),
			1.5f * scale, 1.5f * scale);
		SetHighColor(159, 216, 194, 150);
		FillRoundRect(BRect(498 * scale, thumbTop, 501 * scale, thumbTop + thumbHeight),
			1.5f * scale, 1.5f * scale);
		SetDrawingMode(B_OP_COPY);
	}

	ConstrainClippingRegion(NULL);
}

void
RadioView::LoadSettings()
{
	BMessage settings;
	if (!Settings::Load(&settings))
		return;

	int32 palette = 0;
	if (settings.FindInt32("palette", &palette) == B_OK && palette >= 0
		&& palette < Theme::kPaletteCount) {
		Theme::SetPalette(palette);
		fPalette = palette;
	}

	int32 style=0, mode=0;
 if(settings.FindInt32("cabinet_style",&style)==B_OK && style>=0 && style<Theme::kCabinetCount)Theme::kCabinetStyle=style;
 if(settings.FindInt32("hertz_mode",&mode)==B_OK && mode>=0 && mode<=2)fHertzMode=mode;
 if(fHertzMode==1){fHertzVisible=true;fHertzSettled=true;fHertzRest=true;}
 float volume = 0.0f;
	if (fPlayer != NULL && settings.FindFloat("volume", &volume) == B_OK) {
		if (volume < 0.0f)
			volume = 0.0f;
		if (volume > 1.0f)
			volume = 1.0f;
		fPlayer->SetVolume(volume);
	}


	bool borderless = false;
	if (settings.FindBool("settings_borderless", &borderless) == B_OK)
		fSettingsBorderless = borderless;

	int32 page = 0;
	if (settings.FindInt32("page_colour", &page) == B_OK) {
		fPageColour.red = (page >> 16) & 0xFF;
		fPageColour.green = (page >> 8) & 0xFF;
		fPageColour.blue = page & 0xFF;
	} else {
		// Nothing picked yet: start from the workspace's own desktop colour.
		fPageColour = ui_color(B_DESKTOP_COLOR);
		if (Window() != NULL) {
			BScreen screen(Window());
			if (screen.IsValid())
				fPageColour = screen.DesktopColor();
		}
	}
	fPageColour.alpha = 255;
}

void
RadioView::SaveSettings()
{
	// Read first: the window's frame lives in the same message, so writing just
	// our own keys must not drop it.
	BMessage settings;
	Settings::Load(&settings);
	for(const char* key: {"palette","settings_borderless","page_colour","volume","hertz_enabled","cabinet_style","hertz_mode"}) settings.RemoveName(key);

 settings.AddInt32("palette", fPalette);
 settings.AddInt32("cabinet_style",Theme::kCabinetStyle);
 settings.AddInt32("hertz_mode",fHertzMode);
	settings.AddBool("settings_borderless", fSettingsBorderless);
	settings.AddInt32("page_colour", (fPageColour.red << 16)
		| (fPageColour.green << 8) | fPageColour.blue);
	if (fPlayer != NULL)
		settings.AddFloat("volume", fPlayer->Volume());

	// Settings::Save names the failure on stderr; the compartment that used to
	// show it is no longer a settings page.
	Settings::Save(settings);
}

void
RadioView::UsePalette(int32 preset)
{
	Theme::SetPalette(preset);
	fPalette = preset;

	// The cabinet is baked into bitmaps, so restyling means repainting the
	// artwork and the knob layer that samples it.
	BuildArtwork();
	RebuildKnob();
	Invalidate();
	SaveSettings();
}

void
RadioView::DrawRows(float scale)
{
	if (fPanelTab == 2) DrawPodcastRows(scale);
 else if (fPanelTab == 1)
		DrawStationRows(scale);
	else
		DrawPlaylistRows(scale);
}

void
RadioView::OpenSettings(int32 tab)
{
	if (Window() == NULL)
		return;

	if (fSettingsWindow != NULL) {
		if (fSettingsWindow->Lock()) {
            fSettingsWindow->SelectTab(tab);
            fSettingsWindow->Activate(true);
            fSettingsWindow->Unlock();
        }
		return;
	}

	// A fresh token tells this window's close message apart from an earlier
	// window's, which matters when the look is toggled and it is replaced.
	fSettingsToken++;
	fSettingsWindow = new SettingsWindow(BMessenger(this), fSettingsToken,
		fPalette, fPageColour, fSettingsBorderless);
	fSettingsWindow->SelectTab(tab);
	fSettingsWindow->Show();
}

// SEARCH STATION opens this small window: type a name and the compartment
// lists the stations that match it. Like the URL window it only sends a
// message, so the radio never has to know how the text was obtained.
class SearchWindow : public BWindow {
public:
	SearchWindow(const BMessenger& target, bool podcast=false, bool rss=false)
		:
		BWindow(BRect(0, 0, 460, 104), rss?"Add Podcast RSS":podcast?"Search Podcasts":"Search Stations", B_TITLED_WINDOW_LOOK,
			B_FLOATING_APP_WINDOW_FEEL,
			B_NOT_RESIZABLE | B_NOT_ZOOMABLE | B_ASYNCHRONOUS_CONTROLS),
		fTarget(target),
        fPodcast(podcast), fRSS(rss),
		fField(NULL)
	{
		fField = new BTextControl(BRect(14, 12, 446, 36), "name", rss?"RSS URL":podcast?"Podcast":"Station", "",
			new BMessage(kMsgSearchStations));
		fField->SetDivider(62.0f);
		fField->SetTarget(this);
		AddChild(fField);

		BButton* search = new BButton(BRect(336, 50, 446, 76), "search", rss?"Subscribe":"Search",
			new BMessage(kMsgSearchStations));
		search->SetTarget(this);
		search->MakeDefault(true);
		AddChild(search);

		CenterOnScreen();
		fField->MakeFocus(true);
	}

	virtual void MessageReceived(BMessage* message)
	{
		if (message->what == 'sact') { Activate(true); return; }
		if (message->what == kMsgSearchStations) {
			_Search();
			return;
		}
		BWindow::MessageReceived(message);
	}

	virtual bool QuitRequested()
	{
		// Lets the radio forget us before we are deleted.
		// No raw window pointer is retained by the radio.
		return true;
	}

private:
	void _Search()
	{
		if (fField == NULL)
			return;

		BString query(fField->Text());
		query.Trim();
		if (query.Length() == 0)
			return;

		BMessage out(kMsgSearchStations);
		out.AddString("query", query.String());
        out.AddBool("podcast",fPodcast); out.AddBool("rss",fRSS);
		fTarget.SendMessage(&out);

		PostMessage(B_QUIT_REQUESTED);
	}

	BMessenger fTarget;
    bool fPodcast, fRSS;
	BTextControl* fField;
};

void
RadioView::OpenSearch()
{
	if (Window() == NULL)
		return;

	BMessage activate('sact');
 if(fSearchWindow.SendMessage(&activate)==B_OK) return;
 auto* search=new SearchWindow(BMessenger(this));
 fSearchWindow=BMessenger(search); search->Show();
}

void
RadioView::SearchStations(const char* query)
{
	if (fRadio == NULL || query == NULL || query[0] == '\0')
		return;

	// The results belong on the RADIO page; the tab is switched directly so
	// SelectTab() does not replace them with the top list on its way in.
	fRadio->Search(BString(query));
 fFavouritesView=false;
	fNavigation = false;
	fPanelTab = 1;
	fStationOffset = 0;
	Invalidate();
}

// A full-screen, borderless window holding the frozen screen. The click that
// picks the colour is then an ordinary click on this window, so it can land
// anywhere on the desktop with no global mouse tracking. The window is left for
// the application to delete at exit; finishing only hides it and frees the grab.
class ColourPickWindow : public BWindow {
public:
	ColourPickWindow(const BMessenger& target)
		:
		BWindow(BRect(0, 0, 99, 99), "pick a colour", B_NO_BORDER_WINDOW_LOOK,
			B_FLOATING_ALL_WINDOW_FEEL,
			B_NOT_ZOOMABLE | B_NOT_RESIZABLE | B_NOT_CLOSABLE | B_NOT_MINIMIZABLE
				| B_ASYNCHRONOUS_CONTROLS),
		fTarget(target),
		fShot(NULL),
		fView(NULL)
	{
	}

	void Begin(const BRect& screenFrame, BBitmap* shot)
	{
		delete fShot;
		fShot = shot;

		// Same origin as the grab, so a click in this window is a pixel in it.
		MoveTo(screenFrame.LeftTop());
		ResizeTo(screenFrame.Width(), screenFrame.Height());

		if (fView == NULL) {
			fView = new PickView(this, Bounds());
			AddChild(fView);
		}

		Show();
		Activate(true);
	}

	void Finish()
	{
		// The grab is the only large thing here; drop it as soon as it is done.
		delete fShot;
		fShot = NULL;
		Hide();
	}

	const BBitmap* Shot() const { return fShot; }

	void Choose(BPoint where)
	{
		if (fShot != NULL) {
			const BRect grab = fShot->Bounds();
			int32 x = (int32)where.x;
			int32 y = (int32)where.y;
			if (x < 0)
				x = 0;
			if (y < 0)
				y = 0;
			if (x > (int32)grab.right)
				x = (int32)grab.right;
			if (y > (int32)grab.bottom)
				y = (int32)grab.bottom;

			// B_RGB32 keeps blue, green, red, alpha in memory.
			const uint8* row = (const uint8*)fShot->Bits()
				+ y * fShot->BytesPerRow();
			const uint8* pixel = row + x * 4;

			BMessage message(kMsgColourChosen);
			message.AddInt32("rgb",
				(pixel[2] << 16) | (pixel[1] << 8) | pixel[0]);
			fTarget.SendMessage(&message);
		}

		Finish();
	}

private:
	// The frozen screen, plus a strip of instructions so the mode is obvious.
	class PickView : public BView {
	public:
		PickView(ColourPickWindow* owner, BRect frame)
			:
			BView(frame, "pick surface", B_FOLLOW_ALL, B_WILL_DRAW),
			fOwner(owner)
		{
			SetViewColor(B_TRANSPARENT_COLOR);
		}

		virtual void Draw(BRect)
		{
			if (fOwner->Shot() != NULL)
				DrawBitmap(fOwner->Shot(), BPoint(0, 0));

			BFont font(*be_plain_font);
			font.SetSize(11.0f);
			SetFont(&font);

			const char* help = "CLICK A COLOUR FOR THE PAGE   ·   ESC TO CANCEL";
			const float width = font.StringWidth(help);
			const BRect strip((Bounds().Width() - width) / 2.0f - 18.0f,
				Bounds().Height() - 66.0f, (Bounds().Width() + width) / 2.0f + 18.0f,
				Bounds().Height() - 28.0f);

			SetDrawingMode(B_OP_ALPHA);
			SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
			SetHighColor(0, 0, 0, 195);
			FillRoundRect(strip, 10.0f, 10.0f);
			SetDrawingMode(B_OP_COPY);
			SetHighColor(245, 245, 240, 255);
			DrawString(help, BPoint(strip.left + 18.0f, strip.top + 25.0f));
		}

		virtual void MouseDown(BPoint where) { fOwner->Choose(where); }
		virtual void KeyDown(const char*, int32) { fOwner->Finish(); }

	private:
		ColourPickWindow* fOwner;
	};

	BMessenger fTarget;
	BBitmap* fShot;
	PickView* fView;
};

void
RadioView::StartColourPick()
{
	// Every failure says so in the compartment: a control that does nothing
	// looks broken.
	if (Window() == NULL) {
		fprintf(stderr, "bee-retuned: no window to grab from\n");
		return;
	}

	BScreen screen(Window());
	if (!screen.IsValid()) {
		fprintf(stderr, "bee-retuned: no screen available\n");
		return;
	}

	BBitmap* shot = NULL;
	if (screen.GetBitmap(&shot, false) != B_OK || shot == NULL) {
		fprintf(stderr, "bee-retuned: screen grab failed\n");
		return;
	}

	if (fPickWindow == NULL)
		fPickWindow = new ColourPickWindow(BMessenger(this));

	fPickWindow->Begin(screen.Frame(), shot);
}

void
RadioView::DrawKeyGlyphs()
{
	if (fPlayer == NULL)
		return;

	const float scale = fScale;
	SetDrawingMode(B_OP_COPY);
	SetHighColor(ToColor(Theme::kInk));

	// Transport: pause bars while playing, a triangle while stopped.
	const Point play = Theme::kKeyPlay.Center();
	if (fPlayer->IsPlaying()) {
		FillRect(BRect((play.x - 6.2f) * scale, (play.y - 9.5f) * scale,
			(play.x - 1.8f) * scale, (play.y + 9.5f) * scale));
		FillRect(BRect((play.x + 1.8f) * scale, (play.y - 9.5f) * scale,
			(play.x + 6.2f) * scale, (play.y + 9.5f) * scale));
	} else {
		FillTriangle(BPoint((play.x - 5.5f) * scale, (play.y - 9.5f) * scale),
			BPoint((play.x + 9.0f) * scale, play.y * scale),
			BPoint((play.x - 5.5f) * scale, (play.y + 9.5f) * scale));
	}

    // Power symbol: open ring and upright stem, using the normal quit path.
    const Point power = Theme::kKeyPower.Center();
    SetHighColor(140, 52, 44, 255);
    SetPenSize(2.3f * scale);
    for (int i = 0; i < 20; ++i) {
        const float a = (-55.0f + 290.0f * i / 20.0f) * 3.14159265f / 180.0f;
        const float b = (-55.0f + 290.0f * (i + 1) / 20.0f) * 3.14159265f / 180.0f;
        StrokeLine(BPoint((power.x + 9*cosf(a))*scale, (power.y + 9*sinf(a))*scale),
            BPoint((power.x + 9*cosf(b))*scale, (power.y + 9*sinf(b))*scale));
    }
    StrokeLine(BPoint(power.x*scale, (power.y-12)*scale), BPoint(power.x*scale, (power.y-1)*scale));
    SetPenSize(1.0f);
    SetHighColor(ToColor(Theme::kInk));

	// Source-aware labels keep the physical controls self-explanatory.
    if (fPlayer->IsPodcast()) {
        BFont font(*be_plain_font);
        font.SetSize(16.0f * scale);
        SetFont(&font);
        const Point rewind = Theme::kKeyPrevious.Center();
        const Point forward = Theme::kKeyNext.Center();
        DrawString("-15", BPoint(rewind.x*scale-font.StringWidth("-15")/2,(rewind.y+5)*scale));
        DrawString("+30", BPoint(forward.x*scale-font.StringWidth("+30")/2,(forward.y+5)*scale));
        return;
    }
	// Previous: a triangle against the bar on its left.
	const Point previous = Theme::kKeyPrevious.Center();
	FillRect(BRect((previous.x - 8.0f) * scale, (previous.y - 8.5f) * scale,
		(previous.x - 4.5f) * scale, (previous.y + 8.5f) * scale));
	FillTriangle(BPoint((previous.x + 8.5f) * scale, (previous.y - 8.5f) * scale),
		BPoint((previous.x - 2.5f) * scale, previous.y * scale),
		BPoint((previous.x + 8.5f) * scale, (previous.y + 8.5f) * scale));

	// Next: a triangle against a bar.
	const Point next = Theme::kKeyNext.Center();
	FillTriangle(BPoint((next.x - 8.5f) * scale, (next.y - 8.5f) * scale),
		BPoint((next.x + 2.5f) * scale, next.y * scale),
		BPoint((next.x - 8.5f) * scale, (next.y + 8.5f) * scale));
	FillRect(BRect((next.x + 4.5f) * scale, (next.y - 8.5f) * scale,
		(next.x + 8.0f) * scale, (next.y + 8.5f) * scale));
}

void
RadioView::DrawPlaylistRows(float scale)
{
	// Rows carry a readable height floor, so on a small window they magnify
	// and fewer of them fit; the wheel scrolls through the rest.
	const float rowHeight = PanelRowHeight();
	const float textScale = scale * PanelZoom();

	BFont rowFont(*be_plain_font);
	rowFont.SetSize(15.0f * textScale);
	BFont indexFont(*be_plain_font);
	indexFont.SetSize(9.5f * textScale);

	const float rowWidth = (kPanelTextRight - kPanelTextLeft) * scale;

	for (int32 i = 0; i < PanelVisibleRows(); i++) {
		const int32 index = fPlaylistOffset + i;
		if (index >= fPlayer->Count())
			break;

		const float top = kPanelRowTop * scale + (float)i * rowHeight;
		const float bottom = top + rowHeight - 4.0f * scale;
		const bool current = index == fPlayer->Index();
		const bool hovered = index == fHoverIndex;

		if (current || hovered) {
			SetDrawingMode(B_OP_ALPHA);
			SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
			SetHighColor(255, 255, 255, current ? 24 : 14);
			FillRoundRect(BRect(44 * scale, top, kPanelRight * scale, bottom), 7 * scale,
				7 * scale);
			SetDrawingMode(B_OP_COPY);
		}

		if (current) {
			SetHighColor(ToColor(Theme::kAccent));
			FillRoundRect(BRect(50 * scale, top + rowHeight * 0.22f, 53 * scale,
				bottom - rowHeight * 0.22f), 1.5f * scale, 1.5f * scale);
		}

		SetFont(&indexFont);
		SetHighColor(ToColor(current ? Theme::kAccent : Theme::kPanelDim));
		BString number;
		number.SetToFormat("%02d", (int)(index + 1));
		const float numberWidth = indexFont.StringWidth(number.String());
		DrawString(number.String(), BPoint(kPanelNumberRight * scale - numberWidth,
			top + rowHeight * 0.56f));

		SetFont(&rowFont);
		SetHighColor(ToColor(current ? Theme::kAccent : Theme::kPanelText));
		const BString title = fPlayer->TrackTitle(index);
		const BString fitted = FitString(rowFont, title.String(), rowWidth);
		DrawString(fitted.String(), BPoint(kPanelTextLeft * scale,
			top + rowHeight * 0.56f));
	}
}

void
RadioView::DrawStationRows(float scale)
{
	const float rowHeight = PanelRowHeight();
	const float textScale = scale * PanelZoom();

	BFont rowFont(*be_plain_font);
	rowFont.SetSize(15.0f * textScale);
	BFont detailFont(*be_plain_font);
	detailFont.SetSize(9.0f * textScale);

	const float rowWidth = (kPanelTextRight - kPanelTextLeft) * scale;

	const int32 count = StationCount();
	const int32 state = fFavouritesView ? RadioBrowser::kReady : (fRadio != NULL ? fRadio->State() : RadioBrowser::kIdle);

	if (count == 0) {
		const char* message = "CLICK RADIO TO TUNE THE DIAL";
		if (fFavouritesView) message="NO SAVED STATIONS — TUNE AND SAVE";
        else if (state == RadioBrowser::kLoading)
			message = "ASKING RADIO-BROWSER…";
		else if (state == RadioBrowser::kFailed)
			message = "COULD NOT REACH RADIO-BROWSER";
		else if (fRadio != NULL && fRadio->Query().Length() > 0)
			message = "NO STATIONS MATCHED";

		SetFont(&rowFont);
		SetHighColor(ToColor(state == RadioBrowser::kFailed
			? Theme::kPanelText : Theme::kPanelDim));
		// Fitted like a row: on the smallest window this line is wider than the
		// row and would otherwise run into the compartment's edge.
		const BString headline = FitString(rowFont, message, rowWidth);
		DrawString(headline.String(), BPoint(kPanelTextLeft * scale, 126 * scale));

		// Name the actual failure; "can't reach" alone is not diagnosable.
		if (state == RadioBrowser::kFailed) {
			const BString error = fRadio->Error();
			if (error.Length() > 0) {
				SetFont(&detailFont);
				SetHighColor(ToColor(Theme::kAccent));
				const BString fitted = FitString(detailFont, error.String(),
					rowWidth);
				DrawString(fitted.String(), BPoint(kPanelTextLeft * scale,
					148 * scale));
			}
		}
		return;
	}

	for (int32 i = 0; i < PanelVisibleRows(); i++) {
		const int32 index = fStationOffset + i;
		if (index >= count)
			break;

		const RadioBrowser::Station station = StationAt(index);
        const bool saved=IsFavourite(station);
		const float top = kPanelRowTop * scale + (float)i * rowHeight;
		const float bottom = top + rowHeight - 4.0f * scale;

		if (index == fHoverIndex || saved) {
			SetDrawingMode(B_OP_ALPHA);
			SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
			if(saved) SetHighColor(100,190,140,index==fHoverIndex?55:25); else SetHighColor(255, 255, 255, 14);
			FillRoundRect(BRect(44 * scale, top, kPanelRight * scale, bottom), 7 * scale,
				7 * scale);
			SetDrawingMode(B_OP_COPY);
		}

		SetFont(&rowFont);
		SetHighColor(ToColor(saved?Theme::kAccent:Theme::kPanelText));
		// The name takes what the genre does not need, so a short genre leaves
		// a long name room; the genre is still guaranteed its share, so a long
		// name can never squeeze it out entirely.
		float nameWidth = rowWidth;
		if (station.detail.Length() > 0) {
			const float genreWidth = detailFont.StringWidth(station.detail.String())
				+ kPanelDetailGap * scale;
			const float reserved = rowWidth * kPanelDetailShare;
			nameWidth -= genreWidth < reserved ? genreWidth : reserved;
		}
		BString label; if(saved) label << "[Saved] "; label << station.name;
        const BString name = FitString(rowFont, label.String(), nameWidth);
		DrawString(name.String(), BPoint(kPanelTextLeft * scale,
			top + rowHeight * 0.56f));

		if (station.detail.Length() > 0) {
			// The genre takes what the name left, so a short name hands a long
			// genre the spare width instead of a fixed narrow column.
			const float detailWidth = rowWidth
				- rowFont.StringWidth(name.String()) - kPanelDetailGap * scale;
			if (detailWidth > 0) {
				SetFont(&detailFont);
				SetHighColor(ToColor(Theme::kPanelDim));
				const BString detail = FitString(detailFont,
					station.detail.String(), detailWidth);
				const float width = detailFont.StringWidth(detail.String());
				DrawString(detail.String(), BPoint(kPanelTextRight * scale - width,
					top + rowHeight * 0.53f));
			}
		}
	}
}

int32 RadioView::PodcastCount() const { return fPodcastPage==5 || fPodcastPage==6 ? (int32)fPodcastDetails.size() : PodcastEpisodePage() ? (int32)fPodcastEpisodes.size() : (int32)fPodcastTitles.size(); }
void RadioView::PodcastPage(int page) {
 fPodcastPage=page; fPodcastOffset=0; fPodcastSelection=-1; fHoverIndex=-1; fHoverOption=-1;
 if(page!=3){
 fPodcastFeedUrl.clear();
 fPodcastTitles.clear(); fPodcastEpisodes.clear(); fPodcastFeeds.clear();
 BPath path; if(find_directory(B_USER_SETTINGS_DIRECTORY,&path)==B_OK && path.Append("Audioaddict")==B_OK && path.Append("podcasts")==B_OK) {fPodcastRoot=path.Path(); auto parent=fPodcastRoot.substr(0,fPodcastRoot.find_last_of('/')); mkdir(parent.c_str(),0700); mkdir(fPodcastRoot.c_str(),0700);}
 LoadPodcastHistory();
 if(page==0){fPodcastTitles={"Continue listening", "My subscriptions", "Downloaded episodes", "Listening history", "Refresh all feeds", "Advanced podcast manager"};}
 else if(page==4){}
 else if(!fPodcastRoot.empty()) {try {std::istringstream input(Podcasts::Read(fPodcastRoot+"/subscriptions")); std::string url; while(std::getline(input,url)){if(!Podcasts::IsHttp(url))continue; Podcasts::Feed feed; try{feed=Podcasts::Parse(Podcasts::Read(fPodcastRoot+"/"+Podcasts::Key(url)+".rss"));}catch(...){} if(page==1){fPodcastFeeds.push_back(url);fPodcastTitles.push_back(feed.title.empty()?url:feed.title);} else {for(auto& e:feed.episodes){auto it=fListening.find(Podcasts::Key(e.url));bool saved=access(Podcasts::AudioPath(fPodcastRoot,e).c_str(),R_OK)==0;if((page==2&&saved)||(page==7&&saved&&it!=fListening.end()&&Podcasts::InProgress(it->second))||(page==8&&it!=fListening.end()))fPodcastEpisodes.push_back(e);}}}}catch(...){} }
 }
 if(page==7||page==8)std::stable_sort(fPodcastEpisodes.begin(),fPodcastEpisodes.end(),[this](const auto& a,const auto& b){return fListening.at(Podcasts::Key(a.url)).updated>fListening.at(Podcasts::Key(b.url)).updated;});
 fPodcastStatus.clear(); Invalidate(ToPixels(Theme::kGrille,fScale));
}
void RadioView::PodcastSelect(int32 index){
 if(index<0||index>=PodcastCount())return;
 if(fPodcastPage==0){if(fPodcastJob.valid()){fPodcastStatus="Cancel or wait for transfer";Invalidate();return;}if(index==0)PodcastPage(7);else if(index==1)PodcastPage(1);else if(index==2)PodcastPage(2);else if(index==3)PodcastPage(8);else if(index==4)PodcastRefreshAll();else if(!fPodcastJob.valid()) Window()->PostMessage(kMsgOpenPodcast);return;}
 if(fPodcastPage==5 || fPodcastPage==6)return;
 if(fPodcastPage==1){if(fPodcastJob.valid()){fPodcastStatus="Cancel or wait for transfer";Invalidate();return;}fPodcastFeedUrl=fPodcastFeeds[index];try{auto feed=Podcasts::Parse(Podcasts::Read(fPodcastRoot+"/"+Podcasts::Key(fPodcastFeeds[index])+".rss")); fPodcastEpisodes=std::move(feed.episodes); PodcastPage(3);}catch(...){fPodcastStatus="Refresh feed in manager"; Invalidate(ToPixels(Theme::kGrille,fScale));}return;}
 fPodcastSelection=PodcastEpisodePage() && fPodcastSelection==index?-1:index; Invalidate(ToPixels(Theme::kGrille,fScale));
}
void RadioView::PodcastAction(int option){
 if(fPodcastPage==6 && !fPodcastJob.valid()){
  if(option==1){PodcastSubscribe(fPodcastFeedUrl); if(fPodcastJob.valid())fPodcastJobKind=3;return;}
  if(option==2){ if(fPodcastStatus!="Press UNSUBSCRIBE again to confirm"){fPodcastStatus="Press UNSUBSCRIBE again to confirm";Invalidate();return;} try{std::istringstream in(Podcasts::Read(fPodcastRoot+"/subscriptions"));std::string line,data;while(std::getline(in,line))if(line!=fPodcastFeedUrl&&!line.empty())data+=line+"\n";Podcasts::Write(fPodcastRoot+"/subscriptions",data);PodcastPage(1);fPodcastStatus="Unsubscribed; files retained";}catch(const std::exception& e){fPodcastStatus=e.what();}Invalidate();return;}
 }
 if(fPodcastPage==5 && !fPodcastJob.valid()){int savedPage=fPodcastPage;fPodcastPage=fPodcastReturn;fPodcastSelection=fPodcastDetailIndex;PodcastAction(option);fPodcastPage=savedPage;fPodcastSelection=-1;return;}

 if(fPodcastJob.valid()){if(option==1){fPodcastCancel=true;fDownloadQueue.clear();fPodcastStatus="Cancelling";}else fPodcastStatus="Wait for current transfer";Invalidate();return;}
 if(!PodcastEpisodePage()){if(option==1)OpenPodcastInput(false);else if(fPodcastPage==4){if(fPodcastSelection>=0 && size_t(fPodcastSelection)<fPodcastMatches.size())PodcastSubscribe(fPodcastMatches[fPodcastSelection].url);else {fPodcastStatus="Select a result first";Invalidate();}}else OpenPodcastInput(true);return;}
 if(option==1 && fPodcastJob.valid()){fPodcastCancel=true; fPodcastStatus="Cancelling download"; Invalidate(ToPixels(Theme::kGrille,fScale));return;}
 if(fPodcastSelection<0||fPodcastSelection>=PodcastCount()){fPodcastStatus="Select an episode first";Invalidate(ToPixels(Theme::kGrille,fScale));return;}
 auto episode=fPodcastEpisodes[fPodcastSelection]; auto path=Podcasts::AudioPath(fPodcastRoot,episode);
 if(option==1){StartEpisodeDownload(episode);}
 else {try{Podcasts::ValidateAudio(path);entry_ref ref;if(get_ref_for_path(path.c_str(),&ref)!=B_OK)throw std::runtime_error("Download episode first"); BMessage play(kMsgPlayPodcast);play.AddRef("refs",&ref);play.AddString("title",episode.title.c_str());play.AddString("episode_url",episode.url.c_str());play.AddBool("panel",true);Window()->PostMessage(&play);fPodcastStatus="Opening episode";}catch(const std::exception& e){fPodcastStatus=e.what();}}
 Invalidate(ToPixels(Theme::kGrille,fScale));
}
void RadioView::OpenPodcastInput(bool rss){
 BMessage activate('sact'); if(fSearchWindow.SendMessage(&activate)==B_OK)return;
 auto* search=new SearchWindow(BMessenger(this),true,rss);fSearchWindow=BMessenger(search);search->Show();
}
void RadioView::PodcastQuery(const char* query,bool rss){
 if(fPodcastJob.valid())return;
 fNavigation=false; fPanelTab=2;
 if(rss){PodcastSubscribe(query);return;}
 PodcastPage(4);fPodcastMatches.clear();fPodcastJobKind=1;fPodcastCancel=false;fPodcastProgress=0;
 auto address=Podcasts::SearchURL(query);auto path=fPodcastRoot+"/panel-search.json";
 if(fPodcastRoot.empty()){fPodcastStatus="Settings unavailable";Invalidate();return;}
 try{fPodcastJob=std::async(std::launch::async,[this,address,path](){try{Podcasts::Fetch(address,path,4*1024*1024,fPodcastCancel,fPodcastProgress);return std::string();}catch(const std::exception& e){remove(path.c_str());return std::string(e.what());}});fPodcastStatus="Searching Podcast Index";}catch(const std::exception& e){fPodcastStatus=e.what();}Invalidate();
}
void RadioView::PodcastSubscribe(const std::string& url){
 if(fPodcastJob.valid())return;
 if(fPodcastRoot.empty()||!Podcasts::IsHttp(url)||url.find_first_of("\r\n")!=std::string::npos){fPodcastStatus="Enter a valid HTTP(S) feed";Invalidate();return;}
 fPodcastPending=url;fPodcastJobKind=2;fPodcastCancel=false;fPodcastProgress=0;
 auto path=fPodcastRoot+"/"+Podcasts::Key(url)+".rss";
 try{fPodcastJob=std::async(std::launch::async,[this,url,path](){auto incoming=path+".panel-incoming";try{Podcasts::Fetch(url,incoming,8*1024*1024,fPodcastCancel,fPodcastProgress);auto data=Podcasts::Read(incoming);Podcasts::Parse(data);if(fPodcastCancel)throw std::runtime_error("Cancelled");Podcasts::Write(path,data);remove(incoming.c_str());return std::string();}catch(const std::exception& e){remove(incoming.c_str());return std::string(e.what());}});fPodcastStatus="Fetching feed";}catch(const std::exception& e){fPodcastStatus=e.what();}Invalidate();
}
void RadioView::PodcastPoll(){
 if(!fPodcastJob.valid())return;
 if(fPodcastJob.wait_for(std::chrono::seconds(0))==std::future_status::ready){
  auto error=fPodcastJob.get();
  try{if(error.empty() && !fPodcastCancel){
   if(fPodcastJobKind==1){auto path=fPodcastRoot+"/panel-search.json";auto data=Podcasts::Read(path);remove(path.c_str());fPodcastMatches=Podcasts::ParseSearch(data);if(fPanelTab==2&&!fNavigation&&fPodcastPage==4){fPodcastTitles.clear();for(auto& r:fPodcastMatches)fPodcastTitles.push_back(r.title+(r.author.empty()?"":" — "+r.author));}fPodcastStatus=std::to_string(fPodcastMatches.size())+" results — select to subscribe";}
   else if(fPodcastJobKind==2){std::string data;try{data=Podcasts::Read(fPodcastRoot+"/subscriptions");}catch(...){}std::istringstream in(data);std::string line;bool found=false;while(std::getline(in,line))if(line==fPodcastPending)found=true;if(!found){if(!data.empty()&&data.back()!='\n')data+='\n';data+=fPodcastPending+"\n";Podcasts::Write(fPodcastRoot+"/subscriptions",data);}if(fPanelTab==2&&!fNavigation)PodcastPage(1);fPodcastStatus="Subscribed";}
   else if(fPodcastJobKind==3){if((fPodcastPage==6||fPodcastPage==3) && fPodcastFeedUrl==fPodcastPending){auto feed=Podcasts::Parse(Podcasts::Read(fPodcastRoot+"/"+Podcasts::Key(fPodcastPending)+".rss"));fPodcastEpisodes=std::move(feed.episodes);fPodcastDetailIndex=-1;}fPodcastStatus="Feed refreshed";}
   else if(fPodcastJobKind==4)fPodcastStatus="Feeds refreshed";else {fPodcastStatus="Download complete";}
  }else fPodcastStatus=error.empty()?"Cancelled":error;}catch(const std::exception& e){fPodcastStatus=e.what();}
  while(!fPodcastCancel && !fPodcastJob.valid() && !fDownloadQueue.empty()){auto episode=fDownloadQueue.front();fDownloadQueue.erase(fDownloadQueue.begin());StartEpisodeDownload(episode);}
 }else fPodcastStatus=std::string(fPodcastCancel?"Cancelling":fPodcastJobKind==1?"Searching":(fPodcastJobKind==2||fPodcastJobKind==3||fPodcastJobKind==4)?"Fetching feed":"Downloading")+" "+std::to_string(fPodcastProgress.load())+"%";
 if(!fDownloadQueue.empty())fPodcastStatus+=" +"+std::to_string(fDownloadQueue.size())+" queued";
 if(fPanelTab==2&&!fNavigation)Invalidate(ToPixels(Theme::kGrille,fScale));
}
void RadioView::PodcastPlaybackResult(bool playing){fPodcastStatus=playing?"":"Cannot play episode";if(playing){fRevealTarget=0;fGrilleHovered=true;}Invalidate(ToPixels(Theme::kGrille,fScale));}
void RadioView::DrawPodcastRows(float scale){
 BFont font(*be_plain_font); font.SetSize(15*scale*PanelZoom());SetFont(&font);
 float height=PanelRowHeight(); int32 visible=PanelVisibleRows();
 for(int32 row=0;row<visible;++row){int32 index=fPodcastOffset+row;if(index>=PodcastCount())break;float top=kPanelRowTop*scale+row*height;
 bool saved=PodcastEpisodePage()&&access(Podcasts::AudioPath(fPodcastRoot,fPodcastEpisodes[index]).c_str(),R_OK)==0;
 if(index==fHoverIndex||index==fPodcastSelection||saved){SetDrawingMode(B_OP_ALPHA);SetBlendingMode(B_CONSTANT_ALPHA,B_ALPHA_OVERLAY);if(saved)SetHighColor(100,190,140,index==fPodcastSelection?55:25);else SetHighColor(255,255,255,index==fPodcastSelection?35:16);FillRoundRect(BRect(44*scale,top,kPanelRight*scale,top+height-4*scale),7*scale,7*scale);SetDrawingMode(B_OP_COPY);}
 auto text=(fPodcastPage==5||fPodcastPage==6)?fPodcastDetails[index]:PodcastEpisodePage()?fPodcastEpisodes[index].title:fPodcastTitles[index];auto progress=PodcastEpisodePage()?fListening.find(Podcasts::Key(fPodcastEpisodes[index].url)):fListening.end();
 if(PodcastEpisodePage()&&std::any_of(fDownloadQueue.begin(),fDownloadQueue.end(),[&](const auto& e){return e.url==fPodcastEpisodes[index].url;}))text="[Queued] "+text;
 else if(progress!=fListening.end()&&progress->second.completed)text="[Played] "+text;else if(progress!=fListening.end()&&Podcasts::InProgress(progress->second))text="["+std::to_string(Podcasts::Percent(progress->second))+"%] "+text;else if(saved)text="[Saved] "+text;
 SetHighColor(ToColor(progress!=fListening.end()&&progress->second.completed?Theme::kPanelDim:saved?Theme::kAccent:Theme::kPanelText));auto fitted=FitString(font,text.c_str(),(kPanelRight-65)*scale);DrawString(fitted.String(),BPoint(60*scale,top+height*.60f));if(saved&&progress!=fListening.end()&&Podcasts::InProgress(progress->second)&&Podcasts::Percent(progress->second)>0){SetHighColor(ToColor(Theme::kAccent));FillRect(BRect(60*scale,top+height-7*scale,60*scale+(kPanelRight-78)*scale*Podcasts::Percent(progress->second)/100.f,top+height-5*scale));}}
}

void RadioView::PodcastManage(){
 if(fPodcastJob.valid()){fPodcastStatus="Wait for current transfer";Invalidate();return;}
 if(fPodcastPage==6){fPodcastPage=fPodcastReturn;fPodcastSelection=fPodcastDetailIndex;fPodcastOffset=0;fPodcastStatus.clear();Invalidate();return;}
 if(fPodcastPage==5){if(fPodcastDetailIndex<0||size_t(fPodcastDetailIndex)>=fPodcastEpisodes.size())return;auto path=Podcasts::AudioPath(fPodcastRoot,fPodcastEpisodes[fPodcastDetailIndex]);if(fPlayer && fPlayer->IsPodcast() && fPlayer->HasTrack()){fPodcastStatus="Stop or switch podcast before deleting";Invalidate();return;}if(fPodcastStatus!="Press DELETE again to confirm"){fPodcastStatus="Press DELETE again to confirm";Invalidate();return;}if(remove(path.c_str())==0){if(fPodcastReturn==2||fPodcastReturn==7){PodcastPage(fPodcastReturn);fPodcastStatus="Download deleted";}else{fPodcastStatus="Download deleted";}}else fPodcastStatus="No saved file to delete";Invalidate();return;}
 if(fPodcastSelection>=0){PodcastDetails();return;}
 if(fPodcastPage==3 && !fPodcastFeedUrl.empty()){fPodcastReturn=3;fPodcastDetailIndex=-1;fPodcastPage=6;fPodcastOffset=0;fPodcastDetails={"Refresh this subscription", "Unsubscribe (keeps downloaded files)", "Press Back to return to episodes"};fPodcastStatus.clear();Invalidate();return;}
 fPodcastStatus="Select an episode first";Invalidate();
}
void RadioView::PodcastDetails(){
 if(fPodcastSelection<0||size_t(fPodcastSelection)>=fPodcastEpisodes.size())return;
 const auto& e=fPodcastEpisodes[fPodcastSelection];fPodcastReturn=fPodcastPage;fPodcastDetailIndex=fPodcastSelection;fPodcastPage=5;fPodcastOffset=0;fPodcastSelection=-1;fPodcastStatus.clear();fPodcastDetails.clear();
 auto wrap=[this](const std::string& input){std::string plain;bool tag=false;for(char c:input){if(c=='<'){tag=true;continue;}if(c=='>'&&tag){tag=false;plain+=' ';continue;}if(!tag)plain+=c;}std::istringstream words(plain);std::string word,line;BFont font(*be_plain_font);font.SetSize(15*fScale*PanelZoom());while(words>>word){if(!line.empty()&&font.StringWidth((line+" "+word).c_str())>(kPanelRight-72)*fScale){fPodcastDetails.push_back(line);line.clear();}if(!line.empty())line+=' ';line+=word;}if(!line.empty())fPodcastDetails.push_back(line);};
 wrap(e.title);if(!e.published.empty())wrap("Published: "+e.published);if(!e.duration.empty())wrap("Duration: "+e.duration);wrap(e.description.empty()?"No description available":e.description);Invalidate();
}

void RadioView::LoadPodcastHistory(){
 if(fHistoryLoaded)return;
 if(fPodcastRoot.empty()){BPath path;if(find_directory(B_USER_SETTINGS_DIRECTORY,&path)!=B_OK||path.Append("Audioaddict")!=B_OK||path.Append("podcasts")!=B_OK)return;fPodcastRoot=path.Path();auto parent=fPodcastRoot.substr(0,fPodcastRoot.find_last_of('/'));mkdir(parent.c_str(),0700);mkdir(fPodcastRoot.c_str(),0700);}
 try{fListening=Podcasts::ParseHistory(Podcasts::Read(fPodcastRoot+"/listening-history"));}catch(...){} fHistoryLoaded=true;
}
void RadioView::BeginPodcast(const char* url){
 if(!url||!Podcasts::IsHttp(url)||!fPlayer||!fPlayer->HasTrack())return;
 LoadPodcastHistory();if(!fHistoryLoaded)return;fActivePodcast=Podcasts::Key(url);fPodcastCompleted=false;
 auto it=fListening.find(fActivePodcast);if(it!=fListening.end()){double resume=Podcasts::ResumePosition(it->second,fPlayer->Duration());if(resume>0)fPlayer->Seek(resume);}
 SavePodcastProgress();
}
void RadioView::SavePodcastProgress(bool completed){
 fLastProgressSave=std::chrono::steady_clock::now();
 if(fActivePodcast.empty()||!fPlayer||!fPlayer->HasTrack()||!fPlayer->IsPodcast()||fPodcastRoot.empty())return;
 if(completed)fPodcastCompleted=true;
 Podcasts::Listening p; p.position=fPlayer->Position();p.duration=fPlayer->Duration();p.completed=fPodcastCompleted;p.updated=std::time(nullptr);
 auto it=fListening.find(fActivePodcast);if(it!=fListening.end()&&it->second.completed==p.completed&&std::abs(it->second.position-p.position)<0.25&&it->second.duration==p.duration)return;
 auto updated=fListening;updated[fActivePodcast]=p;
 try{Podcasts::Write(fPodcastRoot+"/listening-history",Podcasts::SerializeHistory(updated));fListening=std::move(updated);}catch(const std::exception& e){fprintf(stderr,"[history] %s\n",e.what());}
 if(fPanelTab==2&&!fNavigation)Invalidate(ToPixels(Theme::kGrille,fScale));
}
void RadioView::PodcastFinished(){
 if(!fPlayer)return;
 fPlayer->Pause();
 // A decoder may stop early; don't mark a clearly incomplete episode played.
 const double duration=fPlayer->Duration(), position=fPlayer->Position();
 SavePodcastProgress(duration<=0||position>=duration-std::max(5.0,duration*0.02));
}

int32 RadioView::StationCount() const {return fFavouritesView?(int32)fFavourites.size():(fRadio?fRadio->Count():0);}
RadioBrowser::Station RadioView::StationAt(int32 index) const {if(index<0||index>=StationCount())return {};return fFavouritesView?fFavourites[index]:fRadio->At(index);}
bool RadioView::IsFavourite(const RadioBrowser::Station& station) const {if(!station.url.Length())return false;for(const auto& item:fFavourites)if(item.url==station.url)return true;return false;}
void RadioView::TuneStation(const RadioBrowser::Station& station,bool favouriteList){if(!station.url.Length())return;PlayUrl(station.url.String());fTunedStation=station;fTunedFromFavourites=favouriteList; fRecentStations.erase(std::remove_if(fRecentStations.begin(),fRecentStations.end(),[&](const RadioBrowser::Station& x){return x.url==station.url;}),fRecentStations.end());fRecentStations.insert(fRecentStations.begin(),station);if(fRecentStations.size()>8)fRecentStations.pop_back();if(fRadio&&station.uuid.Length())fRadio->NoteClick(station.uuid);Invalidate();}
void RadioView::LoadFavourites(){BPath path;if(find_directory(B_USER_SETTINGS_DIRECTORY,&path)!=B_OK||path.Append("Audioaddict")!=B_OK)return;mkdir(path.Path(),0700);if(path.Append("radio-favourites")!=B_OK)return;fFavouritesPath=path.Path();try{std::istringstream in(Podcasts::Read(fFavouritesPath));std::string line;while(std::getline(in,line)){std::istringstream row(line);std::string name,url,detail,uuid;if(row>>std::quoted(name)>>std::quoted(url)>>std::quoted(detail)>>std::quoted(uuid)){if(!Podcasts::IsHttp(url))continue;RadioBrowser::Station station;station.name=name.c_str();station.url=url.c_str();station.detail=detail.c_str();station.uuid=uuid.c_str();if(!IsFavourite(station))fFavourites.push_back(station);}}}catch(...){} }
void RadioView::ToggleFavourite(){if(!fPlayer||!fPlayer->IsStream()||!fTunedStation.url.Length()||fFavouritesPath.empty())return;auto updated=fFavourites;auto it=std::find_if(updated.begin(),updated.end(),[this](const RadioBrowser::Station& item){return item.url==fTunedStation.url;});if(it==updated.end())updated.push_back(fTunedStation);else updated.erase(it);try{std::ostringstream out;for(const auto& item:updated){auto field=[](const BString& v){std::string x=v.String();for(auto& c:x)if(c=='\n'||c=='\r')c=' ';return x;};out<<std::quoted(field(item.name))<<' '<<std::quoted(field(item.url))<<' '<<std::quoted(field(item.detail))<<' '<<std::quoted(field(item.uuid))<<'\n';}Podcasts::Write(fFavouritesPath,out.str());fFavourites.swap(updated);ClampPanelOffsets();Invalidate();}catch(const std::exception& e){fprintf(stderr,"[favourites] %s\n",e.what());}}

void RadioView::StartEpisodeDownload(const Podcasts::Episode& episode){
 auto path=Podcasts::AudioPath(fPodcastRoot,episode);if(access(path.c_str(),R_OK)==0){fPodcastStatus="Already saved";return;}fDownloadingUrl=episode.url;fPodcastJobKind=0; fPodcastCancel=false; fPodcastProgress=0; try{fPodcastJob=std::async(std::launch::async,[this,episode,path](){auto incoming=path+".panel-incoming";try{Podcasts::Fetch(episode.url,incoming,1024ULL*1024*1024,fPodcastCancel,fPodcastProgress);Podcasts::ValidateAudio(incoming);if(fPodcastCancel||rename(incoming.c_str(),path.c_str())!=0)throw std::runtime_error("Cannot save episode or cancelled");return std::string();}catch(const std::exception& e){remove(incoming.c_str());return std::string(e.what());}});fPodcastStatus="Downloading";}catch(const std::exception& e){fPodcastStatus=e.what();}
}

void RadioView::PodcastRefreshAll(){
 if(fPodcastJob.valid()||fPodcastRoot.empty())return;
 std::string root=fPodcastRoot;fPodcastJobKind=4;fPodcastCancel=false;fPodcastProgress=0;
 try{fPodcastJob=std::async(std::launch::async,[this,root](){try{std::istringstream in(Podcasts::Read(root+"/subscriptions"));std::string url;unsigned failed=0;while(std::getline(in,url)&&!fPodcastCancel){if(!Podcasts::IsHttp(url))continue;auto path=root+"/"+Podcasts::Key(url)+".rss";auto incoming=path+".batch-incoming";try{Podcasts::Fetch(url,incoming,8*1024*1024,fPodcastCancel,fPodcastProgress);auto data=Podcasts::Read(incoming);Podcasts::Parse(data);if(!fPodcastCancel)Podcasts::Write(path,data);}catch(...){++failed;}remove(incoming.c_str());}return failed?std::to_string(failed)+" feeds failed to refresh":std::string();}catch(const std::exception& e){return std::string(e.what());}});fPodcastStatus="Refreshing feeds";}catch(const std::exception& e){fPodcastStatus=e.what();}Invalidate();
}
void RadioView::PodcastOpml(bool import){
 try{if(fPodcastRoot.empty())throw std::runtime_error("Settings unavailable");std::string path=fPodcastRoot+"/subscriptions.opml";std::vector<std::string> urls;try{std::istringstream in(Podcasts::Read(fPodcastRoot+"/subscriptions"));std::string u;while(std::getline(in,u))if(Podcasts::IsHttp(u))urls.push_back(u);}catch(...){}if(import){for(auto& u:Podcasts::ParseOpml(Podcasts::Read(path)))if(std::find(urls.begin(),urls.end(),u)==urls.end())urls.push_back(u);std::string data;for(auto& u:urls)data+=u+"\n";Podcasts::Write(fPodcastRoot+"/subscriptions",data);PodcastRefreshAll();}else{Podcasts::Write(path,Podcasts::MakeOpml(urls));fPodcastStatus="Exported subscriptions.opml";}fprintf(stderr,"[opml] %s\n",path.c_str());}catch(const std::exception& e){fPodcastStatus=e.what();}Invalidate();
}

void RadioView::MusicAction(const char* action) {
 if(!fPlayer || !action)return;
 const std::string cmd(action),path=MusicPlaylistPath();if(path.empty())return;
 try {
 if(cmd=="Load music preferences") {if(access((path+".prefs").c_str(),R_OK)!=0)return;std::istringstream in(Podcasts::Read(path+".prefs"));int shuffle=0,repeat=1;if(in>>shuffle>>repeat){fShuffleMusic=shuffle!=0;fRepeatMusic=std::max(0,std::min(2,repeat));}fPlayer->SetShuffle(fShuffleMusic);fPlayer->SetRepeat(fRepeatMusic);return;}
 if(cmd=="Toggle music shuffle" || cmd=="Cycle music repeat") {if(cmd=="Toggle music shuffle")fShuffleMusic=!fShuffleMusic;else fRepeatMusic=(fRepeatMusic+1)%3;fPlayer->SetShuffle(fShuffleMusic);fPlayer->SetRepeat(fRepeatMusic);Podcasts::Write(path+".prefs",std::to_string(fShuffleMusic)+" "+std::to_string(fRepeatMusic)+"\n");Invalidate();return;}
 if(cmd=="Save music playlist") {if(fPlayer->IsPodcast()||fPlayer->IsStream()||fPlayer->Files().empty())return;std::string data="#EXTM3U\n";for(const auto& ref:fPlayer->Files()){BEntry entry(&ref,true);BPath item;if(entry.GetPath(&item)==B_OK){std::string name=item.Path();if(name.find_first_of("\r\n")==std::string::npos)data+=name+"\n";}}Podcasts::Write(path,data);fprintf(stderr,"[music] saved playlist: %s\n",path.c_str());return;}
 if(cmd=="Load music playlist") {std::istringstream in(Podcasts::Read(path));std::string line;std::vector<entry_ref> files;while(std::getline(in,line)&&files.size()<10000){if(!line.empty()&&line.back()=='\r')line.pop_back();if(line.empty()||line[0]!='/')continue;struct stat info{};entry_ref ref;if(stat(line.c_str(),&info)==0&&S_ISREG(info.st_mode)&&get_ref_for_path(line.c_str(),&ref)==B_OK)files.push_back(ref);}if(!files.empty())ImportFiles(files);else fprintf(stderr,"[music] no available files in saved playlist\n");}
 }catch(const std::exception& e){fprintf(stderr,"[music] %s\n",e.what());}
}

// Embedded frames from the supplied dancing GIF.
bool RadioView::HertzHit(const Point& point) const {
 // Reserve only the sprite's actual drawing bounds, not the entire grille.
 const float t=std::chrono::duration<float>(std::chrono::steady_clock::now()-fHertzStart).count();
 const float linear=fHertzSettled?1.f:std::max(0.f,std::min(1.f,fHertzMode==1?t:std::min(t,6.f-t)));
 const float slide=linear*linear*(3.f-2.f*linear);
 const float height=fHertzRest?90.f:100.f;
 const float width=height*(fHertzRest?152.f/120.f:150.f/104.f);
 const float y=Theme::kHertzBaseline-height*slide;
 return point.y<=Theme::kHertzBaseline && Rect(410.f-width/2.f,y,410.f+width/2.f,Theme::kHertzBaseline).Contains(point);
}
void RadioView::UpdateHertzMode(int32 mode){
 fHertzMode=mode;
 fHertzVisible=mode==1; fHertzSettled=mode==1; if(mode==1)fHertzRest=true;
 SaveSettings(); Invalidate();
}
void RadioView::ShowHertz(){
 fHertzSettled=false;
 fHertzRest=fHertzNextRest;
 fHertzNextRest=!fHertzNextRest;
 fHertzStart=std::chrono::steady_clock::now();
 fHertzVisible=true;
 fGrilleHovered=false;fRevealTarget=0;Invalidate();
}
void RadioView::DrawHertz(){
 if(!fHertzVisible || fReveal>0.01f)return;
 const float t=std::chrono::duration<float>(std::chrono::steady_clock::now()-fHertzStart).count();
 const float linear=fHertzSettled?1.f:std::max(0.f,std::min(1.f,fHertzMode==1?t:std::min(t,6.f-t)));
 const float slide=linear*linear*(3.f-2.f*linear);
 const int tick=fHertzSettled?0:int(std::max(0.f,std::min(t,6.f))*10.f);
 const int frame=fHertzSettled?Hertz::restCount-1:fHertzRest?std::min(tick,Hertz::restCount-1):tick%Hertz::danceCount;
 const auto& source=fHertzRest?Hertz::restFrames[frame]:Hertz::danceFrames[frame];
 const int slot=fHertzRest?1:0;
 auto*& bitmap=fHertzSprites[slot];
 if(!bitmap || frame!=fHertzFrames[slot]){
  if(!bitmap) bitmap=new BBitmap(BRect(0,0,source.width-1,source.height-1),B_RGBA32);
  if(bitmap->InitCheck()!=B_OK){delete bitmap;bitmap=nullptr;return;}
  for(int row=0;row<source.height;++row)
   memcpy(static_cast<uint8_t*>(bitmap->Bits())+row*bitmap->BytesPerRow(),source.pixels+row*source.width*4,source.width*4);
  fHertzFrames[slot]=frame;
 }
 const float height=std::min(fHertzRest?90.f:100.f,180.f*source.height/source.width);
 const float width=height*source.width/source.height;
 const float x=410.f-width/2.f;
 const float y=Theme::kHertzBaseline-height+height*(1.f-slide);
 BRegion clip(ToPixels(Theme::kHertzArea,fScale));ConstrainClippingRegion(&clip);
 SetDrawingMode(B_OP_ALPHA);SetBlendingMode(B_PIXEL_ALPHA,B_ALPHA_OVERLAY);
 DrawBitmap(bitmap,ToPixels(Rect(x,y,x+width,y+height),fScale));
 SetDrawingMode(B_OP_COPY);ConstrainClippingRegion(NULL);
}
