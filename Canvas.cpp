#include "Canvas.h"

#include <math.h>
#include <string.h>

namespace {

inline float Clamp(float value, float low, float high)
{
	return value < low ? low : (value > high ? high : value);
}

inline float Saturate(float value)
{
	return Clamp(value, 0.0f, 1.0f);
}

inline Color Mix(const Color& a, const Color& b, float t)
{
	t = Saturate(t);
	return Color(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
		a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t);
}

inline float SdSegment(float px, float py, const Point& a, const Point& b)
{
	const float vx = b.x - a.x;
	const float vy = b.y - a.y;
	const float wx = px - a.x;
	const float wy = py - a.y;
	const float lengthSquared = vx * vx + vy * vy;
	float t = 0.0f;
	if (lengthSquared > 0.0f)
		t = Clamp((wx * vx + wy * vy) / lengthSquared, 0.0f, 1.0f);
	const float dx = wx - vx * t;
	const float dy = wy - vy * t;
	return sqrtf(dx * dx + dy * dy);
}

// The transport keys are painted by the view, not baked here: their glyphs
// change with the player's state.

void DrawCreamKey(Canvas& canvas, const Rect& rect, float radius)
{
	// Borderless by design: the key is defined by its tone, never by a line.
	canvas.roundRect(rect, radius, Theme::kCreamTop, Theme::kCreamBottom);
	canvas.strokeRoundRect(rect.Inset(2.0f), radius - 2.0f, 1.3f, Color(1, 1, 1, 0.20f));
 if(Theme::kCabinetStyle!=0)canvas.strokeRoundRect(rect.Inset(0.7f),radius-.7f,1.4f,Theme::kCabinetStyle==1?Hex(0xBA9560):Hex(0xC0C2C0));
}

void DrawHousing(Canvas& canvas, float radius)
{
	const Rect rect(0.5f, 0.5f, Theme::kKnobHousing.Width() - 0.5f,
		Theme::kKnobHousing.Height() - 0.5f);
	canvas.roundRect(rect, radius, Theme::kCreamTop, Theme::kCreamBottom);
	canvas.strokeRoundRect(rect.Inset(2.0f), radius - 2.0f, 1.3f, Color(1, 1, 1, 0.20f));
 if(Theme::kCabinetStyle!=0)canvas.strokeRoundRect(rect.Inset(0.7f),radius-.7f,1.4f,Theme::kCabinetStyle==1?Hex(0xBA9560):Hex(0xC0C2C0));
}

} // namespace

float SdRoundRect(const Rect& rect, float radius, float x, float y)
{
	const float halfWidth = rect.Width() * 0.5f;
	const float halfHeight = rect.Height() * 0.5f;
	const float centerX = rect.left + halfWidth;
	const float centerY = rect.top + halfHeight;
	const float innerX = halfWidth - radius;
	const float innerY = halfHeight - radius;
	const float dx = fabsf(x - centerX) - innerX;
	const float dy = fabsf(y - centerY) - innerY;
	const float ox = fmaxf(dx, 0.0f);
	const float oy = fmaxf(dy, 0.0f);
	return sqrtf(ox * ox + oy * oy) + fminf(fmaxf(dx, dy), 0.0f) - radius;
}

float EdgeCoverage(float distance)
{
	return Saturate(0.5f - distance);
}

Canvas::Canvas(uint8_t* pixels, int width, int height, int stride, float scale)
	:
	fData(pixels),
	fWidth(width),
	fHeight(height),
	fStride(stride),
	fScale(scale > 0.01f ? scale : 1.0f)
{
}

void Canvas::SetScale(float scale)
{
	fScale = scale > 0.01f ? scale : 1.0f;
}

Rect Canvas::Px(const Rect& rect) const
{
	return Rect(rect.left * fScale, rect.top * fScale, rect.right * fScale,
		rect.bottom * fScale);
}

Point Canvas::Px(const Point& point) const
{
	return Point(point.x * fScale, point.y * fScale);
}

float Canvas::Px(float value) const
{
	return value * fScale;
}

void Canvas::blend(int x, int y, const Color& color, float coverage)
{
	if (x < 0 || y < 0 || x >= fWidth || y >= fHeight)
		return;
	const float alpha = color.a * Saturate(coverage);
	if (alpha <= 0.0f)
		return;

	uint8_t* pixel = fData + (size_t)y * fStride + (size_t)x * 4;
	const float keep = 1.0f - alpha;
	pixel[0] = (uint8_t)(color.b * 255.0f * alpha + pixel[0] * keep + 0.5f);
	pixel[1] = (uint8_t)(color.g * 255.0f * alpha + pixel[1] * keep + 0.5f);
	pixel[2] = (uint8_t)(color.r * 255.0f * alpha + pixel[2] * keep + 0.5f);
	pixel[3] = 255;
}

void Canvas::clear(const Color& color)
{
	for (int y = 0; y < fHeight; y++) {
		uint8_t* row = fData + (size_t)y * fStride;
		for (int x = 0; x < fWidth; x++) {
			row[x * 4 + 0] = (uint8_t)(color.b * 255.0f + 0.5f);
			row[x * 4 + 1] = (uint8_t)(color.g * 255.0f + 0.5f);
			row[x * 4 + 2] = (uint8_t)(color.r * 255.0f + 0.5f);
			// Honour the requested alpha: the chassis is cleared transparent and
			// only the cabinet is painted, so forcing this opaque here gave the
			// window a black page that covered everything drawn behind it.
			row[x * 4 + 3] = (uint8_t)(color.a * 255.0f + 0.5f);
		}
	}
}

void Canvas::verticalGradient(const Rect& designRect, const Color& top,
	const Color& bottom)
{
	const Rect rect = Px(designRect);
	const int y0 = (int)floorf(rect.top);
	const int y1 = (int)ceilf(rect.bottom);
	const int x0 = (int)floorf(rect.left);
	const int x1 = (int)ceilf(rect.right);
	const float height = rect.Height() > 0 ? rect.Height() : 1.0f;

	for (int y = y0; y <= y1; y++) {
		const Color row = Mix(top, bottom, ((float)y + 0.5f - rect.top) / height);
		for (int x = x0; x <= x1; x++)
			blend(x, y, row, 1.0f);
	}
}

void Canvas::roundRect(const Rect& designRect, float designRadius, const Color& top,
	const Color& bottom)
{
	const Rect rect = Px(designRect);
	const float radius = Px(designRadius);
	const int x0 = (int)floorf(rect.left) - 1;
	const int x1 = (int)ceilf(rect.right) + 1;
	const int y0 = (int)floorf(rect.top) - 1;
	const int y1 = (int)ceilf(rect.bottom) + 1;
	const float height = rect.Height() > 0 ? rect.Height() : 1.0f;
	const float topCorner = rect.top + radius;
	const float bottomCorner = rect.bottom - radius;

	for (int y = y0; y <= y1; y++) {
		const float py = (float)y + 0.5f;
		const Color row = Mix(top, bottom, (py - rect.top) / height);

		if (py < topCorner || py > bottomCorner) {
			// Corner band: the rounded silhouette needs the full distance field.
			for (int x = x0; x <= x1; x++) {
				const float coverage = EdgeCoverage(
					SdRoundRect(rect, radius, (float)x + 0.5f, py));
				if (coverage > 0.0f)
					blend(x, y, row, coverage);
			}
		} else {
			// Straight sides: only the two boundary pixels are partially covered.
			for (int x = x0; x <= x1; x++) {
				const float px = (float)x + 0.5f;
				const float coverage = EdgeCoverage(fmaxf(rect.left - px, px - rect.right));
				if (coverage > 0.0f)
					blend(x, y, row, coverage);
			}
		}
	}
}

void Canvas::roundRectSolid(const Rect& rect, float radius, const Color& color)
{
	roundRect(rect, radius, color, color);
}

void Canvas::strokeRoundRect(const Rect& designRect, float designRadius,
	float designThickness, const Color& color)
{
	const Rect rect = Px(designRect);
	const float radius = Px(designRadius);
	const float thickness = Px(designThickness);
	const int x0 = (int)floorf(rect.left) - 2;
	const int x1 = (int)ceilf(rect.right) + 2;
	const int y0 = (int)floorf(rect.top) - 2;
	const int y1 = (int)ceilf(rect.bottom) + 2;
	const float half = thickness * 0.5f;
	const Rect core = rect.Inset(half);
	const float coreRadius = radius - half;

	for (int y = y0; y <= y1; y++) {
		for (int x = x0; x <= x1; x++) {
			const float distance = fabsf(
				SdRoundRect(core, coreRadius, (float)x + 0.5f, (float)y + 0.5f)) - half;
			const float coverage = EdgeCoverage(distance);
			if (coverage > 0.0f)
				blend(x, y, color, coverage);
		}
	}
}

void Canvas::circle(const Point& designCenter, float designRadius,
	const Color& inner, const Color& outer, const Point& light)
{
	const Point center = Px(designCenter);
	const float radius = Px(designRadius);
	const int x0 = (int)floorf(center.x - radius) - 1;
	const int x1 = (int)ceilf(center.x + radius) + 1;
	const int y0 = (int)floorf(center.y - radius) - 1;
	const int y1 = (int)ceilf(center.y + radius) + 1;
	const float inverse = radius > 0.0f ? 1.0f / radius : 0.0f;

	for (int y = y0; y <= y1; y++) {
		for (int x = x0; x <= x1; x++) {
			const float px = (float)x + 0.5f;
			const float py = (float)y + 0.5f;
			const float dx = px - center.x;
			const float dy = py - center.y;
			const float distance = sqrtf(dx * dx + dy * dy);
			const float coverage = EdgeCoverage(distance - radius);
			if (coverage <= 0.0f)
				continue;

			const float nx = dx * inverse;
			const float ny = dy * inverse;
			float lit = 0.5f + 0.5f * (nx * light.x + ny * light.y);
			lit = Saturate(lit);
			Color color = Mix(inner, outer, 1.0f - lit);

			// A soft specular patch towards the light.
			const float specularX = center.x + light.x * radius * 0.42f;
			const float specularY = center.y + light.y * radius * 0.42f;
			const float specularDistance = sqrtf((px - specularX) * (px - specularX)
				+ (py - specularY) * (py - specularY));
			if (specularDistance < radius * 0.55f) {
				const float strength = 0.22f
					* (1.0f - specularDistance / (radius * 0.55f));
				color = Mix(color, Color(1, 1, 1, color.a), strength);
			}
			blend(x, y, color, coverage);
		}
	}
}

void Canvas::strokeCircle(const Point& designCenter, float designRadius,
	float designThickness, const Color& color)
{
	const Point center = Px(designCenter);
	const float radius = Px(designRadius);
	const float thickness = Px(designThickness);
	const int x0 = (int)floorf(center.x - radius - thickness) - 1;
	const int x1 = (int)ceilf(center.x + radius + thickness) + 1;
	const int y0 = (int)floorf(center.y - radius - thickness) - 1;
	const int y1 = (int)ceilf(center.y + radius + thickness) + 1;
	const float half = thickness * 0.5f;

	for (int y = y0; y <= y1; y++) {
		for (int x = x0; x <= x1; x++) {
			const float dx = (float)x + 0.5f - center.x;
			const float dy = (float)y + 0.5f - center.y;
			const float distance = fabsf(sqrtf(dx * dx + dy * dy) - radius) - half;
			const float coverage = EdgeCoverage(distance);
			if (coverage > 0.0f)
				blend(x, y, color, coverage);
		}
	}
}

void Canvas::dot(const Point& designCenter, float designRadius, const Color& color)
{
	const Point center = Px(designCenter);
	const float radius = Px(designRadius);
	const int x0 = (int)floorf(center.x - radius) - 1;
	const int x1 = (int)ceilf(center.x + radius) + 1;
	const int y0 = (int)floorf(center.y - radius) - 1;
	const int y1 = (int)ceilf(center.y + radius) + 1;

	for (int y = y0; y <= y1; y++) {
		for (int x = x0; x <= x1; x++) {
			const float dx = (float)x + 0.5f - center.x;
			const float dy = (float)y + 0.5f - center.y;
			const float coverage = EdgeCoverage(sqrtf(dx * dx + dy * dy) - radius);
			if (coverage > 0.0f)
				blend(x, y, color, coverage);
		}
	}
}

void Canvas::capsule(const Point& designA, const Point& designB,
	float designThickness, const Color& color)
{
	const Point a = Px(designA);
	const Point b = Px(designB);
	const float thickness = Px(designThickness);
	const float half = thickness * 0.5f;
	const int x0 = (int)floorf(fminf(a.x, b.x) - half) - 1;
	const int x1 = (int)ceilf(fmaxf(a.x, b.x) + half) + 1;
	const int y0 = (int)floorf(fminf(a.y, b.y) - half) - 1;
	const int y1 = (int)ceilf(fmaxf(a.y, b.y) + half) + 1;

	for (int y = y0; y <= y1; y++) {
		for (int x = x0; x <= x1; x++) {
			const float distance = SdSegment((float)x + 0.5f, (float)y + 0.5f, a, b) - half;
			const float coverage = EdgeCoverage(distance);
			if (coverage > 0.0f)
				blend(x, y, color, coverage);
		}
	}
}

void Canvas::dotArc(const Point& center, float radius, float startDegrees,
	float sweepDegrees, float thickness, const Color& color, int steps)
{
	if (steps < 2)
		steps = 2;
	const float step = sweepDegrees / (float)(steps - 1);
	for (int i = 0; i < steps; i++) {
		const float angle = (startDegrees + step * (float)i) * (float)M_PI / 180.0f;
		dot(Point(center.x + cosf(angle) * radius, center.y + sinf(angle) * radius),
			thickness * 0.5f, color);
	}
}

void Canvas::softEllipse(const Point& designCenter, float designRx, float designRy,
	const Color& color, float alpha, int steps)
{
	const Point center = Px(designCenter);
	const float rx = Px(designRx);
	const float ry = Px(designRy);
	if (steps < 1)
		steps = 1;
	for (int i = 0; i < steps; i++) {
		const float t = (float)i / (float)steps;
		const float scale = 1.0f + 0.45f * t;
		const float strength = alpha * (1.0f - t) * (1.0f - t) / (float)steps * 3.0f;
		const int x0 = (int)floorf(center.x - rx * scale) - 1;
		const int x1 = (int)ceilf(center.x + rx * scale) + 1;
		const int y0 = (int)floorf(center.y - ry * scale) - 1;
		const int y1 = (int)ceilf(center.y + ry * scale) + 1;
		for (int y = y0; y <= y1; y++) {
			for (int x = x0; x <= x1; x++) {
				const float dx = ((float)x + 0.5f - center.x) / (rx * scale);
				const float dy = ((float)y + 0.5f - center.y) / (ry * scale);
				const float distance = sqrtf(dx * dx + dy * dy);
				const float coverage = Saturate((1.0f - distance) * rx * 0.5f);
				if (coverage <= 0.0f)
					continue;
				blend(x, y, color, coverage * strength);
			}
		}
	}
}

void RenderChassis(Canvas& canvas)
{
	using namespace Theme;

	// ------------------------------------------------------------------ page
	// The page is deliberately left transparent: the view blends this bitmap
	// over the desktop, so the cabinet appears to sit on the wallpaper rather
	// than on a painted backdrop.

	// No painted ground shadow: the page is transparent now, and a fake
	// shadow would be a dark smear on the desktop instead of depth.

	// ------------------------------------------------------------------ feet
	const Color feetTop=kCabinetStyle==1?Hex(0x583A25):kCabinetStyle==2?Hex(0xD0CFCA):kFootTop;
 const Color feetBottom=kCabinetStyle==1?Hex(0x251A12):kCabinetStyle==2?Hex(0x777B78):kFootBottom;
 canvas.roundRect(kFeetLeft, 13, feetTop, feetBottom);
 canvas.roundRect(kFeetRight, 13, feetTop, feetBottom);
	canvas.strokeRoundRect(kFeetLeft.Inset(1.0f), 12.0f, 1.0f, Color(1, 1, 1, 0.20f));
	canvas.strokeRoundRect(kFeetRight.Inset(1.0f), 12.0f, 1.0f, Color(1, 1, 1, 0.20f));

	// ------------------------------------------------------------------ body
	canvas.roundRect(kBody, kBodyRadius, kBodyTop, kBodyBottom);
 if(kCabinetStyle==1){
  canvas.roundRect(kBody, kBodyRadius, Hex(0xA77345), Hex(0x59341F));
  // Analytic wood grain, clipped to the rounded cabinet.
  const Rect body=canvas.Px(kBody); const float radius=canvas.Px(kBodyRadius);
  for(int y=int(body.top);y<int(body.bottom);++y) for(int x=int(body.left);x<int(body.right);++x){
   if(SdRoundRect(body,radius,x+.5f,y+.5f)>-3)continue;
   float u=x/canvas.Scale(),v=y/canvas.Scale();
   float grain=sinf(v*1.9f+3*sinf(u*.017f)+.8f*sinf(u*.051f))+ .45f*sinf(v*5.1f+u*.025f);
   canvas.blend(x,y,grain>0?Color(.98f,.72f,.40f,.09f*grain):Color(.16f,.07f,.025f,-.14f*grain),1.f);
  }
  canvas.strokeRoundRect(kBody.Inset(5),kBodyRadius-5,2,Hex(0xD6AA70));
 }else if(kCabinetStyle==2){
  // Shallow carry handle in the existing top margin; no new hit targets.
  canvas.capsule(Point(290,23),Point(312,8),7,Hex(0x857B70));
  canvas.capsule(Point(312,8),Point(500,8),7,Hex(0x857B70));
  canvas.capsule(Point(500,8),Point(522,23),7,Hex(0x857B70));
  canvas.capsule(Point(312,7),Point(500,7),3,Hex(0xEEE6D7));
  canvas.roundRect(kBody, kBodyRadius, Mix(kBodyTop,Hex(0xFAEBD5),.65f),Mix(kBodyBottom,Hex(0xC8A98A),.55f));
  canvas.strokeRoundRect(kBody.Inset(5),kBodyRadius-5,3,Hex(0xD9D9D5));
 }
	// The sage cabinet is slightly warmer towards the bottom.
	canvas.roundRect(Rect(kBody.left, kBody.top + kBody.Height() * 0.55f,
		kBody.right, kBody.bottom), kBodyRadius, Color(0.62f, 0.70f, 0.64f, 0.0f),
		Color(0.52f, 0.61f, 0.55f, 0.16f));
	canvas.strokeRoundRect(kBody.Inset(0.75f), kBodyRadius - 0.75f, 1.5f,
		Color(0.18f, 0.24f, 0.20f, 0.10f));
	canvas.strokeRoundRect(kBody.Inset(2.2f), kBodyRadius - 2.2f, 1.6f,
		Color(1, 1, 1, 0.30f));
	canvas.strokeRoundRect(kBody.Inset(4.2f), kBodyRadius - 4.2f, 3.0f,
		Color(1, 1, 1, 0.08f));

	// ---------------------------------------------------------------- grille
	if(kCabinetStyle==1){
  canvas.roundRect(kGrille,kGrilleRadius,Hex(0x5A3927),Hex(0x2D2018));
  canvas.roundRect(kGrille.Inset(7),kGrilleRadius-7,Hex(0x74614B),Hex(0x403325));
  for(float y=kGrille.top+10;y<kGrille.bottom-9;y+=3.5f)for(float x=kGrille.left+10;x<kGrille.right-9;x+=4.f){
   if(SdRoundRect(kGrille.Inset(7),kGrilleRadius-7,x,y)<-3){
    canvas.capsule(Point(x-1.3f,y),Point(x+1.3f,y),1.1f,Hex(0xBDA786,.75f));
    canvas.capsule(Point(x,y-1.3f),Point(x,y+1.3f),.8f,Hex(0xDAC4A2,.45f));
   }
  }
  canvas.strokeRoundRect(kGrille.Inset(3),kGrilleRadius-3,2,Hex(0xC5A16A));
 }else if(kCabinetStyle==2){
  const Point center(271,215); const float radius=166;
  canvas.circle(center,radius+8,Hex(0xF5F2EB),Hex(0x777A79),Point(-.6f,-.7f));
  canvas.circle(center,radius,Hex(0x514A41),Hex(0x242420),Point(-.6f,-.7f));
  for(float y=55;y<376;y+=6)for(float x=110;x<433;x+=6){
   float dx=x-center.x,dy=y-center.y;if(dx*dx+dy*dy<(radius-4)*(radius-4))canvas.dot(Point(x,y),1.65f,Hex(0xC0B7A8));
  }
  canvas.strokeCircle(center,radius+2,2,Hex(0xE1DED5));
 }else {
 canvas.roundRect(kGrille, kGrilleRadius, kGrilleTop, kGrilleBottom);

	// Perforated metal: staggered rows of light holes with a little sheen.
	const float stepX = 6.6f;
	const float stepY = 5.7f;
	const float holeRadius = 1.62f;
	int row = 0;
	for (float y = kGrille.top + 4.0f; y < kGrille.bottom - 2.0f; y += stepY, row++) {
		const float offset = (row % 2) ? stepX * 0.5f : 0.0f;
		for (float x = kGrille.left + 3.4f + offset; x < kGrille.right - 2.0f; x += stepX) {
			// sheen from the top-left corner
			const float dx = (x - kGrille.left) / kGrille.Width();
			const float dy = (y - kGrille.top) / kGrille.Height();
			const float sheen = Saturate(1.15f - (dx * 0.7f + dy * 0.9f));
			const Color hole = Color(kDot.r * (0.72f + 0.5f * sheen),
				kDot.g * (0.72f + 0.5f * sheen), kDot.b * (0.72f + 0.5f * sheen), 0.92f);

			const Point center = canvas.Px(Point(x, y));
			const Rect panel = canvas.Px(kGrille);
			const float panelRadius = canvas.Px(kGrilleRadius);
			const float radiusPixels = canvas.Px(holeRadius);

			// Only the holes near the rounded edge need clipping work.
			if (SdRoundRect(panel, panelRadius, center.x, center.y)
				< -radiusPixels - 1.0f) {
				canvas.dot(Point(x, y), holeRadius, hole);
				continue;
			}

			const int x0 = (int)floorf(center.x - radiusPixels) - 1;
			const int x1 = (int)ceilf(center.x + radiusPixels) + 1;
			const int y0 = (int)floorf(center.y - radiusPixels) - 1;
			const int y1 = (int)ceilf(center.y + radiusPixels) + 1;
			for (int py = y0; py <= y1; py++) {
				for (int px = x0; px <= x1; px++) {
					const float fx = (float)px + 0.5f;
					const float fy = (float)py + 0.5f;
					const float mx = fx - center.x;
					const float my = fy - center.y;
					float coverage = EdgeCoverage(
						sqrtf(mx * mx + my * my) - radiusPixels);
					if (coverage <= 0.0f)
						continue;
					coverage *= EdgeCoverage(SdRoundRect(panel, panelRadius, fx, fy));
					if (coverage > 0.0f)
						canvas.blend(px, py, hole, coverage);
				}
			}
		}
	}

	// The grille sits recessed into the cabinet.
	for (int i = 0; i < 10; i++) {
		const float t = (float)i / 10.0f;
		canvas.strokeRoundRect(kGrille.Inset((float)i * 0.9f), kGrilleRadius - (float)i * 0.9f,
			1.2f, Color(0.0f, 0.0f, 0.0f, 0.10f * (1.0f - t)));
	}
	canvas.strokeRoundRect(kGrille.Inset(0.6f), kGrilleRadius - 0.6f, 1.2f,
		Color(1, 1, 1, 0.16f));

	}
 // ------------------------------------------------------------- keypad ---
	DrawCreamKey(canvas, kKeyPlay, kKeyRadius);
	DrawCreamKey(canvas, kKeyPower, kKeyRadius);
	DrawCreamKey(canvas, kKeyPrevious, kKeyRadius);
	DrawCreamKey(canvas, kKeyNext, kKeyRadius);

	// ------------------------------------------------------------- display ---
	canvas.roundRect(kDisplay, kDisplayRadius, kLcdTop, kLcdBottom);
	// glass reflection
	canvas.roundRect(Rect(kDisplay.left + 3, kDisplay.top + 3, kDisplay.right - 3,
		kDisplay.top + 64), kDisplayRadius - 3, Color(1, 1, 1, 0.06f),
		Color(1, 1, 1, 0.0f));
	canvas.strokeRoundRect(kDisplay.Inset(0.6f), kDisplayRadius - 0.6f, 1.3f,
		Color(0, 0, 0, 0.35f));
	canvas.strokeRoundRect(kDisplay.Inset(-0.6f), kDisplayRadius + 0.6f, 1.2f,
		Color(1, 1, 1, 0.12f));
}

void RenderKnob(Canvas& canvas, float volume)
{
	using namespace Theme;

	DrawHousing(canvas, kHousingRadius);

	const Point center(Theme::kKnobHousing.Width() / 2.0f,
		Theme::kKnobHousing.Height() / 2.0f);
	const float clamped = volume < 0.0f ? 0.0f : (volume > 1.0f ? 1.0f : volume);

	// volume rail behind the knob
	canvas.dotArc(center, kArcRadius, 135.0f, 268.0f, kArcWidth, kArcTrack, 132);
	if (clamped > 0.002f)
		canvas.dotArc(center, kArcRadius, 135.0f, 268.0f * clamped, kArcWidth, kAccent, 132);

	// mint collar, then a narrow cream gap, then the tan knob
	canvas.circle(center, kKnobRadius + kKnobRing, kCabinetStyle==2?Hex(0xF5F5F4):kCabinetStyle==1?Hex(0xE5C17C):kRingLight, kCabinetStyle==2?Hex(0x727674):kCabinetStyle==1?Hex(0x80603A):kRingDark,
		Point(-0.72f, -0.70f));
	canvas.strokeCircle(center, kKnobRadius + kKnobRing * 0.5f, 1.0f,
		Color(0.30f, 0.40f, 0.34f, 0.12f));
	canvas.circle(center, kKnobRadius + 2.5f, Theme::kCreamTop, Theme::kCreamBottom,
		Point(-0.72f, -0.70f));

	// tan knob with a soft baked-in stipple so it reads as moulded plastic
	canvas.circle(center, kKnobRadius, kTanLight, kTanDark, Point(-0.52f, -0.66f));
	for (int y = (int)(center.y - kKnobRadius); y <= (int)(center.y + kKnobRadius); y++) {
		for (int x = (int)(center.x - kKnobRadius); x <= (int)(center.x + kKnobRadius); x++) {
			const float dx = (float)x + 0.5f - center.x;
			const float dy = (float)y + 0.5f - center.y;
			if (dx * dx + dy * dy > (kKnobRadius - 0.8f) * (kKnobRadius - 0.8f))
				continue;
			const float n = (float)(((x * 7919 + y * 104729) % 1000) / 1000.0f);
			if (n > 0.80f)
				canvas.blend(x, y, Color(1, 1, 1, 0.020f + 0.020f * n), 1.0f);
			else if (n < 0.10f)
				canvas.blend(x, y, Color(0.35f, 0.26f, 0.12f, 0.028f), 1.0f);
		}
	}
	canvas.strokeCircle(center, kKnobRadius - 0.7f, 1.2f, Color(0.32f, 0.23f, 0.10f, 0.20f));

	// indicator notch
	const float angle = (135.0f + 268.0f * clamped) * (float)M_PI / 180.0f;
	const Point from(center.x + cosf(angle) * 24.0f, center.y + sinf(angle) * 24.0f);
	const Point to(center.x + cosf(angle) * 34.0f, center.y + sinf(angle) * 34.0f);
	canvas.capsule(from, to, 2.8f, Color(0.34f, 0.26f, 0.14f, 0.55f));
}
