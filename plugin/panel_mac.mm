// The plug-in's panel on a Mac: round knobs in two rows, and graphs with points to drag. Drag a knob up or down to turn
// it, double-click a knob or a point to put it back.
#import <Cocoa/Cocoa.h>

#include <cmath>

#include "panel.h"
#include "panel_layout.h"

// The class name must be unlike any other plug-in's: they all share one list of names inside the host.
@interface HangszerSynthPanelView : NSView {
@public
	panel::Owner owner;
	panel::Layout layout;
	// What is being dragged: the knob moved sideways and the one moved up and down (-1: none).
	int dragged[2];
	float perPoint[2], startValue[2];    // how far they turn per point of mouse movement, and from where
	NSPoint grabbedAt;
	NSPopUpButton *sounds;
	NSTimer *timer;
}
@end

static NSColor *colour(int rgb, CGFloat alpha = 1.0) {
	return [NSColor colorWithSRGBRed:((rgb >> 16) & 255) / 255.0 green:((rgb >> 8) & 255) / 255.0 blue:(rgb & 255) / 255.0 alpha:alpha];
}

static void write(NSString *text, CGFloat x, CGFloat y, CGFloat width, CGFloat size, NSFontWeight weight, NSColor *ink) {
	NSMutableParagraphStyle *centred = [[NSMutableParagraphStyle alloc] init];
	centred.alignment = NSTextAlignmentCenter;
	[text drawInRect:NSMakeRect(x, y, width, size + 6)
		withAttributes:@{ NSFontAttributeName : [NSFont systemFontOfSize:size weight:weight], NSForegroundColorAttributeName : ink, NSParagraphStyleAttributeName : centred }];
}

@implementation HangszerSynthPanelView

- (instancetype)initWithOwner:(panel::Owner)who {
	panel::Layout made = panel::make_layout();
	self = [super initWithFrame:NSMakeRect(0, 0, made.width, made.height)];
	if (self) {
		owner = who;
		layout = made;
		dragged[0] = dragged[1] = -1;
		self.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
		sounds = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(made.width - panel::MARGIN - 180, 9, 180, 26) pullsDown:YES];
		[sounds addItemWithTitle:@"Ready-made sounds"];    // the title of a pull-down menu
		for (const synth::Preset &preset : synth::PRESETS) {
			[sounds addItemWithTitle:@(preset.name)];
		}
		sounds.target = self;
		sounds.action = @selector(choose:);
		[self addSubview:sounds];
	}
	return self;
}

- (BOOL)isFlipped { return YES; }    // y counts downwards, like the layout
- (BOOL)acceptsFirstMouse:(NSEvent *)event { return YES; }

- (void)choose:(NSPopUpButton *)menu {
	const NSInteger index = menu.indexOfSelectedItem - 1;
	if (index < 0 || index >= synth::PRESET_COUNT) {
		return;
	}
	for (int i = 0; i < synth::PARAM_COUNT; i++) {
		owner.grab(owner.context, i);
		owner.turn(owner.context, i, synth::to_position(i, synth::PRESETS[index].values[i]));
		owner.release(owner.context, i);
	}
	self.needsDisplay = YES;
}

- (void)refresh:(NSTimer *)t {    // follows automation and knobs moved in the host
	self.needsDisplay = YES;
}

- (void)drawRect:(NSRect)dirty {
	using namespace panel;
	[colour(0x1B1D22) setFill];
	NSRectFill(self.bounds);
	write(@"HANGSZER SYNTH", MARGIN, 13, 160, 14, NSFontWeightBold, colour(0xEDEAE3));
	for (int r = 0; r < 2; r++) {
		const CGFloat y = HEADER + r * ROW;
		[colour(0xFFFFFF, 0.07) setFill];
		NSRectFillUsingOperation(NSMakeRect(MARGIN, y - 6, layout.width - 2 * MARGIN, 1), NSCompositingOperationSourceOver);
		write(r == 0 ? @"1" : @"2", MARGIN - 4, y + SECTION_TITLE + CELL_H + GRAPH_EXTRA / 2 - 14, 22, 20, NSFontWeightBold, colour(0x8A8F99));
	}
	for (const Section &section : layout.sections) {
		write(@(section.title), section.x, section.y, section.width, 10, NSFontWeightSemibold, colour(section.colour));
		[colour(section.colour, 0.08) setFill];
		[[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(section.x + 1, section.y + SECTION_TITLE - 3, section.width - 2, 2 * CELL_H + GRAPH_EXTRA + 6) xRadius:6 yRadius:6] fill];
		if (section.graph != NONE) {
			[self drawGraph:section];
		}
	}
	for (const Control &control : layout.controls) {
		[self drawKnob:control colour:layout.sections[control.section].colour];
	}
}

- (void)drawKnob:(const panel::Control &)control colour:(int)tint {
	const float position = owner.get(owner.context, control.id);
	const NSPoint centre = NSMakePoint(control.x + panel::CELL_W / 2, control.y + 22);
	// The ring runs from bottom left, over the top, to bottom right. (This view counts y downwards, so do the angles.)
	const CGFloat first = 135, span = 270;
	const bool two_way = control.id == synth::OCTAVE_2 || control.id == synth::BRILLIANCE;
	const CGFloat from = two_way ? 0.5 : 0.0;    // "no change" is in the middle for these
	auto arc = [&](CGFloat a, CGFloat b, NSColor *ink) {
		NSBezierPath *path = [NSBezierPath bezierPath];
		[path appendBezierPathWithArcWithCenter:centre radius:18 startAngle:first + span * a endAngle:first + span * b clockwise:NO];
		path.lineWidth = 3;
		path.lineCapStyle = NSLineCapStyleRound;
		[ink setStroke];
		[path stroke];
	};
	arc(0, 1, colour(0x0E0F12));
	if (std::fabs(position - from) > 0.002) {
		arc(std::fmin(from, position), std::fmax(from, position), colour(tint));
	}
	[colour(0x34373F) setFill];
	[[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(centre.x - 13, centre.y - 13, 26, 26)] fill];
	const CGFloat angle = (first + span * position) * M_PI / 180.0;
	NSBezierPath *pointer = [NSBezierPath bezierPath];
	[pointer moveToPoint:NSMakePoint(centre.x + 4 * std::cos(angle), centre.y + 4 * std::sin(angle))];
	[pointer lineToPoint:NSMakePoint(centre.x + 12 * std::cos(angle), centre.y + 12 * std::sin(angle))];
	pointer.lineWidth = 2.5;
	pointer.lineCapStyle = NSLineCapStyleRound;
	[colour(0xEDEAE3) setStroke];
	[pointer stroke];

	char text[32];
	synth::to_text(control.id, position, text, sizeof(text));
	write(@(control.label), control.x - 3, control.y + 43, panel::CELL_W + 6, 9.5, NSFontWeightMedium, colour(0xDADDE3));
	write(@(text), control.x - 3, control.y + 56, panel::CELL_W + 6, 8.5, NSFontWeightRegular, colour(0x9298A3));
}

- (void)drawGraph:(const panel::Section &)section {
	using namespace panel;
	const Box at = graph_box(section);
	const NSRect box = NSMakeRect(at.x, at.y, at.width, at.height);
	[colour(0x0E0F12) setFill];
	[[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(box, -4, -3) xRadius:4 yRadius:4] fill];
	std::vector<GraphHandle> handles;
	const std::vector<GraphPoint> points = graph_points(section.graph, section.layer, [&](int id) { return owner.get(owner.context, id); }, &handles);
	auto place = [&](const GraphPoint &p) { return NSMakePoint(box.origin.x + p.x * box.size.width, NSMaxY(box) - p.y * box.size.height); };
	const CGFloat floor = section.graph == SWEEP_GRAPH ? NSMidY(box) : NSMaxY(box);
	if (section.graph == SWEEP_GRAPH) {    // where the cut-off sliders are
		NSBezierPath *middle = [NSBezierPath bezierPath];
		[middle moveToPoint:NSMakePoint(box.origin.x, floor)];
		[middle lineToPoint:NSMakePoint(NSMaxX(box), floor)];
		const CGFloat dashes[2] = { 3, 3 };
		[middle setLineDash:dashes count:2 phase:0];
		[colour(0xFFFFFF, 0.22) setStroke];
		[middle stroke];
	}
	NSBezierPath *line = [NSBezierPath bezierPath];
	[line moveToPoint:place(points.front())];
	for (const GraphPoint &p : points) {
		[line lineToPoint:place(p)];
	}
	NSBezierPath *area = [line copy];
	[area lineToPoint:NSMakePoint(place(points.back()).x, floor)];
	[area lineToPoint:NSMakePoint(box.origin.x, floor)];
	[area closePath];
	[colour(section.colour, 0.18) setFill];
	[area fill];
	[colour(section.colour) setStroke];
	line.lineWidth = 1.5;
	line.lineJoinStyle = NSLineJoinStyleRound;
	[line stroke];
	for (const GraphHandle &handle : handles) {
		const NSPoint centre = place(handle.at);
		const bool holding = (dragged[0] >= 0 || dragged[1] >= 0) && dragged[0] == handle.x_id && dragged[1] == handle.y_id;
		const CGFloat r = holding ? 5.5 : 4;
		NSBezierPath *dot = [NSBezierPath bezierPathWithOvalInRect:NSMakeRect(centre.x - r, centre.y - r, 2 * r, 2 * r)];
		[(holding ? colour(0xEDEAE3) : colour(0x0E0F12)) setFill];
		[dot fill];
		dot.lineWidth = 1.5;
		[colour(0xEDEAE3) setStroke];
		[dot stroke];
	}
}

- (int)knobAt:(NSPoint)point {
	for (size_t i = 0; i < layout.controls.size(); i++) {
		const panel::Control &c = layout.controls[i];
		if (point.x >= c.x && point.x < c.x + panel::CELL_W && point.y >= c.y && point.y < c.y + panel::CELL_H) {
			return static_cast<int>(i);
		}
	}
	return -1;
}

// The graph point nearest to the mouse, if one is close enough to take hold of.
- (BOOL)handleAt:(NSPoint)point into:(panel::GraphHandle &)found box:(panel::Box &)foundBox {
	CGFloat nearest = 11;
	BOOL any = NO;
	for (const panel::Section &section : layout.sections) {
		if (section.graph == panel::NONE) {
			continue;
		}
		const panel::Box box = panel::graph_box(section);
		std::vector<panel::GraphHandle> handles;
		panel::graph_points(section.graph, section.layer, [&](int id) { return owner.get(owner.context, id); }, &handles);
		for (const panel::GraphHandle &handle : handles) {
			const CGFloat away = std::hypot(point.x - (box.x + handle.at.x * box.width), point.y - (box.y + (1 - handle.at.y) * box.height));
			if (away < nearest) {
				nearest = away;
				found = handle;
				foundBox = box;
				any = YES;
			}
		}
	}
	return any;
}

- (void)mouseDown:(NSEvent *)event {
	const NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
	panel::GraphHandle handle;
	panel::Box box;
	const int knob = [self knobAt:point];
	if (knob >= 0) {    // a knob only goes up and down: 180 points of dragging is its whole range
		dragged[0] = -1;
		dragged[1] = layout.controls[knob].id;
		perPoint[0] = 0;
		perPoint[1] = 1.0f / 180.0f;
	} else if ([self handleAt:point into:handle box:box]) {    // a graph point stays under the mouse
		dragged[0] = handle.x_id;
		dragged[1] = handle.y_id;
		perPoint[0] = handle.per_x / box.width;
		perPoint[1] = handle.per_y / box.height;
	} else {
		return;
	}
	grabbedAt = point;
	for (int axis = 0; axis < 2; axis++) {
		const int id = dragged[axis];
		if (id >= 0) {
			owner.grab(owner.context, id);
			if (event.clickCount == 2) {
				owner.turn(owner.context, id, synth::default_position(id));
			}
			startValue[axis] = owner.get(owner.context, id);
		}
	}
	if (event.clickCount == 2) {
		[self letGo];
	}
	self.needsDisplay = YES;
}

- (void)mouseDragged:(NSEvent *)event {
	const NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
	const float fine = (event.modifierFlags & NSEventModifierFlagShift) ? 0.2f : 1.0f;    // Shift: fine adjustment
	const float moved[2] = { float(point.x - grabbedAt.x), float(grabbedAt.y - point.y) };
	for (int axis = 0; axis < 2; axis++) {
		if (dragged[axis] >= 0) {
			owner.turn(owner.context, dragged[axis], synth::clamp01(startValue[axis] + moved[axis] * perPoint[axis] * fine));
		}
	}
	self.needsDisplay = YES;
}

- (void)letGo {
	for (int &id : dragged) {
		if (id >= 0) {
			owner.release(owner.context, id);
			id = -1;
		}
	}
	self.needsDisplay = YES;
}

- (void)mouseUp:(NSEvent *)event {
	[self letGo];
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

void attach(void *handle, void *parent) {
	[(__bridge NSView *)parent addSubview:(__bridge HangszerSynthPanelView *)handle];
}

void show(void *handle, bool visible) {
	HangszerSynthPanelView *view = (__bridge HangszerSynthPanelView *)handle;
	view.hidden = !visible;
	[view->timer invalidate];
	view->timer = visible ? [NSTimer scheduledTimerWithTimeInterval:1.0 / 20 target:view selector:@selector(refresh:) userInfo:nil repeats:YES] : nil;
}

}
