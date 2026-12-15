/*
 * AppSignature.h — the one place the application's MIME signature is written.
 *
 * BApplication registers it and BeeSidePlayer.rdef stamps it into the executable, so
 * both take the name from here rather than repeating the string.
 */

#ifndef BEATADDICT_APP_SIGNATURE_H
#define BEATADDICT_APP_SIGNATURE_H

const char* const kBEataddictSignature = "application/x-vnd.beataddict";

#endif // BEATADDICT_APP_SIGNATURE_H
