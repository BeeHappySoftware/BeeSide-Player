#include "RadioWindow.h"

#include "Player.h"
#include "PodcastWindow.h"
#include "RadioView.h"
#include "Settings.h"
#include "StreamWindow.h"
#include "Theme.h"

#include <Application.h>
#include <Entry.h>
#include <FilePanel.h>
#include <Message.h>
#include <MessageRunner.h>
#include <Messenger.h>
#include <Screen.h>

#include <math.h>
#include <stdio.h>

namespace {

// Use one design scale for both dimensions, including native window drags.
void
ProportionalSize(float& width, float& height, bool heightDriven)
{
    float scale = heightDriven ? height / Theme::kWindowHeight
        : width / Theme::kWindowWidth;
    scale = fmaxf(Theme::kMinScale, fminf(Theme::kMaxScale, scale));
    width = floorf(Theme::kWindowWidth * scale + 0.5f);
    height = floorf(Theme::kWindowHeight * scale + 0.5f);
    // BWindow size limits are floating point; keep integer targets inside them.
    width = fmaxf(ceilf(Theme::kWindowWidth * Theme::kMinScale),
        fminf(floorf(Theme::kWindowWidth * Theme::kMaxScale), width));
    height = fmaxf(ceilf(Theme::kWindowHeight * Theme::kMinScale),
        fminf(floorf(Theme::kWindowHeight * Theme::kMaxScale), height));
}

bool
SaneSize(const BRect& frame)
{
	const float width = frame.Width();
	const float height = frame.Height();
	return width >= Theme::kWindowWidth * Theme::kMinScale
		&& width <= Theme::kWindowWidth * Theme::kMaxScale
		&& height >= Theme::kWindowHeight * Theme::kMinScale
		&& height <= Theme::kWindowHeight * Theme::kMaxScale;
}

// Runs inside the BWindow initialiser, before the view exists: the artwork is
// baked from the size the window is created with, so a remembered frame has to
// arrive here rather than be applied afterwards.
BRect
InitialFrame()
{
	BScreen screen(B_MAIN_SCREEN_ID);
	const bool haveScreen = screen.IsValid();
	const BRect area = haveScreen ? screen.Frame() : BRect();

	BMessage settings;
	BRect frame;
	if (Settings::Load(&settings)
		&& settings.FindRect("window_frame", &frame) == B_OK
		&& SaneSize(frame)
		// A frame saved on a monitor that is no longer attached would open the
		// radio somewhere the user cannot reach it.
		&& (!haveScreen || area.Intersects(frame))) {
		printf("frame restored: %.0f, %.0f, %.0f, %.0f\n", frame.left, frame.top,
			frame.right, frame.bottom);
		float width = frame.Width(), height = frame.Height();
        ProportionalSize(width, height, false);
        frame.right = frame.left + width;
        frame.bottom = frame.top + height;
        return frame;
	}

	// Nothing remembered, or nothing that still fits: the design size, centred.
	const float left = haveScreen
		? area.left + floorf((area.Width() + 1.0f - Theme::kWindowWidth) / 2.0f)
		: 140.0f;
	const float top = haveScreen
		? area.top + floorf((area.Height() + 1.0f - Theme::kWindowHeight) / 2.0f)
		: 140.0f;
	return BRect(left, top, left + Theme::kWindowWidth - 1,
		top + Theme::kWindowHeight - 1);
}

bool InitialNativeWindow()
{
    BMessage settings;
    bool native = true;
    if (Settings::Load(&settings)) {
        bool saved;
        if (settings.FindBool("native_window", &saved) == B_OK) native = saved;
    }
    return native;
}

const uint32 kClassicFlags = B_NOT_MOVABLE | B_NOT_RESIZABLE | B_NOT_ZOOMABLE
    | B_NOT_CLOSABLE | B_NOT_MINIMIZABLE;

} // namespace

RadioWindow::RadioWindow()
	:
	BWindow(InitialFrame(),
		"Bee Side Player", B_NO_BORDER_WINDOW_LOOK, B_NORMAL_WINDOW_FEEL,
		B_NOT_MOVABLE | B_NOT_RESIZABLE | B_NOT_ZOOMABLE | B_NOT_CLOSABLE
			| B_NOT_MINIMIZABLE | B_WILL_ACCEPT_FIRST_CLICK
			| B_ASYNCHRONOUS_CONTROLS)
{
	// A view is built at the design size and only follows later window resizes,
	// so match it to the restored frame before it is attached; otherwise the
	// artwork is baked at scale 1 and merely stretched.
	fNativeWindow = false;
	fView = new RadioView();
	fView->ResizeTo(Bounds().Width(), Bounds().Height());
	AddChild(fView);
	fView->MakeFocus(true);
	fStreamWindow = NULL;
	fPodcastWindow = NULL;

	BMessenger self(this);
	fPanel = new BFilePanel(B_OPEN_PANEL, &self, NULL, B_FILE_NODE | B_DIRECTORY_NODE, true,
		new BMessage(kMsgOpenFiles));

	// Eight display updates a second is enough for a clock and a progress bar.
	fRunner = new BMessageRunner(BMessenger(this), new BMessage(kMsgTick), 120000);

	// The cabinet scales as a whole, so keep the window within sane bounds.
	SetSizeLimits(Theme::kWindowWidth * Theme::kMinScale,
		Theme::kWindowWidth * Theme::kMaxScale,
		Theme::kWindowHeight * Theme::kMinScale,
		Theme::kWindowHeight * Theme::kMaxScale);
	fProportionalWidth = Bounds().Width();
    fProportionalHeight = Bounds().Height();
    if (InitialNativeWindow()) ToggleWindowStyle();
}

RadioWindow::~RadioWindow()
{
	delete fPanel;
	delete fRunner;
}

bool
RadioWindow::QuitRequested()
{
    // Keep the window alive until the application saves its frame and progress.
    be_app->PostMessage(B_QUIT_REQUESTED);
    return false;
}

void
RadioWindow::ToggleWindowStyle()
{
    const bool native = !fNativeWindow;
    const uint32 oldFlags = Flags();
    if (SetLook(native ? B_TITLED_WINDOW_LOOK : B_NO_BORDER_WINDOW_LOOK) != B_OK)
        return;
    if (SetFlags(native ? oldFlags & ~kClassicFlags : oldFlags | kClassicFlags) != B_OK) {
        SetLook(fNativeWindow ? B_TITLED_WINDOW_LOOK : B_NO_BORDER_WINDOW_LOOK);
        return;
    }
    fNativeWindow = native;
    fProportionalWidth = Bounds().Width();
    fProportionalHeight = Bounds().Height();
    BMessage settings;
    Settings::Load(&settings);
    settings.RemoveName("native_window");
    settings.AddBool("native_window", fNativeWindow);
    Settings::Save(settings);
    fView->Invalidate();
}

void
RadioWindow::FrameResized(float width, float height)
{
    BWindow::FrameResized(width, height);
    if (!fNativeWindow || fCorrectingSize)
        return;

    // Read the current bounds rather than a potentially queued resize event.
    width = Bounds().Width();
    height = Bounds().Height();
    const bool heightDriven = fabsf(width - fProportionalWidth) < 0.5f
        && fabsf(height - fProportionalHeight) >= 0.5f;
    float targetWidth = width, targetHeight = height;
    ProportionalSize(targetWidth, targetHeight, heightDriven);
    fProportionalWidth = targetWidth;
    fProportionalHeight = targetHeight;
    if (fabsf(width - targetWidth) < 0.5f
        && fabsf(height - targetHeight) < 0.5f)
        return;
    fCorrectingSize = true;
    ResizeTo(targetWidth, targetHeight);
    fCorrectingSize = false;
}

void
RadioWindow::RememberFrame()
{
	// The only path that writes the frame: called from the application's quit
	// request, while this window still exists. Locking keeps Frame() honest if a
	// resize happens to be in flight.
	if (!Lock())
		return;

	// Read first: the palette and the rest live in the same message.
	BMessage settings;
	Settings::Load(&settings);
	settings.RemoveName("window_frame");
 settings.AddRect("window_frame", Frame());
	const BRect frame = Frame();

	fView->SavePodcastProgress();
	const status_t status = Settings::Save(settings);
	Unlock();

	if (status != B_OK)
		return;

	printf("frame saved: %.0f, %.0f, %.0f, %.0f\n", frame.left, frame.top,
		frame.right, frame.bottom);
}

void
RadioWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgTick:
		{
			fView->Tick();
			Player* player = fView->GetPlayer();
			if (player != NULL && player->ConsumeFinished()) {
                if(player->IsPodcast()) fView->PodcastFinished(); else player->AdvanceFinished();
            }
			break;
		}

		case kMsgOpenPanel:
			fPanel->Show();
			break;

		case kMsgQuitApp:
			be_app->PostMessage(B_QUIT_REQUESTED);
			break;

		case kMsgOpenPodcast:
            if (!fPodcastWindow) { fPodcastWindow = new PodcastWindow(BMessenger(this)); fPodcastWindow->Show(); }
            else if (fPodcastWindow->Lock()) { fPodcastWindow->ReloadSubscriptions(); if (fPodcastWindow->IsHidden()) fPodcastWindow->Show(); fPodcastWindow->Activate(true); fPodcastWindow->Unlock(); }
            break;
        case kMsgPodcastClosed: fPodcastWindow = NULL; break;
        case kMsgPlayPodcast:
            fView->ImportFromMessage(message);
            if (fView->GetPlayer()) {
                auto* player=fView->GetPlayer(); const char* title=nullptr;
                if(player->HasTrack() && message->FindString("title",&title)==B_OK) player->SetPodcastTitle(title);
                BMessage result(kMsgPodcastStatus);
                const bool playing = player->HasTrack() && player->IsPlaying();
                if(playing){const char* url=nullptr;if(message->FindString("episode_url",&url)==B_OK)fView->BeginPodcast(url);}
                result.AddBool("playing", playing);
                result.AddString("status", playing?"Episode opened — playback requested":"Media Kit could not open episode; see Terminal");
                bool panel=false; message->FindBool("panel", &panel);
                if(panel) fView->PodcastPlaybackResult(playing);
                else if(fPodcastWindow) BMessenger(fPodcastWindow).SendMessage(&result);
            }
            break;
        case kMsgOpenStream:
			if (fStreamWindow == NULL) {
				fStreamWindow = new StreamWindow(BMessenger(this));
				fStreamWindow->Show();
			} else {
				fStreamWindow->Lock();
				fStreamWindow->Activate(true);
				fStreamWindow->Unlock();
			}
			break;

		case kMsgPlayUrl:
		{
			const char* url = NULL;
			if (message->FindString("url", &url) == B_OK)
				fView->PlayUrl(url);
			break;
		}

		case kMsgStreamClosed:
			// The window deletes itself; forget it rather than dangle.
			fStreamWindow = NULL;
			break;

		case kMsgOpenFiles:
		case B_REFS_RECEIVED:
		case B_SIMPLE_DATA:
			fView->ImportFromMessage(message);
			break;

		default:
			BWindow::MessageReceived(message);
			break;
	}
}
