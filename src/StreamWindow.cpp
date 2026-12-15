#include "StreamWindow.h"

#include "RadioWindow.h"

#include <Button.h>
#include <Message.h>
#include <String.h>
#include <TextControl.h>

StreamWindow::StreamWindow(BMessenger target)
	:
	BWindow(BRect(0, 0, 460, 104), "Tune In", B_TITLED_WINDOW_LOOK,
		B_FLOATING_APP_WINDOW_FEEL,
		B_NOT_RESIZABLE | B_NOT_ZOOMABLE | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target),
	fField(NULL)
{
	fField = new BTextControl(BRect(14, 12, 446, 36), "url", "Stream URL",
		"", new BMessage(kMsgPlayUrl));
	fField->SetDivider(82.0f);
	fField->SetTarget(this);
	AddChild(fField);

	BButton* tune = new BButton(BRect(346, 50, 446, 76), "tune", "Tune In",
		new BMessage(kMsgPlayUrl));
	tune->SetTarget(this);
	tune->MakeDefault(true);
	AddChild(tune);

	CenterOnScreen();
	fField->MakeFocus(true);
}

void
StreamWindow::MessageReceived(BMessage* message)
{
	if (message->what == kMsgPlayUrl) {
		_TuneIn();
		return;
	}

	BWindow::MessageReceived(message);
}

bool
StreamWindow::QuitRequested()
{
	// Lets the radio drop its pointer to us before we are deleted.
	BMessage closed(kMsgStreamClosed);
	fTarget.SendMessage(&closed);
	return true;
}

void
StreamWindow::_TuneIn()
{
	if (fField == NULL)
		return;

	BString url(fField->Text());
	url.Trim();

	if (url.Length() == 0)
		return;

	// Radio links are often pasted without a scheme; default to plain HTTP.
	if (url.FindFirst("://") < 0)
		url.Prepend("http://");

	BMessage out(kMsgPlayUrl);
	out.AddString("url", url.String());
	fTarget.SendMessage(&out);

	PostMessage(B_QUIT_REQUESTED);
}
