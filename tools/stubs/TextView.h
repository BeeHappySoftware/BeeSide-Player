#include "StubBe.h"
class BTextView : public BView { public: BTextView(BRect,const char*,BRect,uint32,uint32); void MakeEditable(bool); void SetText(const char*); };
