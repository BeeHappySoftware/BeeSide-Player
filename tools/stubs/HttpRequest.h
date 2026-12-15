/* Minimal stand-in for Haiku's <HttpRequest.h> (net services, not v2). */
#ifndef BEATADDICT_STUB_HTTP_REQUEST_H
#define BEATADDICT_STUB_HTTP_REQUEST_H

#include <HttpHeaders.h>
#include <NetworkRequest.h>

class BUrl;
class BString;

namespace BPrivate {
namespace Network {

class BHttpRequest : public BNetworkRequest {
public:
	explicit BHttpRequest(const BUrl& url);

	void SetFollowLocation(bool follow);
	void SetMaxRedirections(int8 maxRedirections);
	void SetStopOnError(bool stop);
	void SetUserAgent(const BString& agent);
	void AdoptHeaders(BHttpHeaders* headers);
};

} // namespace Network
} // namespace BPrivate

#endif
