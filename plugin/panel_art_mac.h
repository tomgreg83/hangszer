// The look of the Mac panel: brushed metal, raised plates, sunken screens and metal knobs, all painted by code.
// Everything that never moves is painted once into one picture, the "backdrop". Light comes from the top left.
#pragma once
#import <Cocoa/Cocoa.h>
#import <CoreText/CoreText.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "panel_layout.h"
#include "title_gt83.h"

namespace panel_art {

inline constexpr int SHARP = 2;    // pixels per point in the painted pictures
inline constexpr float KNOB = 14, BIG_KNOB = 22;       // knob radius
inline constexpr float RING = 18.5f, BIG_RING = 28;    // radius of the coloured ring around it

inline NSColor *colour(int rgb, CGFloat alpha = 1.0) {
	return [NSColor colorWithSRGBRed:((rgb >> 16) & 255) / 255.0 green:((rgb >> 8) & 255) / 255.0 blue:(rgb & 255) / 255.0 alpha:alpha];
}

// The panel's typeface, Michroma, travels inside the plug-in (its licence is beside it), so every computer has it.
inline void load_face(NSBundle *bundle) {
	NSURL *file = [bundle URLForResource:@"Michroma-Regular" withExtension:@"ttf"];
	if (file) {
		CTFontManagerRegisterFontsForURL((__bridge CFURLRef)file, kCTFontManagerScopeProcess, nullptr);    // fails harmlessly the second time
	}
}

inline NSFont *face(CGFloat size) {
	NSFont *font = [NSFont fontWithName:@"Michroma-Regular" size:size];
	return font ? font : [NSFont systemFontOfSize:size];
}

// One centred line. Words too wide for their place are set a little smaller. Michroma has one weight: `bold` thickens it.
inline void text(NSString *words, CGFloat x, CGFloat y, CGFloat width, CGFloat size, bool bold, NSColor *ink) {
	NSMutableParagraphStyle *centred = [[NSMutableParagraphStyle alloc] init];
	centred.alignment = NSTextAlignmentCenter;
	const CGFloat wanted = [words sizeWithAttributes:@{ NSFontAttributeName : face(size) }].width;
	if (wanted > width - 1) {
		size *= (width - 1) / wanted;
	}
	NSMutableDictionary *how = [@{ NSFontAttributeName : face(size), NSParagraphStyleAttributeName : centred } mutableCopy];
	if (bold) {
		how[NSStrokeWidthAttributeName] = @-7;    // a percentage of the size; below zero: filled as well as outlined
	}
	how[NSForegroundColorAttributeName] = how[NSStrokeColorAttributeName] = colour(0x000000, 0.7);    // a dark edge below, as if printed on metal
	[words drawInRect:NSMakeRect(x, y + 1, width, size + 7) withAttributes:how];
	how[NSForegroundColorAttributeName] = how[NSStrokeColorAttributeName] = ink;
	[words drawInRect:NSMakeRect(x, y, width, size + 7) withAttributes:how];
}

// Where a control's knob is centred.
inline NSPoint centre_of(const panel::Control &control) {
	return control.big ? NSMakePoint(control.x + control.width / 2, control.y + 36) : NSMakePoint(control.x + panel::CELL_W / 2, control.y + 22);
}

// Makes a picture from a rule for each pixel. `paint(x, y, rgba)` fills in 0..1 values, colour already times alpha.
template <typename Paint>
NSImage *picture(int width, int height, Paint paint) {
	std::vector<uint8_t> pixels(static_cast<size_t>(width) * height * 4);
	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			float rgba[4] = { 0, 0, 0, 0 };
			paint(x, y, rgba);
			for (int i = 0; i < 4; i++) {
				pixels[(static_cast<size_t>(y) * width + x) * 4 + i] = static_cast<uint8_t>(std::fmax(0.0f, std::fmin(rgba[i], 1.0f)) * 255.0f + 0.5f);
			}
		}
	}
	CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	CGContextRef context = CGBitmapContextCreate(pixels.data(), width, height, 8, width * 4, space, kCGImageAlphaPremultipliedLast);
	CGImageRef made = CGBitmapContextCreateImage(context);
	NSImage *image = [[NSImage alloc] initWithCGImage:made size:NSMakeSize(width / double(SHARP), height / double(SHARP))];
	CGImageRelease(made);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	return image;
}

// The same "random" numbers every time, so the metal never changes.
struct Noise {
	uint32_t state = 0x2545F491u;
	float next() {    // -1..1
		state ^= state << 13;
		state ^= state >> 17;
		state ^= state << 5;
		return state / 2147483648.0f - 1.0f;
	}
};

// Horizontal brush strokes: light and dark streaks on nothing, to lay over a colour.
inline NSImage *grain(int width, int height) {
	Noise noise;
	float row = 0, streak = 0;
	return picture(width, height, [&](int x, int, float *rgba) {
		if (x == 0) {
			row = noise.next();
			streak = noise.next();
		}
		streak = streak * 0.97f + noise.next() * 0.24f;
		const float n = std::fmax(-1.0f, std::fmin(row * 0.55f + streak * 0.6f + noise.next() * 0.12f, 1.0f));
		const float light = n > 0 ? n : 0;
		rgba[0] = rgba[1] = rgba[2] = light;
		rgba[3] = std::fabs(n);
	});
}

// A turned-metal knob seen from above: two bright fans of reflection, fine circles from the lathe, a bevelled rim.
inline NSImage *knob_face(float radius, float base, float shine) {
	const int size = static_cast<int>(std::ceil(radius * 2 * SHARP));
	Noise noise;
	float circles[128];
	for (float &c : circles) {
		c = noise.next();
	}
	return picture(size, size, [&](int x, int y, float *rgba) {
		const float dx = (x + 0.5f) / SHARP - radius, dy = (y + 0.5f) / SHARP - radius;
		const float away = std::sqrt(dx * dx + dy * dy);
		const float cover = std::fmax(0.0f, std::fmin((radius - away) * SHARP + 0.5f, 1.0f));
		if (cover <= 0) {
			return;
		}
		const float angle = std::atan2(dy, dx), from_light = angle + 2.356f;    // the light: up and to the left
		const float fan = std::cos(2 * from_light);
		const float middle = std::fmin(away / (radius * 0.45f), 1.0f);
		float v = base + shine * middle * (fan > 0 ? fan * fan : -0.5f * fan * fan) + 0.05f * shine * std::cos(5 * angle + 1.3f)
				+ 0.035f * circles[static_cast<int>(away * 2.4f) % 128] - 0.05f * dy / radius;
		if (away > radius - 1.7f) {
			v = base + 0.32f * std::cos(from_light);
		}
		v = std::fmax(0.0f, std::fmin(v, 1.0f));
		rgba[0] = v * 0.98f * cover;
		rgba[1] = v * cover;
		rgba[2] = std::fmin(v * 1.05f, 1.0f) * cover;
		rgba[3] = cover;
	});
}

inline void draw(NSImage *image, NSRect where, CGFloat strength = 1.0) {
	[image drawInRect:where fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:strength respectFlipped:YES hints:nil];
}

// A shadow below whatever is painted next. (The backdrop's shadows are measured in pixels, y upwards.)
inline void cast_shadow(CGFloat drop, CGFloat blur, CGFloat strength) {
	NSShadow *shadow = [[NSShadow alloc] init];
	shadow.shadowOffset = NSMakeSize(0, -drop * SHARP);
	shadow.shadowBlurRadius = blur * SHARP;
	shadow.shadowColor = colour(0x000000, strength);
	[shadow set];
}

// The thin light and dark edges that make a shape stand out (top and left lit) or sink in (the other way round).
inline void bevel(NSRect r, bool raised) {
	auto edge = [](NSRect line, int rgb, CGFloat alpha) {
		[colour(rgb, alpha) setFill];
		NSRectFillUsingOperation(line, NSCompositingOperationSourceOver);
	};
	const CGFloat x = NSMinX(r), y = NSMinY(r), w = NSWidth(r), h = NSHeight(r);
	edge(NSMakeRect(x + 2, y, w - 4, 1), raised ? 0xFFFFFF : 0x000000, raised ? 0.34 : 0.85);
	edge(NSMakeRect(x, y + 2, 1, h - 4), raised ? 0xFFFFFF : 0x000000, raised ? 0.16 : 0.6);
	edge(NSMakeRect(x + 2, y + h - 1, w - 4, 1), raised ? 0x000000 : 0xFFFFFF, raised ? 0.7 : 0.24);
	edge(NSMakeRect(x + w - 1, y + 2, 1, h - 4), raised ? 0x000000 : 0xFFFFFF, raised ? 0.5 : 0.12);
}

inline void vertical_fade(NSRect r, NSColor *top, NSColor *bottom) {
	[[[NSGradient alloc] initWithStartingColor:top endingColor:bottom] drawInRect:r angle:90];
}

// The name plate: the outlined letters in polished metal, standing a little off the chassis.
inline void title(CGFloat x, CGFloat y, CGFloat cap) {
	NSBezierPath *path = [NSBezierPath bezierPath];
	auto at = [&](const float *p) { return NSMakePoint(x + p[0] * cap, y + p[1] * cap); };
	for (const title_art::Step &s : title_art::STEPS) {
		if (s.kind == 'M') {
			[path moveToPoint:at(s.at)];
		} else if (s.kind == 'L') {
			[path lineToPoint:at(s.at)];
		} else if (s.kind == 'C') {
			[path curveToPoint:at(s.at + 4) controlPoint1:at(s.at) controlPoint2:at(s.at + 2)];
		} else if (s.kind == 'Q') {    // one control point, written as the two that draw the same curve
			const NSPoint from = path.currentPoint, over = at(s.at), to = at(s.at + 2);
			[path curveToPoint:to
				 controlPoint1:NSMakePoint(from.x + (over.x - from.x) * 2 / 3, from.y + (over.y - from.y) * 2 / 3)
				 controlPoint2:NSMakePoint(to.x + (over.x - to.x) * 2 / 3, to.y + (over.y - to.y) * 2 / 3)];
		} else {
			[path closePath];
		}
	}
	[NSGraphicsContext saveGraphicsState];
	cast_shadow(1.5, 2.5, 0.85);
	[colour(0xD8DCE4) setFill];
	[path fill];
	[NSGraphicsContext restoreGraphicsState];
	[NSGraphicsContext saveGraphicsState];
	[path addClip];
	vertical_fade(NSMakeRect(x, y, title_art::WIDTH * cap, cap), colour(0xFFFFFF), colour(0xAEB4C0));
	[NSGraphicsContext restoreGraphicsState];
}

// Everything on the panel that never moves.
struct Art {
	NSImage *backdrop;
	NSImage *thumb;    // the moving part of a switch
};

inline Art paint(const panel::Layout &layout) {
	using namespace panel;
	const int width = static_cast<int>(layout.width) * SHARP, height = static_cast<int>(layout.height) * SHARP;
	NSImage *brushed = grain(width, height);
	NSImage *dark = knob_face(KNOB, 0.25f, 0.17f), *bright = knob_face(KNOB, 0.70f, 0.27f), *master = knob_face(BIG_KNOB, 0.55f, 0.38f);
	const NSRect all = NSMakeRect(0, 0, layout.width, layout.height);

	CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	CGContextRef context = CGBitmapContextCreate(nullptr, width, height, 8, 0, space, kCGImageAlphaPremultipliedLast);
	CGContextTranslateCTM(context, 0, height);    // y counts downwards, like the layout
	CGContextScaleCTM(context, SHARP, -SHARP);
	[NSGraphicsContext saveGraphicsState];
	NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithCGContext:context flipped:YES];

	// The chassis.
	vertical_fade(all, colour(0x3C3F46), colour(0x1D1E23));
	draw(brushed, all, 0.12);
	title(MARGIN + ROW_LABEL, 13, 18);    // lined up with the left edge of the first plates
	for (int r = 0; r < 2; r++) {
		text(r == 0 ? @"I" : @"II", MARGIN - 5, HEADER + r * ROW + SECTION_TITLE + CELL_H + GRAPH_EXTRA / 2 - 14, 24, 20, true, colour(0xC4C8D1));
	}
	text(@"I+II", MARGIN - 9, HEADER + 2 * ROW + SHARED_ROW + SECTION_TITLE + 22, 34, 9.5, true, colour(0xC4C8D1));

	// The raised button the preset menu sits on, and its label. (The view puts the menu itself on top.)
	const NSRect button = NSMakeRect(layout.width - MARGIN - 180, 9, 180, 26);
	text(@"PRESETS", button.origin.x - 84, 16, 78, 9, true, colour(0xC4C8D1));
	NSBezierPath *cap = [NSBezierPath bezierPathWithRoundedRect:button xRadius:3 yRadius:3];
	[NSGraphicsContext saveGraphicsState];
	cast_shadow(2, 4, 0.65);
	[colour(0x41454E) setFill];
	[cap fill];
	[NSGraphicsContext restoreGraphicsState];
	[NSGraphicsContext saveGraphicsState];
	[cap addClip];
	vertical_fade(button, colour(0x585D68), colour(0x31343B));
	draw(brushed, all, 0.10);
	[NSGraphicsContext restoreGraphicsState];
	bevel(button, true);

	// One raised plate per section.
	for (const Section &section : layout.sections) {
		const NSRect plate = NSMakeRect(section.x, section.y - 4, section.width, SECTION_TITLE + section.height + 10);
		NSBezierPath *outline = [NSBezierPath bezierPathWithRoundedRect:plate xRadius:3 yRadius:3];
		[NSGraphicsContext saveGraphicsState];
		cast_shadow(3, 6, 0.65);
		[colour(0x34373E) setFill];
		[outline fill];
		[NSGraphicsContext restoreGraphicsState];
		[NSGraphicsContext saveGraphicsState];
		[outline addClip];
		vertical_fade(plate, colour(0x4A4E57), colour(0x2A2C32));
		draw(brushed, all, 0.10);
		[NSGraphicsContext restoreGraphicsState];
		bevel(plate, true);

		text(@(section.title), section.x, section.y, section.width, 8.5, true, colour(section.colour));
		[colour(section.colour) setFill];    // the printed stripe under the name
		NSRectFill(NSMakeRect(section.x + 7, section.y + 14, section.width - 14, 1.5));

		if (section.graph != NONE) {    // a sunken screen
			const Box box = graph_box(section);
			const NSRect screen = NSInsetRect(NSMakeRect(box.x, box.y, box.width, box.height), -5, -4);
			vertical_fade(screen, colour(0x05070A), colour(0x121820));
			vertical_fade(NSMakeRect(screen.origin.x, screen.origin.y, screen.size.width, 9), colour(0x000000, 0.75), colour(0x000000, 0));
			bevel(screen, false);
		}
	}

	// Knob bodies, their grooves and names.
	for (const Control &control : layout.controls) {
		const NSPoint centre = centre_of(control);
		if (!synth::is_switch(control.id)) {
			const float radius = control.big ? BIG_KNOB : KNOB;
			NSBezierPath *groove = [NSBezierPath bezierPath];
			[groove appendBezierPathWithArcWithCenter:centre radius:control.big ? BIG_RING : RING startAngle:135 endAngle:405 clockwise:NO];
			groove.lineWidth = control.big ? 4 : 3.5;
			groove.lineCapStyle = NSLineCapStyleRound;
			[colour(0x08090B, 0.85) setStroke];
			[groove stroke];
			const NSRect seat = NSMakeRect(centre.x - radius, centre.y - radius, radius * 2, radius * 2);
			[NSGraphicsContext saveGraphicsState];
			cast_shadow(control.big ? 4 : 3, control.big ? 6 : 4, 0.75);
			[colour(0x101114) setFill];
			[[NSBezierPath bezierPathWithOvalInRect:NSInsetRect(seat, -0.5, -0.5)] fill];
			[NSGraphicsContext restoreGraphicsState];
			draw(control.big ? master : control.bright ? bright : dark, seat);
		}
		if (control.big) {
			text(@(control.label), control.x, control.y + 70, control.width, 10, true, colour(0xF2F3F5));
		} else {
			text(@(control.label), control.x - 2, control.y + 44, CELL_W + 4, 7.7, false, colour(0xF0F1F4));
		}
	}

	[NSGraphicsContext restoreGraphicsState];
	CGImageRef made = CGBitmapContextCreateImage(context);
	Art art = { [[NSImage alloc] initWithCGImage:made size:all.size], knob_face(7.5f, 0.72f, 0.24f) };
	CGImageRelease(made);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	return art;
}

}
