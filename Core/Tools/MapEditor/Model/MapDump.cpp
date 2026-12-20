/*
**	Copyright (C) 2026 GZH Neo
**	Part of GZH Neo, a modified version of Command & Conquer Generals / Zero Hour
**	(Electronic Arts). Licensed under the GNU GPL v3 or later; see LICENSE.md and NOTICE.md.
*/

// MapDump.cpp -- readable text form of a map.

#include "Model/MapDump.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <map>
#include <type_traits>

namespace MapModel
{
// GeneralsX @bugfix Cursor 20/12/2026 std::format of floats calls std::to_chars,
// which Apple marks unavailable when the deployment target is macOS 12.
template <typename... Args>
std::string gxFormat(const char *fmt, Args... args)
{
	char buf[1024];
	int n = std::snprintf(buf, sizeof(buf), fmt, args...);
	if (n < 0)
		return {};
	if (static_cast<std::size_t>(n) < sizeof(buf))
		return std::string(buf, static_cast<std::size_t>(n));
	std::string out(static_cast<std::size_t>(n), '\0');
	std::snprintf(out.data(), out.size() + 1, fmt, args...);
	return out;
}



std::string toUtf8(const std::u16string &text)
{
	std::string out;
	for (std::size_t i = 0; i < text.size(); ++i)
	{
		std::uint32_t c = text[i];
		if (c >= 0xD800 && c <= 0xDBFF && i + 1 < text.size() && text[i + 1] >= 0xDC00 && text[i + 1] <= 0xDFFF)
		{
			c = 0x10000 + ((c - 0xD800) << 10) + (static_cast<std::uint32_t>(text[i + 1]) - 0xDC00);
			++i;
		}
		if (c < 0x80)
			out.push_back(static_cast<char>(c));
		else if (c < 0x800)
		{
			out.push_back(static_cast<char>(0xC0 | (c >> 6)));
			out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
		}
		else if (c < 0x10000)
		{
			out.push_back(static_cast<char>(0xE0 | (c >> 12)));
			out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
			out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
		}
		else
		{
			out.push_back(static_cast<char>(0xF0 | (c >> 18)));
			out.push_back(static_cast<char>(0x80 | ((c >> 12) & 0x3F)));
			out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
			out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
		}
	}
	return out;
}

std::string formatValue(const PropertyValue &value)
{
	return std::visit([](const auto &v) -> std::string {
		using T = std::decay_t<decltype(v)>;
		if constexpr (std::is_same_v<T, bool>)
			return v ? "true" : "false";
		else if constexpr (std::is_same_v<T, std::int32_t>)
			return std::to_string(v);
		else if constexpr (std::is_same_v<T, float>)
			return gxFormat("%g", v);
		else if constexpr (std::is_same_v<T, std::string>)
			return "\"" + v + "\"";
		else
			return "L\"" + toUtf8(v) + "\"";
	}, value);
}

namespace
{

void dict(std::string &out, const PropertyMap &map, const char *indent)
{
	for (const PropertyMap::Pair &p : map.pairs())
		out += gxFormat("%s%s = %s\n", indent, p.key.c_str(), formatValue(p.value).c_str());
}

void call(std::string &out, const char *what, const ScriptCall &c, const char *indent)
{
	out += gxFormat("%s%s %s (%s)", indent, what, c.internalName.empty() ? "?" : c.internalName.c_str(), c.type.c_str());
	for (const ScriptParameter &p : c.parameters)
	{
		if (p.type == PARAMETER_COORD3D)
			out += gxFormat(" [%g,%g,%g]", p.coord[0], p.coord[1], p.coord[2]);
		else if (!p.text.empty())
			out += gxFormat(" \"%s\"", p.text.c_str());
		else if (p.realValue != 0.0f)
			out += gxFormat(" %g", p.realValue);
		else
			out += gxFormat(" %d", p.intValue);
	}
	out += "\n";
}

void script(std::string &out, const Script &s, const char *indent)
{
	out += gxFormat("%sscript \"%s\"%s%s%s\n", indent, s.name.c_str(), s.isActive ? "" : " (inactive)",
		s.isSubroutine ? " (subroutine)" : "", s.isOneShot ? "" : " (repeats)");
	const std::string inner = std::string(indent) + "  ";
	for (std::size_t i = 0; i < s.conditions.size(); ++i)
	{
		out += gxFormat("%s%s\n", inner.c_str(), i == 0 ? "if" : "or");
		for (const ScriptCall &c : s.conditions[i].conditions)
			call(out, "cond", c, (inner + "  ").c_str());
	}
	for (const ScriptCall &a : s.actions)
		call(out, "then", a, inner.c_str());
	for (const ScriptCall &a : s.falseActions)
		call(out, "else", a, inner.c_str());
}

} // namespace

std::string dumpMap(const Map &map, DumpDetail detail)
{
	const bool full = detail == DumpDetail::Full;
	std::string out;
	if (map.heightMap)
	{
		const HeightMap &hm = *map.heightMap;
		const auto [lo, hi] = std::minmax_element(hm.heights.begin(), hm.heights.end());
		out += gxFormat("height map: %d x %d cells, border %d, heights %d..%d\n", hm.width, hm.height, hm.borderSize,
			hm.heights.empty() ? 0 : *lo, hm.heights.empty() ? 0 : *hi);
		for (const Point2 &b : hm.boundaries)
			out += gxFormat("  boundary %d x %d\n", b.x, b.y);
	}
	if (map.blendTiles)
	{
		const BlendTiles &bt = *map.blendTiles;
		out += gxFormat("textures: %zu classes, %d bitmap tiles, %zu blended tiles, %zu cliff entries, %zu edge classes\n",
			bt.textureClasses.size(), bt.numBitmapTiles, bt.blendedTiles.size(), bt.cliffInfos.size(), bt.edgeTextureClasses.size());
		for (const TextureClass &tc : bt.textureClasses)
			out += gxFormat("  %s (tiles %d+%d, width %d)\n", tc.name.c_str(), tc.firstTile, tc.numTiles, tc.width);
	}
	if (map.worldInfo)
	{
		out += "world info:\n";
		dict(out, *map.worldInfo, "  ");
	}
	if (map.sides)
	{
		out += gxFormat("sides: %zu, teams: %zu\n", map.sides->sides.size(), map.sides->teams.size());
		for (std::size_t i = 0; i < map.sides->sides.size(); ++i)
		{
			const Side &side = map.sides->sides[i];
			std::size_t grouped = 0;
			for (const ScriptGroup &g : side.scripts.groups)
				grouped += g.scripts.size();
			out += gxFormat("  side %zu: %s, build list %zu, scripts %zu (+%zu in %zu groups)\n", i,
				side.properties.getAscii("playerName").value_or("?").c_str(), side.buildList.size(),
				side.scripts.scripts.size(), grouped, side.scripts.groups.size());
			if (full)
			{
				dict(out, side.properties, "    ");
				for (const BuildListEntry &e : side.buildList)
					out += gxFormat("    build %s \"%s\" at %g,%g\n", e.templateName.c_str(), e.buildingName.c_str(), e.x, e.y);
				for (const Script &s : side.scripts.scripts)
					script(out, s, "    ");
				for (const ScriptGroup &g : side.scripts.groups)
				{
					out += gxFormat("    group \"%s\"%s\n", g.name.c_str(), g.isActive ? "" : " (inactive)");
					for (const Script &s : g.scripts)
						script(out, s, "      ");
				}
			}
		}
		if (full)
			for (const PropertyMap &team : map.sides->teams)
			{
				out += gxFormat("  team %s\n", team.getAscii("teamName").value_or("?").c_str());
				dict(out, team, "    ");
			}
	}
	if (map.objects)
	{
		std::map<std::string, int> counts;
		for (const MapObject &o : *map.objects)
			++counts[o.templateName];
		out += gxFormat("objects: %zu (%zu templates)\n", map.objects->size(), counts.size());
		if (full)
		{
			for (const MapObject &o : *map.objects)
			{
				out += gxFormat("  %s at %g,%g,%g angle %g flags %#x\n", o.templateName.c_str(), o.x, o.y, o.z, o.angle, static_cast<std::uint32_t>(o.flags));
				dict(out, o.properties, "    ");
			}
		}
		else
		{
			std::vector<std::pair<int, std::string>> top;
			for (const auto &[name, n] : counts)
				top.emplace_back(n, name);
			std::sort(top.begin(), top.end(), [](const auto &a, const auto &b) { return a.first != b.first ? a.first > b.first : a.second < b.second; });
			for (std::size_t i = 0; i < top.size() && i < 12; ++i)
				out += gxFormat("  %5d %s\n", top[i].first, top[i].second.c_str());
		}
	}
	if (map.polygons)
	{
		const auto water = std::count_if(map.polygons->begin(), map.polygons->end(), [](const PolygonArea &p) { return p.isWater; });
		const auto rivers = std::count_if(map.polygons->begin(), map.polygons->end(), [](const PolygonArea &p) { return p.isRiver; });
		out += gxFormat("polygons: %zu (%td water, %td rivers)\n", map.polygons->size(), water, rivers);
		if (full)
			for (const PolygonArea &p : *map.polygons)
				out += gxFormat("  %s \"%s\" id %d points %zu%s%s\n", p.isWater ? "water" : "trigger", p.name.c_str(), p.id, p.points.size(),
					p.isRiver ? " river" : "", p.layer.empty() ? "" : (" layer " + p.layer).c_str());
	}
	if (map.lighting)
		out += gxFormat("lighting: time of day %d%s\n", map.lighting->timeOfDay,
			map.lighting->shadowColor ? gxFormat(", shadow color %#010x", *map.lighting->shadowColor).c_str() : "");
	if (map.waypointLinks)
		out += gxFormat("waypoint links: %zu\n", map.waypointLinks->size());
	for (const StoredChunk &c : map.otherChunks)
		out += gxFormat("other chunk: %s v%d (%zu bytes)\n", c.name.c_str(), c.version, c.data.size());
	return out;
}

} // namespace MapModel
