// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (c) 2026 Tamas Greguricz. Originally created by Tamas Greguricz.
// GT83: see LICENSE and ADDITIONAL_TERMS.md in the repository root.
// The Mac's window for the panel. What is drawn and what the mouse does is in panel_view.h.
#import <Cocoa/Cocoa.h>

#include <memory>

#include "panel_view.h"

// The class name must be unlike any other plug-in's: they all share one list of names inside the host.
@interface HangszerSynthPanelView : NSView {
@public
	std::unique_ptr<panel::View> panel;
	NSTimer *timer;
	NSTimeInterval scrolled;    // when the last scroll came
}
@end

@implementation HangszerSynthPanelView

- (instancetype)initWithOwner:(panel::Owner)who {
	auto made = std::make_unique<panel::View>(who, 2.0f);
	self = [super initWithFrame:NSMakeRect(0, 0, made->layout.width, made->layout.height)];
	if (self) {
		panel = std::move(made);
		[self addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect
														   options:NSTrackingMouseMoved | NSTrackingActiveAlways | NSTrackingInVisibleRect
															 owner:self
														  userInfo:nil]];
	}
	return self;
}

- (BOOL)isFlipped { return YES; }    // y counts downwards, like the layout
- (BOOL)isOpaque { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent *)event { return YES; }

- (void)viewDidChangeBackingProperties {    // moved to a sharper or a plainer screen
	[super viewDidChangeBackingProperties];
	if (self.window) {
		panel->set_scale(static_cast<float>(self.window.backingScaleFactor));
		self.needsDisplay = YES;
	}
}

- (void)refresh:(NSTimer *)t {    // follows automation, knobs moved in the host and a project being loaded
	if (NSProcessInfo.processInfo.systemUptime - scrolled > 0.3) {
		panel->wheel_end();
	}
	if (panel->render()) {
		self.needsDisplay = YES;
	}
}

- (void)drawRect:(NSRect)dirty {
	panel->render();
	const paint::Picture &picture = panel->picture();
	CFDataRef bytes = CFDataCreate(nullptr, reinterpret_cast<const UInt8 *>(picture.pixels.data()), picture.pixels.size() * 4);
	CGDataProviderRef from = CGDataProviderCreateWithCFData(bytes);
	CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	CGImageRef image = CGImageCreate(picture.w, picture.h, 8, 32, picture.w * 4, space,
			kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipFirst, from, nullptr, false, kCGRenderingIntentDefault);
	CGContextRef context = NSGraphicsContext.currentContext.CGContext;
	CGContextSaveGState(context);
	CGContextTranslateCTM(context, 0, self.bounds.size.height);    // a picture is drawn with y upwards
	CGContextScaleCTM(context, 1, -1);
	CGContextDrawImage(context, CGRectMake(0, 0, self.bounds.size.width, self.bounds.size.height), image);
	CGContextRestoreGState(context);
	CGImageRelease(image);
	CGColorSpaceRelease(space);
	CGDataProviderRelease(from);
	CFRelease(bytes);
}

- (NSPoint)placeOf:(NSEvent *)event { return [self convertPoint:event.locationInWindow fromView:nil]; }
- (BOOL)fine:(NSEvent *)event { return (event.modifierFlags & NSEventModifierFlagShift) != 0; }

- (void)mouseDown:(NSEvent *)event {
	const NSPoint at = [self placeOf:event];
	panel->mouse_down(at.x, at.y, static_cast<int>(event.clickCount), [self fine:event]);
	[self refresh:nil];
}

- (void)mouseDragged:(NSEvent *)event {
	const NSPoint at = [self placeOf:event];
	panel->mouse_move(at.x, at.y, [self fine:event]);
	[self refresh:nil];
}

- (void)mouseMoved:(NSEvent *)event {    // for the preset menu
	[self mouseDragged:event];
}

- (void)mouseUp:(NSEvent *)event {
	panel->mouse_up();
	[self refresh:nil];
}

- (void)scrollWheel:(NSEvent *)event {
	if (event.momentumPhase != NSEventPhaseNone || event.scrollingDeltaY == 0) {
		return;    // a knob stops when the fingers do
	}
	const NSPoint at = [self placeOf:event];
	const CGFloat points = event.scrollingDeltaY * (event.hasPreciseScrollingDeltas ? 1 : 18);    // a wheel counts in lines
	scrolled = NSProcessInfo.processInfo.systemUptime;
	panel->wheel(at.x, at.y, static_cast<float>(points));
	[self refresh:nil];
}

@end

namespace panel {

void *create(const Owner &owner) {
	HangszerSynthPanelView *view = [[HangszerSynthPanelView alloc] initWithOwner:owner];
	return (__bridge_retained void *)view;
}

void destroy(void *handle) {
	HangszerSynthPanelView *view = (__bridge_transfer HangszerSynthPanelView *)handle;
	[view->timer invalidate];
	view->timer = nil;
	[view removeFromSuperview];
}

void attach(void *handle, void *parent, double) {
	[(__bridge NSView *)parent addSubview:(__bridge HangszerSynthPanelView *)handle];
}

void show(void *handle, bool visible) {
	HangszerSynthPanelView *view = (__bridge HangszerSynthPanelView *)handle;
	view.hidden = !visible;
	view->panel->wheel_end();
	[view->timer invalidate];
	view->timer = visible ? [NSTimer scheduledTimerWithTimeInterval:1.0 / 20 target:view selector:@selector(refresh:) userInfo:nil repeats:YES] : nil;
}

void idle(void *) {}    // the Mac has its own timer above

}
