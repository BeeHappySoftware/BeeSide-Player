/* Minimal stand-in for Haiku's <HttpHeaders.h>. */
#ifndef BEATADDICT_STUB_HTTP_HEADERS_H
#define BEATADDICT_STUB_HTTP_HEADERS_H

#include <SupportDefs.h>

namespace BPrivate {
namespace Network {

class BHttpHeaders {
public:
	void AddHeader(const char* name, const char* value);
	void AddHeader(const char* name, int32 value);
	const char* operator[](const char* name) const;
};

} // namespace Network
} // namespace BPrivate

#endif
