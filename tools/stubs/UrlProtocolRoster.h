/* Minimal stand-in for Haiku's <UrlProtocolRoster.h>. */
#ifndef BEATADDICT_STUB_URL_PROTOCOL_ROSTER_H
#define BEATADDICT_STUB_URL_PROTOCOL_ROSTER_H

#include <SupportDefs.h>

class BDataIO;
class BUrl;

namespace BPrivate {
namespace Network {

class BUrlContext;
class BUrlProtocolListener;
class BUrlRequest;

class BUrlProtocolRoster {
public:
	static BUrlRequest* MakeRequest(const BUrl& url, BDataIO* output,
		BUrlProtocolListener* listener = NULL, BUrlContext* context = NULL);
};

} // namespace Network
} // namespace BPrivate

#endif
