#include "dice_fx.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include <irrlicht.h>

namespace ygo {
namespace {
using Point = irr::core::vector2df;
using Color = irr::video::SColor;

constexpr float PI = 3.14159265358979323846f;
constexpr auto ANIMATION_LENGTH = std::chrono::milliseconds(2900);

Point Transform(Point point, Point center, float angle, float scale) {
	const float cosine = std::cos(angle) * scale;
	const float sine = std::sin(angle) * scale;
	return { center.X + point.X * cosine - point.Y * sine,
		center.Y + point.X * sine + point.Y * cosine };
}

void DrawPolygon(irr::video::IVideoDriver* driver, irr::video::SMaterial& material,
		const std::vector<Point>& points, Color color) {
	if(points.size() < 3 || points.size() > 65535)
		return;
	std::vector<irr::video::S3DVertex> vertices;
	vertices.reserve(points.size());
	for(const auto& point : points)
		vertices.emplace_back(irr::core::vector3df(point.X, point.Y, 0.f),
			irr::core::vector3df(0.f, 0.f, -1.f), color, irr::core::vector2df(0.f, 0.f));
	std::vector<irr::u16> indices;
	indices.reserve((points.size() - 2) * 3);
	for(irr::u16 i = 1; i + 1 < points.size(); ++i) {
		indices.push_back(0);
		indices.push_back(i);
		indices.push_back(i + 1);
	}
	driver->setMaterial(material);
	driver->draw2DVertexPrimitiveList(vertices.data(), static_cast<irr::u32>(vertices.size()),
		indices.data(), static_cast<irr::u32>(indices.size() / 3), irr::video::EVT_STANDARD,
		irr::scene::EPT_TRIANGLES, irr::video::EIT_16BIT);
}

std::array<Point, 4> MakeLineQuad(Point from, Point to, float width) {
	const Point delta = to - from;
	const float length = std::sqrt(delta.X * delta.X + delta.Y * delta.Y);
	if(length < 0.01f)
		return {};
	const Point normal(-delta.Y * width / (2.f * length), delta.X * width / (2.f * length));
	return {{ from + normal, to + normal, to - normal, from - normal }};
}

void DrawQuads(irr::video::IVideoDriver* driver, irr::video::SMaterial& material,
		const std::vector<std::array<Point, 4>>& quads, Color color) {
	if(quads.empty() || quads.size() * 4 > 65535)
		return;
	std::vector<irr::video::S3DVertex> vertices;
	std::vector<irr::u16> indices;
	vertices.reserve(quads.size() * 4);
	indices.reserve(quads.size() * 6);
	for(const auto& quad : quads) {
		const auto base = static_cast<irr::u16>(vertices.size());
		for(const auto& point : quad)
			vertices.emplace_back(irr::core::vector3df(point.X, point.Y, 0.f),
				irr::core::vector3df(0.f, 0.f, -1.f), color, irr::core::vector2df(0.f, 0.f));
		indices.insert(indices.end(), {base, static_cast<irr::u16>(base + 1), static_cast<irr::u16>(base + 2),
			base, static_cast<irr::u16>(base + 2), static_cast<irr::u16>(base + 3)});
	}
	driver->setMaterial(material);
	driver->draw2DVertexPrimitiveList(vertices.data(), static_cast<irr::u32>(vertices.size()),
		indices.data(), static_cast<irr::u32>(indices.size() / 3), irr::video::EVT_STANDARD,
		irr::scene::EPT_TRIANGLES, irr::video::EIT_16BIT);
}

void DrawLine(irr::video::IVideoDriver* driver, irr::video::SMaterial& material,
		Point from, Point to, float width, Color color) {
	DrawQuads(driver, material, { MakeLineQuad(from, to, width) }, color);
}

void DrawRing(irr::video::IVideoDriver* driver, irr::video::SMaterial& material,
		Point center, float radius, float rotation, Color color, float thickness, int segments) {
	std::vector<std::array<Point, 4>> quads;
	quads.reserve(segments);
	Point previous(center.X + std::cos(rotation) * radius, center.Y + std::sin(rotation) * radius);
	for(int i = 1; i <= segments; ++i) {
		const float angle = rotation + 2.f * PI * static_cast<float>(i) / segments;
		Point next(center.X + std::cos(angle) * radius, center.Y + std::sin(angle) * radius);
		quads.push_back(MakeLineQuad(previous, next, thickness));
		previous = next;
	}
	DrawQuads(driver, material, quads, color);
}

Point DiePoint(Point center, Point point, float angle, float size, float scale) {
	return Transform({ point.X * size, point.Y * size }, center, angle, scale);
}

void DrawDie(irr::video::IVideoDriver* driver, irr::video::SMaterial& material,
		Point center, float size, float angle, float scale, uint8_t result, float alpha) {
	const Point top(0.f, -0.72f), left(-1.f, -0.15f), right(1.f, -0.15f), faceCenter(0.f, 0.42f);
	const Point lowerLeft(-1.f, 0.92f), bottom(0.f, 1.49f), lowerRight(1.f, 0.92f);
	auto point = [&](Point p) { return DiePoint(center, p, angle, size, scale); };
	auto face = [&](std::initializer_list<Point> shape, Color color) {
		std::vector<Point> vertices;
		vertices.reserve(shape.size());
		for(auto p : shape) vertices.push_back(point(p));
		DrawPolygon(driver, material, vertices, color);
	};
	auto color = [alpha](irr::u32 r, irr::u32 g, irr::u32 b) {
		return Color(static_cast<irr::u32>(255.f * alpha), r, g, b);
	};

	// Shadow, two beveled sides, then the result face.
	face({ left, faceCenter, bottom, lowerLeft }, color(24, 8, 31));
	face({ right, lowerRight, bottom, faceCenter }, color(38, 10, 24));
	face({ top, right, faceCenter, left }, color(43, 27, 49));

	const Color edge = color(255, 64, 112);
	const std::array<std::pair<Point, Point>, 9> edges{{
		{top, right}, {right, lowerRight}, {lowerRight, bottom}, {bottom, lowerLeft},
		{lowerLeft, left}, {left, top}, {right, faceCenter}, {left, faceCenter}, {faceCenter, bottom}
	}};
	for(const auto& edgeLine : edges)
		DrawLine(driver, material, point(edgeLine.first), point(edgeLine.second), std::max(1.5f, size * 0.035f), edge);

	const Point axisU = right - top;
	const Point axisV = left - top;
	std::array<Point, 6> pips{};
	switch(result) {
	case 1: pips = {{{0.5f, 0.5f}}}; break;
	case 2: pips = {{{0.22f, 0.22f}, {0.78f, 0.78f}}}; break;
	case 3: pips = {{{0.22f, 0.22f}, {0.5f, 0.5f}, {0.78f, 0.78f}}}; break;
	case 4: pips = {{{0.22f, 0.22f}, {0.78f, 0.22f}, {0.22f, 0.78f}, {0.78f, 0.78f}}}; break;
	case 5: pips = {{{0.22f, 0.22f}, {0.78f, 0.22f}, {0.5f, 0.5f}, {0.22f, 0.78f}, {0.78f, 0.78f}}}; break;
	case 6: pips = {{{0.22f, 0.22f}, {0.78f, 0.22f}, {0.22f, 0.5f}, {0.78f, 0.5f}, {0.22f, 0.78f}, {0.78f, 0.78f}}}; break;
	default: pips = {{{0.22f, 0.22f}, {0.78f, 0.22f}, {0.5f, 0.5f}, {0.22f, 0.78f}, {0.78f, 0.78f}}}; break;
	}
	const size_t pipCount = std::min<size_t>(result, 6);
	for(size_t i = 0; i < pipCount; ++i) {
		const float u = pips[i].X;
		const float v = pips[i].Y;
		const Point facePosition = top + axisU * u + axisV * v;
		const Point pipCenter = point(facePosition);
		const float radius = std::max(2.3f, size * 0.085f);
		std::vector<Point> glow;
		for(int j = 0; j < 12; ++j) {
			const float a = 2.f * PI * j / 12.f;
			glow.emplace_back(pipCenter.X + std::cos(a) * radius * 1.7f,
				pipCenter.Y + std::sin(a) * radius * 1.7f);
		}
		DrawPolygon(driver, material, glow, color(255, 28, 72));
		std::vector<Point> pip;
		for(int j = 0; j < 12; ++j) {
			const float a = 2.f * PI * j / 12.f;
			pip.emplace_back(pipCenter.X + std::cos(a) * radius,
				pipCenter.Y + std::sin(a) * radius);
		}
		DrawPolygon(driver, material, pip, color(255, 221, 227));
	}
}
}

void DiceFX::Record(uint8_t player, const std::vector<uint8_t>& results) {
	std::lock_guard<std::mutex> lock(mutex_);
	latest_.player = player;
	latest_.results = results;
	++latest_.sequence;
	started_ = std::chrono::steady_clock::now();
	active_ = !results.empty();
}

void DiceFX::Draw(irr::video::IVideoDriver* driver, int width, int height) {
	if(!driver || width < 1 || height < 1)
		return;
	Roll roll;
	std::chrono::steady_clock::time_point started;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		if(!active_)
			return;
		roll = latest_;
		started = started_;
	}
	const auto elapsed = std::chrono::steady_clock::now() - started;
	if(elapsed >= ANIMATION_LENGTH) {
		std::lock_guard<std::mutex> lock(mutex_);
		if(latest_.sequence == roll.sequence)
			active_ = false;
		return;
	}

	const float t = std::chrono::duration<float>(elapsed).count();
	const float progress = std::clamp(t / std::chrono::duration<float>(ANIMATION_LENGTH).count(), 0.f, 1.f);
	const float fade = std::min(1.f, std::min(t / 0.22f, (1.f - progress) * 8.f));
	const float pulse = 0.5f + 0.5f * std::sin(t * 8.f);
	const Point center(width * 0.5f, height * 0.48f);

	irr::video::SMaterial material;
	material.Lighting = false;
	material.ZBuffer = irr::video::ECFN_NEVER;
	material.ZWriteEnable = false;
	material.BackfaceCulling = false;
	material.MaterialType = irr::video::EMT_TRANSPARENT_VERTEX_ALPHA;
	driver->setTransform(irr::video::ETS_WORLD, irr::core::IdentityMatrix);

	// A rotating crimson-violet seal and spokes, echoing a spell-card summoning circle.
	const float ringRotation = t * (progress < 0.75f ? 0.8f : 0.22f);
	const float ringScale = std::min(width, height) / 720.f;
	DrawRing(driver, material, center, 118.f * ringScale, ringRotation,
		Color(static_cast<irr::u32>(125.f * fade), 183, 35, 255), 2.5f, 48);
	DrawRing(driver, material, center, 139.f * ringScale, -ringRotation * 1.35f,
		Color(static_cast<irr::u32>((95.f + 55.f * pulse) * fade), 255, 38, 68), 1.8f, 48);
	std::vector<std::array<Point, 4>> runeTicks;
	runeTicks.reserve(24);
	for(int i = 0; i < 24; ++i) {
		const float angle = 2.f * PI * i / 24.f + ringRotation;
		const float inner = (i % 3 == 0 ? 104.f : 112.f) * ringScale;
		const float outer = (i % 3 == 0 ? 130.f : 121.f) * ringScale;
		runeTicks.push_back(MakeLineQuad(
			{center.X + std::cos(angle) * inner, center.Y + std::sin(angle) * inner},
			{center.X + std::cos(angle) * outer, center.Y + std::sin(angle) * outer},
			i % 3 == 0 ? 2.2f : 1.2f));
	}
	DrawQuads(driver, material, runeTicks, Color(static_cast<irr::u32>(110.f * fade), 222, 80, 255));
	for(int i = 0; i < 18; ++i) {
		const float angle = 2.f * PI * i / 18.f - ringRotation * 0.55f;
		const float radius = 155.f * ringScale + 7.f * std::sin(t * 5.f + i);
		const Point spark(center.X + std::cos(angle) * radius, center.Y + std::sin(angle) * radius);
		const float r = (i % 3 == 0 ? 3.f : 1.8f) * ringScale;
		DrawPolygon(driver, material, {{spark.X-r, spark.Y}, {spark.X, spark.Y-r*2.f},
			{spark.X+r, spark.Y}, {spark.X, spark.Y+r*2.f}},
			Color(static_cast<irr::u32>(180.f * fade), 255, 100, 177));
	}

	const size_t count = roll.results.size();
	const float size = std::min(43.f, width / (std::max<size_t>(count, 1) * 2.5f));
	const float spacing = size * 2.15f;
	const float startX = center.X - spacing * (count - 1) * 0.5f;
	const float bounce = 1.f + (1.f - progress) * 0.22f + 0.045f * std::sin(t * 15.f);
	const float rotation = (1.f - progress) * 10.f * PI + 0.035f * std::sin(t * 12.f);
	for(size_t i = 0; i < count; ++i) {
		const float offsetY = 9.f * std::sin(t * 11.f + i * 1.7f) * (1.f - progress * 0.75f);
		const Point dieCenter(startX + spacing * i, center.Y + offsetY);
		const float radius = size * 1.75f;
		DrawRing(driver, material, dieCenter, radius, -rotation * 0.18f,
			Color(static_cast<irr::u32>(80.f * fade), 255, 24, 65), 3.f, 24);
		DrawDie(driver, material, dieCenter, size, rotation + i * 0.21f, bounce,
			roll.results[i], fade);
	}
}

}
