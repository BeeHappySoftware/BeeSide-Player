/*
 * Theme.h — geometry and palette for the BEataddict radio.
 *
 * Deliberately free of any Haiku/BeOS headers so the same layout code can be
 * rendered by the preview tool on a host machine as well as by the app.
 */

#ifndef BEATADDICT_THEME_H
#define BEATADDICT_THEME_H

#include <stdint.h>

struct Point {
	constexpr Point() : x(0), y(0) {}
	constexpr Point(float x_, float y_) : x(x_), y(y_) {}
	float x;
	float y;
};

struct Rect {
	constexpr Rect() : left(0), top(0), right(0), bottom(0) {}
	constexpr Rect(float l, float t, float r, float b)
		: left(l), top(t), right(r), bottom(b) {}
	float left;
	float top;
	float right;
	float bottom;
	float Width() const { return right - left; }
	float Height() const { return bottom - top; }
	Point Center() const { return Point((left + right) / 2, (top + bottom) / 2); }
	Rect Inset(float d) const { return Rect(left + d, top + d, right - d, bottom - d); }
	bool Contains(const Point& point) const
	{
		return point.x >= left && point.x <= right && point.y >= top
			&& point.y <= bottom;
	}
};

struct Color {
	constexpr Color() : r(0), g(0), b(0), a(1) {}
	constexpr Color(float r_, float g_, float b_, float a_ = 1.0f)
		: r(r_), g(g_), b(b_), a(a_) {}
	float r;
	float g;
	float b;
	float a;
};

constexpr Color Hex(uint32_t value, float alpha = 1.0f)
{
	return Color(((value >> 16) & 0xFF) / 255.0f, ((value >> 8) & 0xFF) / 255.0f,
		(value & 0xFF) / 255.0f, alpha);
}

namespace Theme {

// --------------------------------------------------------------- window ---
inline constexpr float kWindowWidth = 812.0f;
inline constexpr float kWindowHeight = 470.0f;

// --------------------------------------------------------------- device ---
inline constexpr Rect kBody(16.0f, 22.0f, 796.0f, 428.0f);
inline constexpr float kBodyRadius = 46.0f;

inline constexpr Rect kGrille(34.0f, 40.0f, 508.0f, 410.0f);
inline constexpr float kGrilleRadius = 26.0f;

inline constexpr Rect kDisplay(520.0f, 40.0f, 782.0f, 194.0f);
inline constexpr float kDisplayRadius = 22.0f;

// Transport and power keys flank the dial.
inline constexpr Rect kKeyPlay(520.0f, 206.0f, 568.0f, 304.0f);
inline constexpr Rect kKeyPower(520.0f, 312.0f, 568.0f, 410.0f);
inline constexpr Rect kKeyPrevious(734.0f, 206.0f, 782.0f, 304.0f);
inline constexpr Rect kKeyNext(734.0f, 312.0f, 782.0f, 410.0f);
inline constexpr float kKeyRadius = 12.0f;

// The speaker is the cabinet's face: the controls beside it are kept narrow
// so the grille gets the room.
inline constexpr Rect kKnobHousing(576.0f, 226.0f, 726.0f, 392.0f);
inline constexpr float kHousingRadius = 16.0f;
inline constexpr Point kKnobCenter(651.0f, 309.0f);
inline constexpr float kKnobRadius = 40.0f;
inline constexpr float kKnobRing = 6.0f;
inline constexpr float kArcRadius = 52.0f;
inline constexpr float kArcWidth = 4.0f;

inline constexpr Rect kFeetLeft(88.0f, 414.0f, 148.0f, 446.0f);
inline constexpr Rect kFeetRight(664.0f, 414.0f, 724.0f, 446.0f);

// The window is freely resizable; everything scales from this design size.
inline constexpr float kMinScale = 0.45f;
inline constexpr float kMaxScale = 2.20f;

// Resize ribs sit on the page at the window's bottom-right corner, clear of
// the cabinet and its keys.
inline constexpr Rect kGrip(766.0f, 432.0f, 812.0f, 470.0f);

// display content area
inline constexpr Rect kProgress(536.0f, 178.0f, 766.0f, 183.0f);
inline constexpr float kLcdPad = 16.0f;

// ---------------------------------------------------------------- colors ---
// These are variables, not constants: the settings compartment restyles the
// radio at run time, and every drawing site already names them directly. The
// values below are the SAGE palette, which SetPalette() also restores.
inline Color kBodyTop = Hex(0xD6DFD4);
inline Color kBodyMid = Hex(0xC6D2C6);
inline Color kBodyBottom = Hex(0xADBEB1);

inline Color kFootTop = Hex(0xA9BBAF);
inline Color kFootBottom = Hex(0x8FA496);

inline Color kGrilleTop = Hex(0x2D4B46);
inline Color kGrilleBottom = Hex(0x152B28);
inline Color kDot = Hex(0xA9C7BA);

inline Color kCreamTop = Hex(0xF1E7D0);
inline Color kCreamBottom = Hex(0xDBCBA7);
inline Color kCreamEdge = Hex(0xBFAF8C);
inline Color kInk = Hex(0x6D6147);

inline Color kTanLight = Hex(0xE4D0AC);
inline Color kTanDark = Hex(0xB1946A);
inline Color kRingLight = Hex(0xC8DCD0);
inline Color kRingDark = Hex(0x9EB6A8);

inline Color kLcdTop = Hex(0x121C1A);
inline Color kLcdBottom = Hex(0x040807);
inline Color kLcdText = Hex(0xD9ECE1);
inline Color kLcdDim = Hex(0xA6C6B9);
inline Color kAccent = Hex(0x9FD8C2);
inline Color kArcTrack = Hex(0xD3C4A2);

// The compartment hidden behind the speaker grille.
inline Color kPanelTop = Hex(0x1A2724);
inline Color kPanelBottom = Hex(0x0A1210);
inline Color kPanelText = Hex(0xCFE3D8);
inline Color kPanelDim = Hex(0xAAC3B8);
inline Color kGripInk = Hex(0x7C9187);

inline constexpr int kPaletteCount = 5;
// Independent of the colour palette: geometry remains shared by every style.
inline int kCabinetStyle = 0;
inline constexpr int kCabinetCount = 3;
inline const char* CabinetName(int style) {
 switch(style) {case 1:return "Walnut Heritage";case 2:return "Vintage Traveller";default:return "Original Classic";}
}
inline constexpr Rect kHertzArea(310, 300, 510, 448);
inline constexpr float kHertzBaseline = 446.f;
inline const char* HertzModeName(int mode) {
 switch(mode){case 1:return "Companion";case 2:return "Hidden";default:return "Occasional";}
}


inline const char*
PaletteName(int palette)
{
	switch (palette) {
		case 1:
			return "IVORY";
		case 2:
			return "NIGHT";
 case 3:return "DUCK EGG";
 case 4:return "CLARET";
		default:
			return "SAGE";
	}
}

// Repaints every colour at once, so no preset can inherit a stray hue from the
// one shown before it.
inline void
SetPalette(int palette)
{
	if (palette == 1) {
		// Warm bone cabinet, oxblood-free and optimistic: a sixties portable.
		kBodyTop = Hex(0xF1E7D3);
		kBodyMid = Hex(0xE5D7BD);
		kBodyBottom = Hex(0xCEBC9D);
		kFootTop = Hex(0xC7B495);
		kFootBottom = Hex(0xA99476);
		kGrilleTop = Hex(0x3B3229);
		kGrilleBottom = Hex(0x1D1813);
		kDot = Hex(0xD8C7A6);
		kCreamTop = Hex(0xFBF3E2);
		kCreamBottom = Hex(0xE7D8BA);
		kCreamEdge = Hex(0xC9B694);
		kInk = Hex(0x6A5B43);
		kTanLight = Hex(0xE8CFA2);
		kTanDark = Hex(0xB8935E);
		kRingLight = Hex(0xEFE2C8);
		kRingDark = Hex(0xCBB794);
		kLcdTop = Hex(0x1A1611);
		kLcdBottom = Hex(0x070605);
		kLcdText = Hex(0xF0E4CB);
		kLcdDim = Hex(0xC6B492);
		kAccent = Hex(0xE2B25C);
		kArcTrack = Hex(0xCBB894);
		kPanelTop = Hex(0x241D16);
		kPanelBottom = Hex(0x120E0A);
		kPanelText = Hex(0xEDE0C6);
		kPanelDim = Hex(0xC8B99A);
		kGripInk = Hex(0x8C7E66);
	} else if (palette == 2) {
		// Charcoal cabinet, cream keys, amber dial: a radio for late nights.
		kBodyTop = Hex(0x3A4145);
		kBodyMid = Hex(0x2E3538);
		kBodyBottom = Hex(0x1E2426);
		kFootTop = Hex(0x272D2F);
		kFootBottom = Hex(0x171B1D);
		kGrilleTop = Hex(0x14191B);
		kGrilleBottom = Hex(0x080B0C);
		kDot = Hex(0x7F8F8A);
		kCreamTop = Hex(0xE6DAC2);
		kCreamBottom = Hex(0xC9B994);
		kCreamEdge = Hex(0xA9987A);
		kInk = Hex(0x5A4E3C);
		kTanLight = Hex(0xD9BE8C);
		kTanDark = Hex(0x9C7C4C);
		kRingLight = Hex(0x8FA39B);
		kRingDark = Hex(0x5F7370);
		kLcdTop = Hex(0x14100A);
		kLcdBottom = Hex(0x050403);
		kLcdText = Hex(0xF2C979);
		kLcdDim = Hex(0xE0C489);
		kAccent = Hex(0xF0B45A);
		kArcTrack = Hex(0x6E6A5C);
		kPanelTop = Hex(0x161B1D);
		kPanelBottom = Hex(0x090C0D);
		kPanelText = Hex(0xDCE6E0);
		kPanelDim = Hex(0xB0C4BB);
		kGripInk = Hex(0x6E7F79);
	} else {
		// The original sage-and-cream radio.
		kBodyTop = Hex(0xD6DFD4);
		kBodyMid = Hex(0xC6D2C6);
		kBodyBottom = Hex(0xADBEB1);
		kFootTop = Hex(0xA9BBAF);
		kFootBottom = Hex(0x8FA496);
		kGrilleTop = Hex(0x2D4B46);
		kGrilleBottom = Hex(0x152B28);
		kDot = Hex(0xA9C7BA);
		kCreamTop = Hex(0xF1E7D0);
		kCreamBottom = Hex(0xDBCBA7);
		kCreamEdge = Hex(0xBFAF8C);
		kInk = Hex(0x6D6147);
		kTanLight = Hex(0xE4D0AC);
		kTanDark = Hex(0xB1946A);
		kRingLight = Hex(0xC8DCD0);
		kRingDark = Hex(0x9EB6A8);
		kLcdTop = Hex(0x121C1A);
		kLcdBottom = Hex(0x040807);
		kLcdText = Hex(0xD9ECE1);
		kLcdDim = Hex(0xA6C6B9);
		kAccent = Hex(0x9FD8C2);
		kArcTrack = Hex(0xD3C4A2);
		kPanelTop = Hex(0x1A2724);
		kPanelBottom = Hex(0x0A1210);
		kPanelText = Hex(0xCFE3D8);
		kPanelDim = Hex(0xAAC3B8);
		kGripInk = Hex(0x7C9187);
	}
 if(palette==3){kBodyTop=Hex(0xD3E7EA);kBodyMid=Hex(0xB5D2D8);kBodyBottom=Hex(0x86AEBB);kFootTop=Hex(0x9DBFC8);kFootBottom=Hex(0x7899A7);kGrilleTop=Hex(0x294753);kGrilleBottom=Hex(0x132931);kDot=Hex(0xA4CDD6);kPanelTop=Hex(0x1A3038);kPanelBottom=Hex(0x0A191F);kAccent=Hex(0xA8DDE6);}
 if(palette==4){kBodyTop=Hex(0x9C5860);kBodyMid=Hex(0x803D49);kBodyBottom=Hex(0x572832);kFootTop=Hex(0x73353F);kFootBottom=Hex(0x48212A);kGrilleTop=Hex(0x42292B);kGrilleBottom=Hex(0x211417);kDot=Hex(0xD4B5A0);kPanelTop=Hex(0x352124);kPanelBottom=Hex(0x170E10);kAccent=Hex(0xF0C8A0);kPanelText=Hex(0xF2DED0);kPanelDim=Hex(0xC5A99F);}
}

} // namespace Theme

#endif // BEATADDICT_THEME_H
