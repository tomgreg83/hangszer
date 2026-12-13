// The plug-in's panel on a Mac: round knobs in three rows, and graphs with points to drag. Drag a knob up or down to turn
// it, double-click a knob or a point to put it back.
#import <Cocoa/Cocoa.h>

#include <cmath>

#include "panel.h"
#include "panel_art_mac.h"
#include "panel_layout.h"
#include "../engine/presets.h"

using panel_art::colour;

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
	NSImage *backdrop, *thumb;    // the painted, unmoving parts
}
@end

@implementation HangszerSynthPanelView

- (instancetype)initWithOwner:(panel::Owner)who {
	panel::Layout made = panel::make_layout();
	self = [super initWithFrame:NSMakeRect(0, 0, made.width, made.height)];
	if (self) {
		owner = who;
		layout = made;
		dragged[0] = dragged[1] = -1;
		panel_art::load_face([NSBundle bundleForClass:self.class]);
		const panel_art::Art art = panel_art::paint(layout);
		backdrop = art.backdrop;
		thumb = art.thumb;
		self.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
		sounds = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(made.width - panel::MARGIN - 180, 9, 180, 26) pullsDown:NO];    // shows the preset picked
		for (const synth::Preset &preset : synth::PRESETS) {
			[sounds addItemWithTitle:@(preset.name)];
		}
		sounds.bordered = NO;    // the button itself is painted on the backdrop
		sounds.font = panel_art::face(9);
		sounds.menu.font = panel_art::face(10);
		sounds.target = self;
		sounds.action = @selector(choose:);
		[self showPreset];
		[self addSubview:sounds];
	}
	return self;
}

- (BOOL)isFlipped { return YES; }    // y counts downwards, like the layout
- (BOOL)acceptsFirstMouse:(NSEvent *)event { return YES; }

- (void)choose:(NSPopUpButton *)menu {
	const NSInteger index = menu.indexOfSelectedItem;
	if (index < 0 || index >= synth::PRESET_COUNT) {
		return;
	}
	owner.pick(owner.context, static_cast<int>(index));
	for (int i = 0; i < synth::PARAM_COUNT; i++) {
		if (!synth::preset_sets(i)) {
			continue;    // the loudness and the arpeggiator stay as they were set
		}
		owner.grab(owner.context, i);
		owner.turn(owner.context, i, synth::to_position(i, synth::PRESETS[index].values[i]));
		owner.release(owner.context, i);
	}
	self.needsDisplay = YES;
}

- (void)showPreset {
	const NSInteger index = owner.preset(owner.context);
	if (sounds.indexOfSelectedItem != index) {
		[sounds selectItemAtIndex:index];
	}
}

- (void)refresh:(NSTimer *)t {    // follows automation, knobs moved in the host and a project being loaded
	[self showPreset];
	self.needsDisplay = YES;
}

- (void)drawRect:(NSRect)dirty {
	panel_art::draw(backdrop, self.bounds);
	for (const panel::Section &section : layout.sections) {
		if (section.graph != panel::NONE) {
			[self drawGraph:section];
		}
	}
	for (const panel::Control &control : layout.controls) {
		[self drawKnob:control colour:layout.sections[control.section].colour];
	}
}

// What changes on a control: its ring, its pointer and its number.
- (void)drawKnob:(const panel::Control &)control colour:(int)tint {
	const float position = owner.get(owner.context, control.id);
	const NSPoint centre = panel_art::centre_of(control);
	char words[32];
	synth::to_text(control.id, position, words, sizeof(words));
	if (control.big) {
		panel_art::text(@(words), control.x, control.y + 86, control.width, 9, false, colour(0xC3C9D4));
	} else {
		panel_art::text(@(words), control.x - 2, control.y + 57, panel::CELL_W + 4, 8, false, colour(0xCBD1DC));
	}
	if (synth::is_switch(control.id)) {    // a two-way switch, clicked rather than turned
		const bool on = position > 0.5f;
		const NSRect slot = NSMakeRect(centre.x - 17, centre.y - 9, 34, 18);
		[(on ? colour(tint) : colour(0x07080A)) setFill];
		[[NSBezierPath bezierPathWithRoundedRect:slot xRadius:9 yRadius:9] fill];
		[colour(0xFFFFFF, 0.2) setStroke];
		[[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(slot, -0.5, -0.5) xRadius:9.5 yRadius:9.5] stroke];
		panel_art::draw(thumb, NSMakeRect(centre.x + (on ? 0.5 : -15.5), centre.y - 7.5, 15, 15));
		return;
	}
	// The ring runs from bottom left, over the top, to bottom right. (This view counts y downwards, so do the angles.)
	const CGFloat first = 135, span = 270;
	const int id = control.id;
	const bool two_way = id == synth::OCTAVE_1 || id == synth::OCTAVE_2 || id == synth::BRILLIANCE || (id >= synth::LOW_BRIGHT && id <= synth::HIGH_LOUD);
	const CGFloat from = two_way ? 0.5 : 0.0;    // "no change" is in the middle for these
	if (std::fabs(position - from) > 0.002) {
		NSBezierPath *path = [NSBezierPath bezierPath];
		[path appendBezierPathWithArcWithCenter:centre
										 radius:control.big ? panel_art::BIG_RING : panel_art::RING
									 startAngle:first + span * std::fmin(from, position)
									   endAngle:first + span * std::fmax(from, position)
									  clockwise:NO];
		path.lineWidth = control.big ? 4 : 3.5;
		path.lineCapStyle = NSLineCapStyleRound;
		[colour(tint) setStroke];
		[path stroke];
	}
	const float radius = control.big ? panel_art::BIG_KNOB : panel_art::KNOB;
	const CGFloat angle = (first + span * position) * M_PI / 180.0;
	NSBezierPath *pointer = [NSBezierPath bezierPath];
	[pointer moveToPoint:NSMakePoint(centre.x + radius * 0.3 * std::cos(angle), centre.y + radius * 0.3 * std::sin(angle))];
	[pointer lineToPoint:NSMakePoint(centre.x + (radius - 2) * std::cos(angle), centre.y + (radius - 2) * std::sin(angle))];
	pointer.lineWidth = control.big ? 3.5 : 2.5;
	pointer.lineCapStyle = NSLineCapStyleRound;
	[(control.bright || control.big ? colour(0x101217) : colour(0xF4F5F7)) setStroke];
	[pointer stroke];
}

- (void)drawGraph:(const panel::Section &)section {
	using namespace panel;
	const Box at = graph_box(section);
	const NSRect box = NSMakeRect(at.x, at.y, at.width, at.height);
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
	[colour(section.colour, 0.2) setFill];
	[area fill];
	[colour(section.colour) setStroke];
	line.lineWidth = 1.75;
	line.lineJoinStyle = NSLineJoinStyleRound;
	[NSGraphicsContext saveGraphicsState];
	NSShadow *glow = [[NSShadow alloc] init];
	glow.shadowBlurRadius = 6;
	glow.shadowColor = colour(section.colour, 0.9);
	[glow set];
	[line stroke];
	[NSGraphicsContext restoreGraphicsState];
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
		if (point.x >= c.x && point.x < c.x + c.width && point.y >= c.y && point.y < c.y + c.height) {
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
	if (knob >= 0 && synth::is_switch(layout.controls[knob].id)) {
		const int id = layout.controls[knob].id;
		owner.grab(owner.context, id);
		owner.turn(owner.context, id, owner.get(owner.context, id) > 0.5f ? 0.0f : 1.0f);
		owner.release(owner.context, id);
		self.needsDisplay = YES;
		return;
	}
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
