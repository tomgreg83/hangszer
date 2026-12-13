// A small painter that draws into plain memory, so the panel looks the same on every system: smooth shapes, fades,
// shadows and text. Distances are in the panel's points; the picture has `scale` pixels per point.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "font_michroma.h"

namespace paint {

inline constexpr float PI = 3.14159265f;

struct Point {
	float x, y;
};

struct Colour {
	float r, g, b, a;
};

inline Colour rgb(int value, float alpha = 1.0f) {
	return { ((value >> 16) & 255) / 255.0f, ((value >> 8) & 255) / 255.0f, (value & 255) / 255.0f, alpha };
}

// Outlines to be filled. Where two of them turn the same way and overlap, the overlap is filled once.
struct Path {
	std::vector<std::vector<Point>> loops;

	void move_to(float x, float y) { loops.push_back({ { x, y } }); }
	void line_to(float x, float y) { loops.back().push_back({ x, y }); }

	void quad_to(float cx, float cy, float x, float y) {
		const Point from = loops.back().back();
		for (int i = 1; i <= 8; i++) {
			const float t = i / 8.0f, u = 1 - t;
			line_to(u * u * from.x + 2 * u * t * cx + t * t * x, u * u * from.y + 2 * u * t * cy + t * t * y);
		}
	}

	void cubic_to(float ax, float ay, float bx, float by, float x, float y) {
		const Point from = loops.back().back();
		for (int i = 1; i <= 12; i++) {
			const float t = i / 12.0f, u = 1 - t;
			line_to(u * u * u * from.x + 3 * u * u * t * ax + 3 * u * t * t * bx + t * t * t * x,
					u * u * u * from.y + 3 * u * u * t * ay + 3 * u * t * t * by + t * t * t * y);
		}
	}

	// Points of an arc, angles in radians, added to the loop being drawn.
	void arc(float x, float y, float radius, float from, float to) {
		const int steps = 2 + static_cast<int>(std::fabs(to - from) * std::sqrt(std::fabs(radius)) * 2.0f);
		for (int i = 0; i <= steps; i++) {
			const float a = from + (to - from) * i / steps;
			line_to(x + radius * std::cos(a), y + radius * std::sin(a));
		}
	}

	static Path round_rect(float x, float y, float w, float h, float r) {
		Path p;
		p.move_to(x + r, y);
		p.arc(x + w - r, y + r, r, -PI / 2, 0);
		p.arc(x + w - r, y + h - r, r, 0, PI / 2);
		p.arc(x + r, y + h - r, r, PI / 2, PI);
		p.arc(x + r, y + r, r, PI, 1.5f * PI);
		return p;
	}

	static Path rect(float x, float y, float w, float h) {
		Path p;
		p.move_to(x, y);
		p.line_to(x + w, y);
		p.line_to(x + w, y + h);
		p.line_to(x, y + h);
		return p;
	}

	static Path circle(float x, float y, float r) {
		Path p;
		p.move_to(x + r, y);
		p.arc(x, y, r, 0, 2 * PI);
		return p;
	}

	// A thick straight line with round ends.
	void capsule(Point a, Point b, float width) {
		const float r = width / 2, along = std::atan2(b.y - a.y, b.x - a.x);
		loops.push_back({});
		arc(b.x, b.y, r, along - PI / 2, along + PI / 2);
		arc(a.x, a.y, r, along + PI / 2, along + 1.5f * PI);
	}

	// A thick line through all the points, with round joints and ends.
	static Path stroke(const std::vector<Point> &points, float width) {
		Path p;
		for (size_t i = 1; i < points.size(); i++) {
			p.capsule(points[i - 1], points[i], width);
		}
		return p;
	}

	static Path thick_arc(float x, float y, float radius, float from, float to, float width) {
		std::vector<Point> line;
		const int steps = 2 + static_cast<int>(std::fabs(to - from) * 8);
		for (int i = 0; i <= steps; i++) {
			const float a = from + (to - from) * i / steps;
			line.push_back({ x + radius * std::cos(a), y + radius * std::sin(a) });
		}
		return stroke(line, width);
	}
};

// How much of each pixel a shape covers, 0..1, in a box of pixels.
struct Mask {
	int x = 0, y = 0, w = 0, h = 0;
	std::vector<float> cover;
	float at(int px, int py) const { return cover[static_cast<size_t>(py) * w + px]; }
};

// A picture of 0xAARRGGBB pixels, colours already times alpha: what Windows, X11 and the Mac can all show.
struct Picture {
	int w = 0, h = 0;
	std::vector<uint32_t> pixels;

	Picture() = default;
	Picture(int width, int height) : w(width), h(height), pixels(static_cast<size_t>(width) * height, 0) {}

	void blend(int x, int y, const Colour &c, float cover) {
		if (x < 0 || y < 0 || x >= w || y >= h) {
			return;
		}
		const float alpha = c.a * cover;
		if (alpha <= 0.002f) {
			return;
		}
		uint32_t &pixel = pixels[static_cast<size_t>(y) * w + x];
		const float keep = 1 - alpha;
		auto mix = [&](int shift, float value) {
			const float under = static_cast<float>((pixel >> shift) & 255);
			const float out = value * 255.0f * alpha + under * keep;
			return static_cast<uint32_t>(out < 255.0f ? out + 0.5f : 255.0f) << shift;
		};
		pixel = mix(24, 1.0f) | mix(16, c.r) | mix(8, c.g) | mix(0, c.b);
	}
};

struct Canvas : Picture {
	float scale = 1.0f;

	Canvas() = default;
	Canvas(float width, float height, float pixels_per_point) :
			Picture(static_cast<int>(width * pixels_per_point + 0.5f), static_cast<int>(height * pixels_per_point + 0.5f)), scale(pixels_per_point) {}

	// Works out the coverage from the signed area each edge sweeps in the pixels it crosses. `pad`: empty pixels
	// around the shape, for a blur to spread into.
	Mask mask(const Path &path, int pad = 0) const {
		Mask m;
		float low_x = 1e9f, low_y = 1e9f, high_x = -1e9f, high_y = -1e9f;
		for (const auto &loop : path.loops) {
			for (const Point &p : loop) {
				low_x = std::min(low_x, p.x * scale);
				low_y = std::min(low_y, p.y * scale);
				high_x = std::max(high_x, p.x * scale);
				high_y = std::max(high_y, p.y * scale);
			}
		}
		if (high_x < low_x) {
			return m;
		}
		m.x = static_cast<int>(std::floor(low_x)) - pad;
		m.y = static_cast<int>(std::floor(low_y)) - pad;
		m.w = static_cast<int>(std::ceil(high_x)) - m.x + pad + 1;
		m.h = static_cast<int>(std::ceil(high_y)) - m.y + pad + 1;
		const int stride = m.w + 2;
		std::vector<float> sweep(static_cast<size_t>(stride) * m.h, 0.0f);
		for (const auto &loop : path.loops) {
			for (size_t i = 0; i < loop.size(); i++) {
				const Point &from = loop[i], &to = loop[(i + 1) % loop.size()];
				float x0 = from.x * scale - m.x, y0 = from.y * scale - m.y, x1 = to.x * scale - m.x, y1 = to.y * scale - m.y;
				if (y0 == y1) {
					continue;
				}
				float way = 1;
				if (y0 > y1) {
					std::swap(x0, x1);
					std::swap(y0, y1);
					way = -1;
				}
				const float slope = (x1 - x0) / (y1 - y0);
				float x = x0;
				for (int y = static_cast<int>(y0); y < m.h && y < y1; y++) {
					const float tall = std::min(y + 1.0f, y1) - std::max(static_cast<float>(y), y0);
					const float next = x + slope * tall;
					const float d = tall * way;
					const float left = std::max(0.0f, std::min(x, next)), right = std::max(left, std::max(x, next));
					const float first = std::floor(left), last = std::ceil(right);
					const int a = static_cast<int>(first), b = static_cast<int>(last);
					float *row = &sweep[static_cast<size_t>(y) * stride];
					if (b <= a + 1) {
						const float middle = 0.5f * (left + right) - first;
						row[a] += d - d * middle;
						row[a + 1] += d * middle;
					} else {
						const float per = 1 / (right - left), into = left - first, out = right - last + 1;
						const float head = 0.5f * per * (1 - into) * (1 - into), tail = 0.5f * per * out * out;
						row[a] += d * head;
						if (b == a + 2) {
							row[a + 1] += d * (1 - head - tail);
						} else {
							const float second = per * (1.5f - into);
							row[a + 1] += d * (second - head);
							for (int k = a + 2; k < b - 1; k++) {
								row[k] += d * per;
							}
							row[b - 1] += d * (1 - (second + (b - a - 3) * per) - tail);
						}
						row[b] += d * tail;
					}
					x = next;
				}
			}
		}
		m.cover.resize(static_cast<size_t>(m.w) * m.h);
		for (int y = 0; y < m.h; y++) {
			float sum = 0;
			for (int x = 0; x < m.w; x++) {
				sum += sweep[static_cast<size_t>(y) * stride + x];
				m.cover[static_cast<size_t>(y) * m.w + x] = std::min(std::fabs(sum), 1.0f);
			}
		}
		return m;
	}

	// Paints through a mask. `paint(x, y)` gives the colour at a place, in points.
	template <typename Paint>
	void fill_with(const Mask &m, Paint paint) {
		const int from_x = std::max(0, -m.x), from_y = std::max(0, -m.y);
		const int to_x = std::min(m.w, w - m.x), to_y = std::min(m.h, h - m.y);
		for (int y = from_y; y < to_y; y++) {
			for (int x = from_x; x < to_x; x++) {
				const float cover = m.at(x, y);
				if (cover > 0.002f) {
					blend(m.x + x, m.y + y, paint((m.x + x + 0.5f) / scale, (m.y + y + 0.5f) / scale), cover);
				}
			}
		}
	}

	void fill(const Mask &m, Colour c) {
		fill_with(m, [c](float, float) { return c; });
	}
	void fill(const Path &path, Colour c) { fill(mask(path), c); }
	void fill_rect(float x, float y, float width, float height, Colour c) { fill(Path::rect(x, y, width, height), c); }

	// From `top` at height y0 to `bottom` at y1.
	void fade(const Path &path, float y0, float y1, Colour top, Colour bottom) {
		fill_with(mask(path), [=](float, float y) {
			const float t = std::max(0.0f, std::min((y - y0) / (y1 - y0), 1.0f));
			return Colour{ top.r + (bottom.r - top.r) * t, top.g + (bottom.g - top.g) * t, top.b + (bottom.b - top.b) * t, top.a + (bottom.a - top.a) * t };
		});
	}

	// The soft shape a path casts, `drop` points lower.
	void shadow(const Path &path, float drop, float blur, Colour c) {
		const int reach = std::max(1, static_cast<int>(blur * scale / 2 + 0.5f));
		Mask m = mask(path, 3 * reach);
		std::vector<float> line(static_cast<size_t>(std::max(m.w, m.h)));
		auto pass = [&](float *first, int step, int length) {
			for (int i = 0; i < length; i++) {
				line[i] = first[i * step];
			}
			float sum = 0;
			for (int i = -reach; i < length; i++) {
				sum += i + reach < length ? line[i + reach] : 0.0f;
				sum -= i - reach - 1 >= 0 ? line[i - reach - 1] : 0.0f;
				if (i >= 0) {
					first[i * step] = sum / (2 * reach + 1);
				}
			}
		};
		for (int round = 0; round < 3; round++) {    // three even blurs come close to a soft one
			for (int y = 0; y < m.h; y++) {
				pass(&m.cover[static_cast<size_t>(y) * m.w], 1, m.w);
			}
			for (int x = 0; x < m.w; x++) {
				pass(&m.cover[x], m.w, m.h);
			}
		}
		m.y += static_cast<int>(drop * scale + 0.5f);
		fill(m, c);
	}

	// Lays a small picture over this one, its top left at a place in points.
	void draw(const Picture &sprite, float x, float y) {
		const int px = static_cast<int>(std::floor(x * scale + 0.5f)), py = static_cast<int>(std::floor(y * scale + 0.5f));
		for (int j = 0; j < sprite.h; j++) {
			for (int i = 0; i < sprite.w; i++) {
				const uint32_t p = sprite.pixels[static_cast<size_t>(j) * sprite.w + i];
				const float a = (p >> 24) / 255.0f;
				if (a > 0) {    // its colours are already times alpha
					const float back = 1 / (255.0f * a);
					blend(px + i, py + j, { ((p >> 16) & 255) * back, ((p >> 8) & 255) * back, (p & 255) * back, a }, 1.0f);
				}
			}
		}
	}

	// Puts a part of another picture of the same size back, a box in points.
	void restore(const Picture &from, float x, float y, float width, float height) {
		const int left = std::max(0, static_cast<int>(std::floor(x * scale))), top = std::max(0, static_cast<int>(std::floor(y * scale)));
		const int right = std::min(w, static_cast<int>(std::ceil((x + width) * scale))), bottom = std::min(h, static_cast<int>(std::ceil((y + height) * scale)));
		for (int row = top; row < bottom; row++) {
			std::memcpy(&pixels[static_cast<size_t>(row) * w + left], &from.pixels[static_cast<size_t>(row) * w + left], (right - left) * sizeof(uint32_t));
		}
	}
};

// Text. Sizes are in points, as type is usually measured; `bold` thickens the one weight there is.
inline float text_width(const std::string &words, float size) {
	float units = 0;
	for (unsigned char c : words) {
		if (c >= 32 && c < 127) {
			units += michroma::LETTERS[c - 32].advance;
		}
	}
	return units * size / michroma::UNITS;
}

inline Path text_path(const std::string &words, float x, float baseline, float size) {
	Path path;
	const float k = size / michroma::UNITS;
	for (unsigned char c : words) {
		if (c < 32 || c >= 127) {
			continue;
		}
		const michroma::Letter &letter = michroma::LETTERS[c - 32];
		for (int i = letter.first; i < letter.first + letter.count; i++) {
			const michroma::Step &s = michroma::STEPS[i];
			if (s.kind == 0) {
				path.move_to(x + s.a * k, baseline - s.b * k);
			} else if (s.kind == 1) {
				path.line_to(x + s.a * k, baseline - s.b * k);
			} else {
				path.quad_to(x + s.a * k, baseline - s.b * k, x + s.c * k, baseline - s.d * k);
			}
		}
		x += letter.advance * k;
	}
	return path;
}

// One line, centred between x and x + width, its top at y. Words too wide for that are set a little smaller. It has a
// dark edge below, as if printed on metal.
inline void text(Canvas &canvas, const std::string &words, float x, float y, float width, float size, bool bold, Colour ink) {
	float wide = text_width(words, size);
	if (wide > width - 1) {
		size *= (width - 1) / wide;
		wide = width - 1;
	}
	const float left = x + (width - wide) / 2, baseline = y + size * michroma::ASCENDER / michroma::UNITS;
	const Path letters = text_path(words, left, baseline, size);
	Mask m = canvas.mask(letters, 2);
	if (bold && m.w > 0) {    // the letters' edges drawn as a line too, and the two joined
		Path edges;
		for (const auto &loop : letters.loops) {
			for (size_t i = 0; i < loop.size(); i++) {
				edges.capsule(loop[i], loop[(i + 1) % loop.size()], size * 0.07f);
			}
		}
		const Mask line = canvas.mask(edges, 2);
		for (int j = 0; j < m.h; j++) {
			for (int i = 0; i < m.w; i++) {
				const int u = m.x + i - line.x, v = m.y + j - line.y;
				if (u >= 0 && v >= 0 && u < line.w && v < line.h) {
					float &cover = m.cover[static_cast<size_t>(j) * m.w + i];
					cover = std::max(cover, line.at(u, v));
				}
			}
		}
	}
	const int drop = std::max(1, static_cast<int>(canvas.scale + 0.5f));
	m.y += drop;
	canvas.fill(m, { 0, 0, 0, 0.7f });
	m.y -= drop;
	canvas.fill(m, ink);
}

}
