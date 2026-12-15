/*
 * Settings.h — the little file the radio remembers itself in.
 *
 * Both the view (palette, background) and the window (frame) write to it, so
 * the file handling lives here rather than in either of them: each side reads
 * the message, changes only its own fields, and writes it back.
 */

#ifndef BEATADDICT_SETTINGS_H
#define BEATADDICT_SETTINGS_H

#include <SupportDefs.h>

class BMessage;

namespace Settings {

// Reads ~/config/settings/Audioaddict/settings into message. Returns false when
// nothing readable is stored yet, leaving message untouched.
bool Load(BMessage* message);

// Writes message out, creating the folder on first use. Reports the failure on
// stderr and returns it, so callers can also show it where the user can see it.
status_t Save(const BMessage& message);

} // namespace Settings

#endif // BEATADDICT_SETTINGS_H
