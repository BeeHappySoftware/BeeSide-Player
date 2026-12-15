#pragma once
#include "StubBe.h"
class BPath;
class BEntry { public: BEntry(const entry_ref*, bool=false); status_t GetPath(BPath*) const; };
