/*
 * StubBe.h — a *very* small subset of the Be/Haiku kits, used only by
 * tools/syntax-check.sh so the application sources can be parsed on a
 * non-Haiku machine. It is never compiled into the application.
 */

#ifndef BEATADDICT_STUB_BE_H
#define BEATADDICT_STUB_BE_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>

typedef int32_t status_t;
typedef int32_t int32;
typedef uint32_t uint32;
typedef int64_t int64;
typedef uint8_t uint8;
typedef int16_t int16;
typedef uint16_t uint16;
typedef int64_t bigtime_t;
typedef uint32_t type_code;
typedef uint32_t color_space;
typedef uint32_t drawing_mode;
typedef uint32_t source_alpha;
typedef uint32_t alpha_function;
typedef uint32_t media_type;
typedef uint32_t window_look;
typedef uint32_t window_feel;
typedef int32 sound_player_notification;

enum {
	B_OK = 0,
	B_ERROR = -1,
	B_BAD_VALUE = -2,
	B_NOT_SUPPORTED = 0x8000000b,
	B_TIMED_OUT = 0x80000012,
	B_WOULD_BLOCK = 0x80000022,
	B_RESOURCE_UNAVAILABLE = 0x80000025,
	B_NO_INIT = -3,
	B_ENTRY_NOT_FOUND = -4,
	B_LAST_BUFFER_ERROR = -5
};

enum {
	B_REGULAR_FACE = 0,
	B_BOLD_FACE = 1,
	B_ITALIC_FACE = 2
};

enum {
	B_FOLLOW_NONE = 0,
 B_FOLLOW_LEFT = 1, B_FOLLOW_TOP = 2, B_FOLLOW_LEFT_RIGHT = 5, B_FOLLOW_TOP_BOTTOM = 10,
	B_FOLLOW_RIGHT = 0x0004,
	B_FOLLOW_BOTTOM = 0x0008,
	B_FOLLOW_ALL = 0x0fff
};

enum {
	B_WILL_DRAW = 0x0001,
	B_FRAME_EVENTS = 0x0002,
	B_FULL_UPDATE_ON_RESIZE = 0x0004
};

enum {
	B_OP_COPY = 0,
	B_OP_ALPHA = 1,
	B_PIXEL_ALPHA = 0,
	B_CONSTANT_ALPHA = 1,
	B_ALPHA_OVERLAY = 0
};

enum {
	B_POINTER_EVENTS = 0x01,
	B_KEYBOARD_EVENTS = 0x02,
	B_LOCK_WINDOW_FOCUS = 0x01
};

enum {
	B_PRIMARY_MOUSE_BUTTON = 0x01,
	B_SECONDARY_MOUSE_BUTTON = 0x02,
	B_TERTIARY_MOUSE_BUTTON = 0x04
};

enum {
	B_SHIFT_KEY = 0x00000001,
	B_COMMAND_KEY = 0x00000002
};

enum {
	B_SPACE = ' ',
	B_LEFT_ARROW = 0x1c,
	B_RIGHT_ARROW = 0x1d,
	B_ESCAPE = 0x1b
};

enum {
	B_QUIT_REQUESTED = 'quit',
	B_REFS_RECEIVED = 'refs',
	B_SIMPLE_DATA = 'data',
	B_MOUSE_WHEEL_CHANGED = 'mwch'
};

enum {
	B_MEDIA_RAW_AUDIO = 'rawa',
	B_MEDIA_LITTLE_ENDIAN = 0x01,
	B_MEDIA_BIG_ENDIAN = 0x02,
	B_MEDIA_HOST_ENDIAN = B_MEDIA_LITTLE_ENDIAN
};

enum {
	B_OPEN_PANEL = 0,
    B_DIRECTORY_NODE = 4,
	B_FILE_NODE = 0x02
};

enum {
	B_ITEMS_IN_COLUMN = 0
};

enum {
	B_RGB32 = 1,
	B_RGBA32 = 2
};

// Window looks and feels.
enum {
	B_TITLED_WINDOW_LOOK = 1,
	B_DOCUMENT_WINDOW_LOOK = 11,
	B_MODAL_WINDOW_LOOK = 3,
	B_FLOATING_WINDOW_LOOK = 7,
	B_BORDERED_WINDOW_LOOK = 20,
	B_NO_BORDER_WINDOW_LOOK = 19
};
enum {
	B_NORMAL_WINDOW_FEEL = 0,
	B_FLOATING_APP_WINDOW_FEEL = 4,
	B_FLOATING_ALL_WINDOW_FEEL = 6
};
enum {
	B_NOT_MOVABLE = 0x00000001,
	B_NOT_CLOSABLE = 0x00000020,
	B_NOT_ZOOMABLE = 0x00000040,
	B_NOT_MINIMIZABLE = 0x00004000,
	B_NOT_RESIZABLE = 0x00000002,
	B_WILL_ACCEPT_FIRST_CLICK = 0x00000010,
	B_ASYNCHRONOUS_CONTROLS = 0x00080000,
	B_QUIT_ON_WINDOW_CLOSE = 0x00100000,
	B_AUTO_UPDATE_SIZE_LIMITS = 0x00400000
};

struct rgb_color {
	uint8 red;
	uint8 green;
	uint8 blue;
	uint8 alpha;
};

struct pattern {
	uint8 data[8];
};

struct BPoint {
	BPoint();
	BPoint(float x, float y);
	BPoint operator+(const BPoint& other) const;
	BPoint operator-(const BPoint& other) const;
	float x;
	float y;
};

struct BRect {
	BRect();
	BRect(float left, float top, float right, float bottom);
	float Width() const;
	float Height() const;
	bool IsValid() const;
	bool Contains(BPoint point) const;
	bool Intersects(BRect rect) const;
	BPoint LeftTop() const;
	float left;
	float top;
	float right;
	float bottom;
};

class BWindow;
class BView;
class BBitmap;
class BHandler;
class BLooper;
class BArchivable;

typedef signed char int8;
typedef unsigned long addr_t;
typedef int32 thread_id;
typedef int32 sem_id;

typedef status_t (*thread_func)(void*);

enum {
	B_LOW_PRIORITY = 5,
	B_NORMAL_PRIORITY = 10,
	B_DISPLAY_PRIORITY = 15,
	B_URGENT_PRIORITY = 20
};

thread_id spawn_thread(thread_func func, const char* name, int32 priority,
	void* data);
status_t resume_thread(thread_id thread);
status_t wait_for_thread(thread_id thread, status_t* _returnValue);
sem_id create_sem(int32 count, const char* name);
status_t acquire_sem(sem_id sem);
status_t release_sem(sem_id sem);
status_t delete_sem(sem_id sem);
void snooze(bigtime_t microseconds);
bigtime_t system_time();

struct font_height { float ascent, descent, leading; };
class BFont {
public:
	BFont();
	BFont(const BFont& other);
	BFont& operator=(const BFont& other);
	status_t SetFamilyAndFace(const char* family, uint32 face);
	status_t SetFace(uint32 face);
	void SetSize(float size);
 void GetHeight(font_height*) const;
	float StringWidth(const char* text) const;
};

class BDataIO {
public:
	BDataIO();
	virtual ~BDataIO();
	virtual ssize_t Read(void* buffer, size_t size);
	virtual ssize_t Write(const void* buffer, size_t size);
};

class BString {
public:
	BString();
	BString(const char* text);
	BString(const char* text, int32 maxLength);
	BString(const BString& other);
	BString& operator=(const BString& other);
	BString& operator=(const char* text);
	const char* String() const;
	status_t SetTo(const char* text);
	status_t SetTo(const char* text, int32 length);
	void SetToFormat(const char* format, ...);
	BString& ToLower();
	int ICompare(const char* text) const;
	int ICompare(const char* text, int32 length) const;
	bool EndsWith(const char* text, bool caseInsensitive = false) const;
	void Append(const char* text, int32 length);
	int32 Length() const;
	char ByteAt(int32 index) const;
	void Truncate(int32 length, bool lazy = true);
	void Append(const char* text);
	int32 FindLast(const char* text) const;
	int32 FindFirst(const char* text) const;
	int32 FindFirst(const char* text, int32 fromOffset) const;
	BString& Prepend(const char* text);
	BString& operator<<(const char* text);
	BString& operator<<(const BString& text);
	BString& Remove(int32 start, int32 length);
	BString& Trim();
	void ReplaceAll(const char* what, const char* with);
	bool operator==(const char* text) const;
	bool operator!=(const char* text) const;
	bool operator==(const BString& other) const;
	bool operator!=(const BString& other) const;
private:
	std::string fValue;
};

struct entry_ref {
	entry_ref();
	char name[256];
};

// Support Kit, <Url.h>: parses and composes URLs, no network access.
class BUrl {
public:
	BUrl(const char* url, bool encode = true);
	BUrl();
	bool IsValid() const;
	bool HasPath() const;
	bool HasPort() const;
	bool HasHost() const;
	bool HasRequest() const;
	const BString& Host() const;
	const BString& Path() const;
	const BString& Protocol() const;
	const BString& Request() const;
	int Port() const;
	const BString& UrlString() const;
};

class BMessage {
public:
	BMessage(uint32 what = 0);
	status_t FindInt32(const char* name, int32* value) const;
	int32 FindInt32(const char* name, int32 defaultValue = 0) const;
	status_t FindRef(const char* name, int32 index, entry_ref* ref) const;
	status_t GetInfo(const char* name, type_code* type, int32* count) const;
	status_t AddRef(const char* name, const entry_ref* ref);
	status_t FindFloat(const char* name, float* value) const;
	status_t AddFloat(const char* name, float value);
	status_t AddString(const char* name, const char* value);
	status_t FindString(const char* name, const char** value) const;
	status_t FindString(const char* name, int32 index, const char** value) const;
	status_t AddInt32(const char* name, int32 value);
	status_t AddRect(const char* name, BRect value);
	status_t FindRect(const char* name, BRect* value) const;
	status_t FindBool(const char* name, bool* value) const;
	status_t AddBool(const char* name, bool value);
 status_t RemoveName(const char* name);
	status_t Flatten(BDataIO* stream, bool flatten = true) const;
	status_t Unflatten(BDataIO* stream);
	uint32 what;
};

bool validate_instantiation(BMessage* archive, const char* className);

class BArchivable {
public:
	virtual ~BArchivable();
	virtual status_t Archive(BMessage* archive, bool deep = true) const;
};

class BHandler {
public:
	BHandler();
	virtual ~BHandler();
	virtual void MessageReceived(BMessage* message);
	BWindow* Window() const;
	BMessage* CurrentMessage() const;
};

class BLooper : public BHandler {
public:
	BLooper();
	virtual ~BLooper();
	virtual void Run();
	bool Lock();
	void Unlock();
	void Activate(bool active = true);
	status_t PostMessage(BMessage* message);
	status_t PostMessage(uint32 what);
};

class BMessenger {
public:
	BMessenger();
	BMessenger(const BHandler* handler, const BLooper* looper = NULL,
		status_t* error = NULL);
	status_t SendMessage(const BMessage* message) const;
};

class BRegion {
public:
	void IntersectWith(const BRegion* another);
	void IntersectWith(const BRect& rect);
public:
	BRegion();
	BRegion(const BRect& rect);
	void Include(const BRect& rect);
};

class BBitmap {
public:
	BBitmap(BRect bounds, color_space space);
	~BBitmap();
	status_t InitCheck() const;
	void* Bits() const;
	int32 BytesPerRow() const;
	BRect Bounds() const;
};

const rgb_color B_TRANSPARENT_COLOR = { 0, 0, 0, 0 };

enum color_which {
	B_DESKTOP_COLOR = 1
};

rgb_color ui_color(color_which which);

class BView : public BHandler, public BArchivable {
public:
	void SetViewColor(rgb_color color);
 void SetResizingMode(uint32);
 void PushState(); void PopState();
 void SetLowColor(uint8,uint8,uint8,uint8=255);
 void GetFont(BFont*) const;
	BView(BRect frame, const char* name, uint32 resizeMask, uint32 flags);
	BView(BMessage* archive);
	virtual ~BView();
	virtual status_t Archive(BMessage* archive, bool deep = true) const;
	status_t AddChild(BView* view);
	int32 CountChildren() const;
	virtual void AttachedToWindow();
	virtual void Draw(BRect updateRect);
	virtual void MouseDown(BPoint where);
	virtual void MouseMoved(BPoint where, uint32 transit,
		const BMessage* dragMessage);
	virtual void MouseUp(BPoint where);
	virtual void MessageReceived(BMessage* message);
	virtual void KeyDown(const char* bytes, int32 numBytes);
 virtual void KeyUp(const char*, int32);
 virtual void WindowActivated(bool);
	virtual void FrameResized(float width, float height);

	BRect Bounds() const;
	void ResizeTo(float width, float height);
	void Invalidate();
	void Invalidate(BRect rect);
	void SetFont(const BFont* font, uint32 mask = 0);
	void SetHighColor(rgb_color color);
	void SetHighColor(uint8 r, uint8 g, uint8 b, uint8 a = 255);
	void SetDrawingMode(drawing_mode mode);
	void SetBlendingMode(source_alpha alpha, alpha_function function);
	void DrawBitmap(const BBitmap* bitmap, BPoint where);
	void DrawBitmap(const BBitmap* bitmap, BRect destinationRect);
	void DrawBitmap(const BBitmap* bitmap, BRect sourceRect,
		BRect destinationRect);
	void DrawString(const char* text, BPoint where);
	float StringWidth(const char* text) const;
	void FillRect(BRect rect);
 void FillEllipse(BRect rect);
	void FillRoundRect(BRect rect, float xRadius, float yRadius);
	void StrokeRoundRect(BRect rect, float xRadius, float yRadius);
	void FillTriangle(BPoint a, BPoint b, BPoint c);
	void StrokeLine(BPoint start, BPoint end);
	void SetPenSize(float size);
	status_t SetMouseEventMask(uint32 mask, uint32 options = 0);
	void ConstrainClippingRegion(const BRegion* region);
	void MakeFocus(bool focus = true);
	BPoint ConvertToScreen(BPoint point) const;
};


class BWindow : public BLooper {
public:
	BWindow(BRect frame, const char* title, window_look look, window_feel feel,
		uint32 flags = 0, uint32 workspace = 0);
	virtual ~BWindow();
	status_t SetLook(window_look look);
	status_t SetFlags(uint32 flags);
	uint32 Flags() const;
	virtual bool QuitRequested();
    virtual void FrameResized(float width, float height);
	virtual void MessageReceived(BMessage* message);
	void Show();
	void Hide();
 bool IsHidden() const;
	void CenterOnScreen();
	BRect Frame() const;
	BRect Bounds() const;
	void MoveTo(BPoint point);
	void MoveTo(float x, float y);
	void MoveBy(float dx, float dy);
	void ResizeTo(float width, float height);
	void SetSizeLimits(float minWidth, float maxWidth, float minHeight,
		float maxHeight);
	BMessage* CurrentMessage() const;
	status_t AddChild(BView* view);
};

enum {
	B_READ_ONLY = 0,
	B_WRITE_ONLY = 1,
	B_READ_WRITE = 2,
	B_CREATE_FILE = 0x0100,
	B_ERASE_FILE = 0x0400
};

// Lives in <Roster.h> on Haiku, only forward-declared by <Application.h>.
struct app_info {
	app_info();
	entry_ref ref;
	char signature[64];
};

class BApplication : public BLooper {
public:
	BApplication(const char* signature);
	virtual ~BApplication();
	virtual void ReadyToRun();
	virtual void RefsReceived(BMessage* message);
	status_t GetAppInfo(app_info* info) const;
	void Run();
	status_t PostMessage(uint32 what);
};

extern BFont* be_plain_font;
extern BApplication* be_app;

// Defined in <File.h>, which needs BPositionIO from <DataIO.h>.
class BFile;

class BAppFileInfo {
public:
	BAppFileInfo();
	BAppFileInfo(BFile* file);
	status_t SetTo(BFile* file);
	status_t GetSupportedTypes(BMessage* types) const;
	status_t GetSignature(char* signature) const;
	status_t SetSignature(const char* signature);
	status_t SetSupportedTypes(const BMessage* types, bool updateMimeDB,
		bool syncAll);
	status_t SetSupportedTypes(const BMessage* types);
};

class BFilePanel {
public:
	BFilePanel(int mode, const BMessenger* target = NULL,
		const entry_ref* startDirectory = NULL, uint32 nodeFlavors = 0,
		bool allowMultipleSelection = false, BMessage* message = NULL,
		void* refFilter = NULL, bool modal = false, bool hideWhenDone = true);
	~BFilePanel();
	void Show();
};

class BMenuItem {
public:
	BMenuItem(const char* label, BMessage* message, char shortcut = 0,
		uint32 modifiers = 0);
	void SetTarget(const BHandler* handler);
};

class BMenu {
public:
	void AddItem(BMenuItem* item);
	void AddSeparatorItem();
	void SetFont(const BFont* font, uint32 mask = 0);
};

class BPopUpMenu : public BMenu {
public:
	BPopUpMenu(const char* name, bool radio = false, bool autoRename = false,
		int32 layout = B_ITEMS_IN_COLUMN);
	BPoint Go(BPoint screenPoint, bool autoInvoke = false,
		bool startOpened = false, bool allowStayOpen = false);
};

class BMessageRunner {
public:
	BMessageRunner(BMessenger target, const BMessage* message, bigtime_t interval,
		int32 count = -1);
	~BMessageRunner();
};

struct media_raw_audio_format {
	// Mirrors Haiku: these live in an unnamed enum inside the struct, so
	// callers must spell them media_raw_audio_format::B_AUDIO_FLOAT.
	enum {
		B_AUDIO_FLOAT = 0x24,
		B_AUDIO_DOUBLE = 0x28,
		B_AUDIO_INT = 0x4,
		B_AUDIO_SHORT = 0x2,
		B_AUDIO_UCHAR = 0x11,
		B_AUDIO_CHAR = 0x1,
		B_AUDIO_SIZE_MASK = 0xf
	};
	float frame_rate;
	int32 channel_count;
	uint32 format;
	uint32 byte_order;
	size_t buffer_size;
	uint32 channel_mask;
};

struct media_header {
	int32 dummy;
};

struct media_format {
	media_format();
	media_format(const media_format& other);
	~media_format();
	media_format& operator=(const media_format& other);
	bool IsAudio() const;
	void Clear();

	media_type type;
	union {
		media_raw_audio_format raw_audio;
	} u;
};

class BMediaTrack {
public:
	status_t InitCheck() const;
	status_t EncodedFormat(media_format* format) const;
	status_t DecodedFormat(media_format* format) const;
	status_t ReadFrames(void* buffer, int64* frameCount,
		media_header* header = NULL);
	status_t SeekToTime(bigtime_t* time, int32 flags = 0);
	bigtime_t Duration() const;
	int64 CountFrames() const;
};

const bigtime_t B_INFINITE_TIMEOUT = -1;

class BNetworkAddress {
public:
	BNetworkAddress();
	BNetworkAddress(const char* address, uint16 port = 0, uint32 flags = 0);
	status_t InitCheck() const;
	uint16 Port() const;
};

class BSocket : public BDataIO {
public:
	BSocket();
	BSocket(const BNetworkAddress& peer,
		bigtime_t timeout = B_INFINITE_TIMEOUT);
	status_t InitCheck() const;
	status_t Connect(const BNetworkAddress& peer,
		bigtime_t timeout = B_INFINITE_TIMEOUT);
	virtual ssize_t Read(void* buffer, size_t size);
	virtual ssize_t Write(const void* buffer, size_t size);
};

class BSecureSocket : public BSocket {
public:
	BSecureSocket();
	BSecureSocket(const BNetworkAddress& peer,
		bigtime_t timeout = B_INFINITE_TIMEOUT);
	status_t InitCheck() const;
	virtual ssize_t Read(void* buffer, size_t size);
	virtual ssize_t Write(const void* buffer, size_t size);
};

class BTextControl : public BView {
public:
	BTextControl(BRect frame, const char* name, const char* label,
		const char* text, BMessage* message);
	const char* Text() const;
	status_t SetDivider(float divider);
	status_t SetTarget(const BHandler* handler, const BLooper* looper = NULL);
};

class BButton : public BView {
public:
	BButton(BRect frame, const char* name, const char* label,
		BMessage* message);
	status_t SetTarget(const BHandler* handler, const BLooper* looper = NULL);
	void MakeDefault(bool on = true);
};

class BMediaFile {
public:
	BMediaFile(const entry_ref* ref, int32 flags = 0);
	BMediaFile(const BUrl& url, int32 flags = 0);
	BMediaFile(BDataIO* source, int32 flags = 0);
	~BMediaFile();
	status_t InitCheck() const;
	int32 CountTracks() const;
	BMediaTrack* TrackAt(int32 index);
	status_t ReleaseTrack(BMediaTrack* track);
};

class BSoundPlayer {
public:
	BSoundPlayer(const media_raw_audio_format* format, const char* name = NULL,
		void (*playBuffer)(void*, void*, size_t,
			const media_raw_audio_format&) = NULL,
		void (*notifier)(void*, sound_player_notification) = NULL,
		void* cookie = NULL);
	~BSoundPlayer();
	status_t InitCheck() const;
	void Start();
	void Stop(bool block = true, bool flush = true);
	void SetHasData(bool hasData);
	void SetVolume(float volume);
};

void snooze(bigtime_t microseconds);
bigtime_t system_time();

class BListItem { public: virtual ~BListItem(); virtual void DrawItem(BView*,BRect,bool=false); bool IsSelected() const; };
class BStringItem : public BListItem { public: BStringItem(const char*); const char* Text() const; };
class BListView : public BView { public: BListView(BRect,const char*); void SetSelectionMessage(BMessage*); void SetTarget(const BHandler*); int32 CountItems() const; BListItem* RemoveItem(int32); bool AddItem(BListItem*); int32 CurrentSelection() const; void Select(int32); };
class BStringView : public BView { public: BStringView(BRect,const char*,const char*); void SetText(const char*); };
class BScrollView : public BView { public: BScrollView(const char*,BView*,uint32,uint32,bool,bool); };
status_t get_ref_for_path(const char*,entry_ref*);
#endif // BEATADDICT_STUB_BE_H


