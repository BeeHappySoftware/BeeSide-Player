/*
 * Canvas.h — a tiny software rasterizer used to paint the artwork of the
 * radio into a BGRA buffer. Drawing is expressed in design units and mapped
 * to pixels through a uniform scale, so the cabinet renders crisply at any
 * window size. Independent of the Haiku kits so the preview tool can run it.
 */

#ifndef BEATADDICT_CANVAS_H
#define BEATADDICT_CANVAS_H

#include <stdint.h>

#include "Theme.h"

// Signed distance to a rounded rectangle (negative inside), in pixel units.
float SdRoundRect(const Rect& rect, float radius, float x, float y);
// Turns a signed distance into a 1px antialiased coverage value.
float EdgeCoverage(float distance);

struct Canvas {
	Canvas(uint8_t* pixels, int width, int height, int stride, float scale = 1.0f);

	void SetScale(float scale);
	float Scale() const { return fScale; }
	// Design units -> pixel units.
	Rect Px(const Rect& rect) const;
	Point Px(const Point& point) const;
	float Px(float value) const;

	void blend(int x, int y, const Color& color, float coverage);
	void clear(const Color& color);
	void verticalGradient(const Rect& rect, const Color& top, const Color& bottom);
	void roundRect(const Rect& rect, float radius, const Color& top, const Color& bottom);
	void roundRectSolid(const Rect& rect, float radius, const Color& color);
	void strokeRoundRect(const Rect& rect, float radius, float thickness,
		const Color& color);
	void circle(const Point& center, float radius, const Color& inner,
		const Color& outer, const Point& light);
	void strokeCircle(const Point& center, float radius, float thickness,
		const Color& color);
	void dot(const Point& center, float radius, const Color& color);
	void capsule(const Point& a, const Point& b, float thickness, const Color& color);
	void dotArc(const Point& center, float radius, float startDegrees,
		float sweepDegrees, float thickness, const Color& color, int steps = 128);
	void softEllipse(const Point& center, float rx, float ry, const Color& color,
		float alpha, int steps = 14);

	uint8_t* fData;
	int fWidth;
	int fHeight;
	int fStride;
	float fScale;
};

// Paints the frozen part of the design: backdrop, feet, body, grille, cream
// keys and the black display panel.
void RenderChassis(Canvas& canvas);

// Paints the knob housing, the mint ring, the tan knob and the volume arc.
// The canvas is expected to cover Theme::kKnobHousing in design units.
void RenderKnob(Canvas& canvas, float volume);

#endif // BEATADDICT_CANVAS_H
