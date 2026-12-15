/* Minimal stand-in for Haiku's <NetworkRequest.h>. */
#ifndef BEATADDICT_STUB_NETWORK_REQUEST_H
#define BEATADDICT_STUB_NETWORK_REQUEST_H

#include <OS.h>
#include <SupportDefs.h>
#include <UrlResult.h>

namespace BPrivate {
namespace Network {

class BUrlRequest {
public:
	virtual ~BUrlRequest();

	virtual thread_id Run();
	virtual status_t Stop();
	virtual const BUrlResult& Result() const;
};

class BNetworkRequest : public BUrlRequest {
};

} // namespace Network
} // namespace BPrivate

#endif
