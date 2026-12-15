/* Minimal stand-in for Haiku's <UrlResult.h>: only what the app touches. */
#ifndef BEATADDICT_STUB_URL_RESULT_H
#define BEATADDICT_STUB_URL_RESULT_H

#include <SupportDefs.h>

namespace BPrivate {
namespace Network {

class BUrlResult {
public:
	virtual ~BUrlResult();
};

} // namespace Network
} // namespace BPrivate

#endif
