/* Minimal stand-in for Haiku's <HttpResult.h>. */
#ifndef BEATADDICT_STUB_HTTP_RESULT_H
#define BEATADDICT_STUB_HTTP_RESULT_H

#include <HttpHeaders.h>
#include <UrlResult.h>

namespace BPrivate {
namespace Network {

class BHttpResult : public BUrlResult {
public:
	int16 StatusCode() const;
	const char* StatusText() const;
	const BHttpHeaders& Headers() const;
	off_t Length() const;
};

} // namespace Network
} // namespace BPrivate

#endif
