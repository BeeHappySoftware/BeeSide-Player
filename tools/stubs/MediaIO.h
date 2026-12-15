/* Minimal stand-in for Haiku's private <MediaIO.h> (headers/private/media/
 * experimental): values and signatures mirror the real header. */
#ifndef BEATADDICT_STUB_MEDIA_IO_H
#define BEATADDICT_STUB_MEDIA_IO_H

#include "DataIO.h"

enum media_io_flags {
	B_MEDIA_STREAMING	= 0x00000001,
	B_MEDIA_MUTABLE_SIZE	= 0x00000002,
	B_MEDIA_SEEK_FORWARD	= 0x00000004,
	B_MEDIA_SEEK_BACKWARD	= 0x00000008,
	B_MEDIA_SEEKABLE	= B_MEDIA_SEEK_BACKWARD | B_MEDIA_SEEK_FORWARD
};

class BMediaIO : public BPositionIO {
public:
	BMediaIO();
	virtual ~BMediaIO();

	virtual void GetFlags(int32* flags) const = 0;
};

#endif
