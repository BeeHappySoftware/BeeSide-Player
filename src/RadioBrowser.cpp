#include "RadioBrowser.h"

#include <NetworkAddress.h>
#include <SecureSocket.h>
#include <Socket.h>
#include <Url.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {

// One listing request; the directory also offers search and by-tag endpoints.
const char* const kQuery =
	"/json/stations/topclick/40?hidebroken=true&order=clickcount&reverse=true";

const char* const kPrimaryServer = "all.api.radio-browser.info";
const char* const kFallbackServer = "de1.api.radio-browser.info";
const char* const kSecondFallbackServer = "de2.api.radio-browser.info";

const bigtime_t kTimeout = 12000000;	  // per connect and per read

void
SkipWhitespace(const char*& p, const char* end)
{
	while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r'))
		p++;
}

bool
ReadJsonString(const char*& p, const char* end, BString& out)
{
	out.SetTo("");
	if (p >= end || *p != '"')
		return false;

	p++;
	while (p < end) {
		const char c = *p++;
		if (c == '"')
			return true;

		if (c == '\\') {
			if (p >= end)
				return false;
			const char esc = *p++;
			switch (esc) {
				case 'n':
					out.Append("\n");
					break;
				case 'r':
					out.Append("\r");
					break;
				case 't':
					out.Append("\t");
					break;
				case 'u':
					// Station names are mostly ASCII; skip the code unit
					// rather than pull in a decoder.
					for (int32 i = 0; i < 4 && p < end; i++)
						p++;
					out.Append("?");
					break;
				default:
					out.Append(&esc, 1);
					break;
			}
			continue;
		}

		out.Append(&c, 1);
	}

	return false;
}

// Steps over a value we do not read (numbers, arrays, nested objects).
void
SkipJsonValue(const char*& p, const char* end)
{
	SkipWhitespace(p, end);
	if (p >= end)
		return;

	if (*p == '"') {
		BString ignored;
		ReadJsonString(p, end, ignored);
		return;
	}

	if (*p == '{' || *p == '[') {
		const char open = *p;
		const char close = open == '{' ? '}' : ']';
		int32 depth = 0;
		while (p < end) {
			if (*p == '"') {
				BString ignored;
				ReadJsonString(p, end, ignored);
				continue;
			}
			if (*p == open)
				depth++;
			else if (*p == close) {
				depth--;
				p++;
				if (depth == 0)
					return;
				continue;
			}
			p++;
		}
		return;
	}

	while (p < end && *p != ',' && *p != '}' && *p != ']')
		p++;
}

// Some stations resolve to a playlist file rather than the audio itself; the
// Media Kit cannot decode those, so they would only fail on click.
bool
IsPlaylistUrl(const BString& url)
{
	static const char* const kSuffixes[] = {
		".pls", ".m3u", ".m3u8", ".xspf", ".asx", NULL
	};

	for (int32 i = 0; kSuffixes[i] != NULL; i++) {
		if (url.EndsWith(kSuffixes[i], true))
			return true;
	}

	return false;
}

// "First tag" keeps the detail line short.
void
SetDetail(RadioBrowser::Station& station, const BString& country,
	const BString& tags)
{
	BString detail;
	if (country.Length() > 0)
		detail << country;

	if (tags.Length() > 0) {
		BString first(tags);
		const int32 comma = first.FindFirst(",");
		if (comma > 0)
			first.Truncate(comma);
		first.Trim();
		if (first.Length() > 0) {
			if (detail.Length() > 0)
				detail << "  ·  ";
			detail << first;
		}
	}

	station.detail = detail;
}

// Some servers answer HTTP/1.1 with chunked framing even when asked to close.
bool
DecodeChunked(const BString& input, BString& output)
{
	const char* p = input.String();
	const char* end = p + input.Length();
	output.SetTo("");

	while (p < end) {
		char* stop = NULL;
		const long size = strtol(p, &stop, 16);
		if (stop == NULL || stop <= p || size < 0)
			return false;

		p = stop;
		if (p + 2 <= end && p[0] == '\r' && p[1] == '\n')
			p += 2;

		if (size == 0)
			return true;

		if (size > end - p)
			return false;

		output.Append(p, (int32)size);
		p += size;

		if (p + 2 <= end && p[0] == '\r' && p[1] == '\n')
			p += 2;
	}

	return false;
}

// Percent-encodes a station name for the directory's search endpoint: the
// request path is built by hand, so nothing may escape into it.
BString
EscapeQuery(const BString& text)
{
	static const char* const kHex = "0123456789ABCDEF";
	BString out;
	char piece[4];
	for (int32 i = 0; i < text.Length(); i++) {
		const uint8 c = (uint8)text.ByteAt(i);
		const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
			|| (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.';
		if (plain) {
			piece[0] = (char)c;
			out.Append(piece, 1);
		} else {
			piece[0] = '%';
			piece[1] = kHex[(c >> 4) & 0x0F];
			piece[2] = kHex[c & 0x0F];
			out.Append(piece, 3);
		}
	}
	return out;
}

BString
LowercaseHeader(const BString& headers, const char* name)
{
	BString lower(headers);
	lower.ToLower();

	BString needle("\r\n");
	needle << name;
	needle << ":";

	const int32 at = lower.FindFirst(needle.String());
	if (at < 0)
		return BString();

	const int32 start = at + needle.Length();
	int32 stop = lower.FindFirst("\r\n", start);
	if (stop < 0)
		stop = headers.Length();

	BString value(headers.String() + start, stop - start);
	value.Trim();
	return value;
}

} // namespace

RadioBrowser::RadioBrowser()
	:
	fThread(0),
	fStop(false),
	fFetchRequested(false),
	fState(kIdle)
{
	pthread_mutex_init(&fLock, NULL);
	if (pthread_create(&fThread, NULL, &RadioBrowser::_Entry, this) != 0)
		fThread = 0;
}

RadioBrowser::~RadioBrowser()
{
	fStop = true;
	if (fThread != 0)
		pthread_join(fThread, NULL);
	pthread_mutex_destroy(&fLock);
}

void
RadioBrowser::Fetch()
{
	pthread_mutex_lock(&fLock);
	fQuery.SetTo("");
	pthread_mutex_unlock(&fLock);
	fFetchRequested = true;
}

void
RadioBrowser::Search(const BString& query)
{
	pthread_mutex_lock(&fLock);
	fQuery = query;
	pthread_mutex_unlock(&fLock);
	fFetchRequested = true;
}

BString
RadioBrowser::Query() const
{
	BString result;
	pthread_mutex_lock(&fLock);
	result = fQuery;
	pthread_mutex_unlock(&fLock);
	return result;
}

BString
RadioBrowser::Error() const
{
	BString result;
	pthread_mutex_lock(&fLock);
	result = fError;
	pthread_mutex_unlock(&fLock);
	return result;
}

int32
RadioBrowser::Count() const
{
	pthread_mutex_lock(&fLock);
	const int32 count = (int32)fStations.size();
	pthread_mutex_unlock(&fLock);
	return count;
}

RadioBrowser::Station
RadioBrowser::At(int32 index) const
{
	Station result;
	pthread_mutex_lock(&fLock);
	if (index >= 0 && index < (int32)fStations.size())
		result = fStations[index];
	pthread_mutex_unlock(&fLock);
	return result;
}

void
RadioBrowser::NoteClick(const BString& uuid)
{
	if (uuid.Length() == 0)
		return;
	pthread_mutex_lock(&fLock);
	fPendingClick = uuid;
	pthread_mutex_unlock(&fLock);
}

void*
RadioBrowser::_Entry(void* self)
{
	static_cast<RadioBrowser*>(self)->_Run();
	return NULL;
}

void
RadioBrowser::_Run()
{
	while (!fStop.load()) {
		if (fFetchRequested.exchange(false)) {
			fState = kLoading;
			int32 stations = 0;
			try {
                if (!_FetchOnce(stations)) { fState = kFailed; fprintf(stderr,"[radio] search failed: %s\n",Error().String()); }
                else { fState = kReady; fprintf(stderr,"[radio] search complete: %d stations\n",int(stations)); }
            } catch (...) { _SetError("DIRECTORY REQUEST FAILED"); fState=kFailed; fprintf(stderr,"[radio] worker exception\n"); }
		}

		BString click;
		pthread_mutex_lock(&fLock);
		click = fPendingClick;
		fPendingClick.SetTo("");
		pthread_mutex_unlock(&fLock);
		if (click.Length() > 0) { try { _SendClick(click); } catch (...) { fprintf(stderr,"[radio] click reporting failed\n"); } }

		snooze(150000);
	}
}

void
RadioBrowser::_SetError(const char* text)
{
	pthread_mutex_lock(&fLock);
	fError.SetTo(text);
	pthread_mutex_unlock(&fLock);
}

bool
RadioBrowser::_FetchOnce(int32& stationCount)
{
	static const char* const kServers[] = {
		kPrimaryServer, kFallbackServer, kSecondFallbackServer, NULL
	};

	BString path;
	pthread_mutex_lock(&fLock);
	const BString query = fQuery;
	pthread_mutex_unlock(&fLock);

	if (query.Length() > 0) {
		const BString escaped = EscapeQuery(query);
		path.SetToFormat("/json/stations/byname/%s?hidebroken=true&limit=60"
			"&order=clickcount&reverse=true", escaped.String());
	} else {
		path = kQuery;
	}

	for (int32 i = 0; kServers[i] != NULL; i++) {
		// HTTPS first, then plain HTTP. HTTPS is preferable, but a system
		// with a stale certificate store would otherwise fail outright.
		for (int32 pass = 0; pass < 2 && !fStop.load(); pass++) {
			BString base(pass == 0 ? "https://" : "http://");
			base << kServers[i];
			base << path;

			BString body;
			if (_HttpGet(base, body, 0)) {
				_Parse(body.String(), body.Length());
				pthread_mutex_lock(&fLock);
				stationCount = (int32)fStations.size();
				pthread_mutex_unlock(&fLock);
				_SetError("");
				// An empty list is an answer, not a failure: a search that
				// matches nothing has to say so instead of blaming the host.
				return true;
			}
		}
	}

	return false;
}

bool
RadioBrowser::_HttpGet(const BString& urlString, BString& body, int32 hop)
{
	if (hop > 3) {
		_SetError("TOO MANY REDIRECTS");
		return false;
	}

	BUrl url(urlString.String(), false);
	if (!url.IsValid() || !url.HasHost()) {
		_SetError("BAD DIRECTORY URL");
		return false;
	}

	// Every failure names the scheme and host, so the tab can show which
	// step broke: DNS, TLS, the connection, or the answer itself.
	auto fail = [&](const char* text) {
		BString message(url.Protocol());
		message << "://" << url.Host() << " - " << text;
		_SetError(message.String());
		return false;
	};

	const bool tls = url.Protocol().ICompare("https") == 0;
	const uint16 port = url.HasPort() ? (uint16)url.Port() : (tls ? 443 : 80);

	BNetworkAddress address(url.Host().String(), port);
	if (address.InitCheck() != B_OK)
		return fail("CAN'T RESOLVE HOST");

	BSecureSocket* secure = NULL;
	BSocket* plain = NULL;
	if (tls) {
		secure = new BSecureSocket(address, kTimeout);
		if (secure->InitCheck() != B_OK) {
			delete secure;
			return fail("TLS CONNECTION FAILED");
		}
	} else {
		plain = new BSocket(address, kTimeout);
		if (plain->InitCheck() != B_OK) {
			delete plain;
			return fail("CONNECTION FAILED");
		}
	}

	// Request.
	BString target(url.Path().Length() > 0 ? url.Path() : BString("/"));
	if (url.HasRequest()) {
		target << "?" << url.Request();
	}

	BString host(url.Host());
	if (url.HasPort()) {
		BString portText;
		portText.SetToFormat(":%d", (int)port);
		host << portText;
	}

	BString request("GET ");
	request << target;
	request << " HTTP/1.1\r\nHost: " << host;
	request << "\r\nUser-Agent: Bee-Side-Player/0.9.12 (Haiku)\r\n";
	request << "Accept: application/json\r\n";
	request << "Accept-Encoding: identity\r\n";
	request << "Connection: close\r\n\r\n";

	const char* data = request.String();
	size_t remaining = request.Length();
	bool ok = true;
	while (remaining > 0) {
		const ssize_t written = tls ? secure->Write(data, remaining)
									: plain->Write(data, remaining);
		if (written <= 0) {
			ok = false;
			break;
		}
		data += written;
		remaining -= (size_t)written;
	}

	if (!ok) {
		delete secure;
		delete plain;
		return fail("REQUEST FAILED");
	}

	// Headers, then the body.
	BString raw;
	char buffer[2048];
	bool headersDone = false;
	int32 headerEnd = -1;

	while (!headersDone && raw.Length() < 32768) {
		const ssize_t bytes = tls ? secure->Read(buffer, sizeof(buffer))
								  : plain->Read(buffer, sizeof(buffer));
		if (bytes <= 0)
			break;
		raw.Append(buffer, (int32)bytes);
		headerEnd = raw.FindFirst("\r\n\r\n");
		if (headerEnd >= 0)
			headersDone = true;
	}

	if (!headersDone) {
		delete secure;
		delete plain;
		return fail("NO ANSWER");
	}

	const BString headers(raw.String(), headerEnd);
	const int32 bodyStart = headerEnd + 4;

	const int32 space = headers.FindFirst(" ");
	int32 status = 0;
	if (space > 0) {
		BString code(headers.String() + space + 1, 3);
		status = atoi(code.String());
	}

	if (status == 301 || status == 302 || status == 303 || status == 307
		|| status == 308) {
		const BString location = LowercaseHeader(headers, "location");
		delete secure;
		delete plain;
		if (location.Length() == 0)
			return fail("REDIRECT WITHOUT TARGET");
		BString next(location);
		if (next.FindFirst("://") < 0) {
			BString absolute;
			absolute << "https://" << url.Host() << next;
			next = absolute;
		}
		return _HttpGet(next, body, hop + 1);
	}

	if (status != 200) {
		delete secure;
		delete plain;
		BString message;
		message.SetToFormat("HTTP %d", (int)status);
		return fail(message.String());
	}

	body.SetTo(raw.String() + bodyStart, raw.Length() - bodyStart);

	const BString lengthText = LowercaseHeader(headers, "content-length");
	if (lengthText.Length() > 0) {
		const int32 wanted = atoi(lengthText.String());
		while (!fStop.load() && wanted > 0 && body.Length() < wanted && body.Length() < 4194304) {
			const ssize_t bytes = tls ? secure->Read(buffer, sizeof(buffer))
									  : plain->Read(buffer, sizeof(buffer));
			if (bytes <= 0)
				break;
			body.Append(buffer, (int32)bytes);
		}
	} else {
		while (!fStop.load() && body.Length() < 4194304) {
			const ssize_t bytes = tls ? secure->Read(buffer, sizeof(buffer))
									  : plain->Read(buffer, sizeof(buffer));
			if (bytes <= 0)
				break;
			body.Append(buffer, (int32)bytes);
		}
	}

	delete secure;
	delete plain;

	if(fStop.load()) return false;
 if(body.Length()>=4194304) return fail("DIRECTORY RESPONSE TOO LARGE");
 if(lengthText.Length()>0 && atoi(lengthText.String())!=body.Length()) return fail("INCOMPLETE DIRECTORY RESPONSE");
 const BString transfer = LowercaseHeader(headers, "transfer-encoding");
	if (transfer.FindFirst("chunked") >= 0) {
		BString decoded;
		if (!DecodeChunked(body, decoded)) return fail("INVALID CHUNKED RESPONSE");
 body=decoded;
	}

	if (body.Length() == 0)
		return fail("EMPTY ANSWER");

	body.Trim();
 if (body.Length()==0 || body.ByteAt(0) != '[' || body.ByteAt(body.Length()-1)!=']')
		return fail("UNEXPECTED ANSWER");

	return true;
}

void
RadioBrowser::_Parse(const char* json, size_t length)
{
	const char* p = json;
	const char* end = json + length;

	std::vector<Station> parsed;

	while (p < end) {
		if (*p != '{') {
			p++;
			continue;
		}
		p++;	// inside one station object

		Station station;
		BString country;
		BString tags;

		while (p < end) {
			SkipWhitespace(p, end);
			if (p >= end)
				break;
			if (*p == '}') {
				p++;
				break;
			}
			if (*p == ',') {
				p++;
				continue;
			}

			BString key;
			if (!ReadJsonString(p, end, key)) {
				if(p < end) p++;
				continue;
			}

			SkipWhitespace(p, end);
			if (p >= end || *p != ':')
				continue;
			p++;
			SkipWhitespace(p, end);

			if (p < end && *p == '"') {
				BString value;
				ReadJsonString(p, end, value);
				if (key == "name")
					station.name = value;
				else if (key == "url_resolved")
					station.url = value;
				else if (key == "countrycode")
					country = value;
				else if (key == "tags")
					tags = value;
				else if (key == "stationuuid")
					station.uuid = value;
			} else {
				SkipJsonValue(p, end);
			}
		}

		if (station.name.Length() > 0 && station.url.Length() > 0
			&& !IsPlaylistUrl(station.url)) {
			SetDetail(station, country, tags);
			parsed.push_back(station);
		}
	}

	pthread_mutex_lock(&fLock);
	fStations.swap(parsed);
	pthread_mutex_unlock(&fLock);
}

void
RadioBrowser::_SendClick(const BString& uuid)
{
	BString url("https://");
	url << kPrimaryServer << "/json/url/" << uuid;
	BString body;
	_HttpGet(url, body, 0);
}
