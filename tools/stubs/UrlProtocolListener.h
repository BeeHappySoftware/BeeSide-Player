/* Minimal stand-in for Haiku's <UrlProtocolListener.h>. */
#ifndef BEATADDICT_STUB_URL_PROTOCOL_LISTENER_H
#define BEATADDICT_STUB_URL_PROTOCOL_LISTENER_H

#include <SupportDefs.h>

namespace BPrivate {
namespace Network {

class BUrlRequest;

enum BUrlProtocolDebugMessage {
	B_URL_PROTOCOL_DEBUG_TEXT,
	B_URL_PROTOCOL_DEBUG_ERROR,
	B_URL_PROTOCOL_DEBUG_HEADER_IN,
	B_URL_PROTOCOL_DEBUG_HEADER_OUT,
	B_URL_PROTOCOL_DEBUG_TRANSFER_IN,
	B_URL_PROTOCOL_DEBUG_TRANSFER_OUT
};

class BUrlProtocolListener {
public:
	virtual ~BUrlProtocolListener();

	virtual void HeadersReceived(BUrlRequest* caller);
	virtual void RequestCompleted(BUrlRequest* caller, bool success);
	virtual void DebugMessage(BUrlRequest* caller, BUrlProtocolDebugMessage type,
		const char* text);
};

} // namespace Network
} // namespace BPrivate

#endif
