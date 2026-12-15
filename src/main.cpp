#include "AppSignature.h"
#include "RadioWindow.h"

#include <Application.h>
#include <AppFileInfo.h>
#include <File.h>
#include <Message.h>
#include <Roster.h>

#include <string.h>

namespace {

// The Media Kit decodes whatever its plugins support; MP3 arrives through the
// ffmpeg plugin. These are the audio types we advertise so Tracker can offer
// BEataddict in "Open with" and for double-clicked files.
const char* const kSupportedTypes[] = {
	"audio/mpeg",
	"audio/x-wav",
	"audio/x-aiff",
	"audio/x-flac",
	"audio/ogg",
	"audio/mp4",
	NULL
};

bool
AdvertisesAll(const BMessage& types)
{
	for (int32 i = 0; kSupportedTypes[i] != NULL; i++) {
		bool found = false;
		const char* value = NULL;
		for (int32 j = 0; types.FindString("types", j, &value) == B_OK; j++) {
			if (strcmp(value, kSupportedTypes[i]) == 0) {
				found = true;
				break;
			}
		}
		if (!found)
			return false;
	}
	return true;
}

void
DeclareSupportedTypes()
{
	// The executable is reached through the running app's info, not a path.
	app_info appInfo;
	if (be_app->GetAppInfo(&appInfo) != B_OK)
		return;

	BFile file;
	if (file.SetTo(&appInfo.ref, B_READ_WRITE) != B_OK)
		return;

	BAppFileInfo info(&file);

	// The running application and the file have to agree on the signature, so
	// it is checked here. GetSignature() fills a buffer rather than
	// returning one; 256 is the most a MIME signature can take.
	char signature[256];
	signature[0] = '\0';
	if (info.GetSignature(signature) != B_OK
		|| strcmp(signature, kBEataddictSignature) != 0)
		info.SetSignature(kBEataddictSignature);

	// Only touch the executable when something is actually missing.
	BMessage existing;
	if (info.GetSupportedTypes(&existing) == B_OK && AdvertisesAll(existing))
		return;

	BMessage types;
	for (int32 i = 0; kSupportedTypes[i] != NULL; i++)
		types.AddString("types", kSupportedTypes[i]);

	info.SetSupportedTypes(&types, true, true);
}

} // namespace

class BEataddictApplication : public BApplication {
public:
	BEataddictApplication()
		:
		BApplication(kBEataddictSignature),
		fWindow(NULL)
	{
	}

	virtual void ReadyToRun()
	{
		DeclareSupportedTypes();

		fWindow = new RadioWindow();
		fWindow->Show();
	}

	virtual bool QuitRequested()
	{
		// The frame is written here rather than in a window destructor: this hook
		// always runs before the application goes away, and the window is still
		// alive when it does.
		if (fWindow != NULL)
			fWindow->RememberFrame();
		return true;
	}

	virtual void RefsReceived(BMessage* message)
	{
		// Files opened from Tracker, or dropped on the application's icon.
		if (fWindow != NULL) {
			fWindow->PostMessage(message);
			return;
		}
		BApplication::RefsReceived(message);
	}

private:
	RadioWindow* fWindow;
};

int
main()
{
	BEataddictApplication application;
	application.Run();
	return 0;
}
