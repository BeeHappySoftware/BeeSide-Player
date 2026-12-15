// Host-side preview renderer: paints the same chassis/knob artwork the Haiku
// app bakes, and writes it out as a PPM so the design can be inspected without
// a Haiku machine. Not part of the application build.

#include "../Canvas.h"
#include "../Theme.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

int main(int argc, char** argv)
{
	const float scale = argc > 3 ? (float)atof(argv[3]) : 1.0f;
	const int width = (int)(Theme::kWindowWidth * scale);
	const int height = (int)(Theme::kWindowHeight * scale);
	std::vector<uint8_t> pixels((size_t)width * height * 4);
	Canvas canvas(pixels.data(), width, height, width * 4, scale);

	if(argc>4)Theme::kCabinetStyle=atoi(argv[4]);
 RenderChassis(canvas);

	// knob, composited where the housing sits
	const int knobWidth = (int)ceilf(Theme::kKnobHousing.Width() * scale);
	const int knobHeight = (int)ceilf(Theme::kKnobHousing.Height() * scale);
	const int ox = (int)floorf(Theme::kKnobHousing.left * scale + 0.5f);
	const int oy = (int)floorf(Theme::kKnobHousing.top * scale + 0.5f);

	std::vector<uint8_t> knob((size_t)knobWidth * knobHeight * 4);
	for (int y = 0; y < knobHeight; y++) {
		memcpy(knob.data() + (size_t)y * knobWidth * 4,
			pixels.data() + ((size_t)(y + oy) * width + ox) * 4, (size_t)knobWidth * 4);
	}
	Canvas knobCanvas(knob.data(), knobWidth, knobHeight, knobWidth * 4, scale);
	RenderKnob(knobCanvas, argc > 1 ? (float)atof(argv[1]) : 0.68f);

	for (int y = 0; y < knobHeight; y++) {
		memcpy(pixels.data() + ((size_t)(y + oy) * width + ox) * 4,
			knob.data() + (size_t)y * knobWidth * 4, (size_t)knobWidth * 4);
	}

	const char* path = argc > 2 ? argv[2] : "preview/chassis.ppm";
	FILE* file = fopen(path, "wb");
	if (file == NULL) {
		fprintf(stderr, "cannot write %s\n", path);
		return 1;
	}
	fprintf(file, "P6\n%d %d\n255\n", width, height);
	for (int y = 0; y < height; y++) {
		// The page is transparent now, so composite it over a stand-in desktop
		// colour to see what the window will look like on a real one.
		const float t = (float)y / (float)height;
		const float backR = 64.0f + 34.0f * t;
		const float backG = 82.0f + 38.0f * t;
		const float backB = 92.0f + 34.0f * t;

		for (int x = 0; x < width; x++) {
			const uint8_t* p = pixels.data() + ((size_t)y * width + x) * 4;
			const float alpha = p[3] / 255.0f;
			fputc((int)(p[2] * alpha + backB * (1.0f - alpha) + 0.5f), file);
			fputc((int)(p[1] * alpha + backG * (1.0f - alpha) + 0.5f), file);
			fputc((int)(p[0] * alpha + backR * (1.0f - alpha) + 0.5f), file);
		}
	}
	fclose(file);
	printf("wrote %s (%dx%d)\n", path, width, height);
	return 0;
}
