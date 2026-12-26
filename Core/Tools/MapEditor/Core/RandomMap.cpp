// GeneralsX @feature Cursor 22/12/2026 Random skirmish map generator.

#include "Core/RandomMap.h"

#include "Core/CliffTexture.h"
#include "Core/MapSize.h"
#include "Core/SidesCommands.h"
#include "Core/TextureCommands.h"
#include "Model/MapIO.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace MapEditorCore
{

namespace
{

constexpr float CELL = 10.0f;
constexpr int BORDER = 24;
constexpr int BASE_HEIGHT = 18;
constexpr int WATER_HEIGHT = 10;
constexpr int PAD_RADIUS = 16;

struct Rng
{
	std::uint32_t state;
	explicit Rng(std::uint32_t seed) : state(seed ? seed : 1u) {}
	std::uint32_t next()
	{
		state = state * 1664525u + 1013904223u;
		return state;
	}
	int range(int lo, int hi)
	{
		if (hi <= lo)
			return lo;
		return lo + static_cast<int>(next() % static_cast<std::uint32_t>(hi - lo + 1));
	}
	float unit()
	{
		return static_cast<float>(next() >> 8) / static_cast<float>(1u << 24);
	}
};

struct TexturePick
{
	std::string name;
	std::int32_t tiles = 0;
	std::int32_t width = 0;
};

TexturePick pick(const std::string &overrideName, std::int32_t tiles, std::int32_t width,
	const char *fallback, std::int32_t fallbackTiles, std::int32_t fallbackWidth)
{
	TexturePick out;
	out.name = overrideName.empty() ? fallback : overrideName;
	out.tiles = tiles > 0 ? tiles : fallbackTiles;
	out.width = width > 0 ? width : fallbackWidth;
	return out;
}

std::string named(const std::string &overrideName, const char *fallback)
{
	return overrideName.empty() ? fallback : overrideName;
}

int indexOf(int width, int x, int y)
{
	return y * width + x;
}

void flattenPad(std::vector<std::uint8_t> &heights, int mapW, int mapH, int cx, int cy, int radius, int height)
{
	for (int y = cy - radius; y <= cy + radius; ++y)
	{
		for (int x = cx - radius; x <= cx + radius; ++x)
		{
			if (x < 1 || y < 1 || x >= mapW - 1 || y >= mapH - 1)
				continue;
			const int dx = x - cx;
			const int dy = y - cy;
			if (dx * dx + dy * dy <= radius * radius)
				heights[static_cast<std::size_t>(indexOf(mapW, x, y))] = static_cast<std::uint8_t>(height);
		}
	}
}

void limitSlope(std::vector<std::uint8_t> &heights, int mapW, int mapH, int maxStep)
{
	for (int pass = 0; pass < 6; ++pass)
	{
		for (int y = 1; y < mapH - 1; ++y)
		{
			for (int x = 1; x < mapW - 1; ++x)
			{
				const std::size_t i = static_cast<std::size_t>(indexOf(mapW, x, y));
				const int h = heights[i];
				const int n = heights[static_cast<std::size_t>(indexOf(mapW, x + 1, y))];
				const int s = heights[static_cast<std::size_t>(indexOf(mapW, x, y + 1))];
				if (n > h + maxStep)
					heights[static_cast<std::size_t>(indexOf(mapW, x + 1, y))] = static_cast<std::uint8_t>(h + maxStep);
				if (s > h + maxStep)
					heights[static_cast<std::size_t>(indexOf(mapW, x, y + 1))] = static_cast<std::uint8_t>(h + maxStep);
			}
		}
		for (int y = mapH - 2; y > 0; --y)
		{
			for (int x = mapW - 2; x > 0; --x)
			{
				const std::size_t i = static_cast<std::size_t>(indexOf(mapW, x, y));
				const int h = heights[i];
				const int w = heights[static_cast<std::size_t>(indexOf(mapW, x - 1, y))];
				const int n = heights[static_cast<std::size_t>(indexOf(mapW, x, y - 1))];
				if (w > h + maxStep)
					heights[static_cast<std::size_t>(indexOf(mapW, x - 1, y))] = static_cast<std::uint8_t>(h + maxStep);
				if (n > h + maxStep)
					heights[static_cast<std::size_t>(indexOf(mapW, x, y - 1))] = static_cast<std::uint8_t>(h + maxStep);
			}
		}
	}
}

MapModel::MapObject makeObject(const std::string &name, float x, float y, const char *owner)
{
	MapModel::MapObject object;
	object.x = x;
	object.y = y;
	object.templateName = name;
	object.properties.set("originalOwner", std::string(owner));
	return object;
}

MapModel::MapObject makeWaypoint(int number, float x, float y)
{
	MapModel::MapObject waypoint;
	waypoint.x = x;
	waypoint.y = y;
	waypoint.templateName = "*Waypoints/Waypoint";
	waypoint.properties.set("originalOwner", std::string("team"));
	waypoint.properties.set("waypointID", static_cast<std::int32_t>(number));
	waypoint.properties.set("waypointName", "Player_" + std::to_string(number) + "_Start");
	return waypoint;
}

} // namespace

int randomMapCells(RandomSize size)
{
	switch (size)
	{
	case RandomSize::Small:
		return 140;
	case RandomSize::Large:
		return 280;
	case RandomSize::Medium:
	default:
		return 200;
	}
}

std::uint32_t randomMapSeed(const std::string &text)
{
	if (text.empty())
		return 1;
	bool digits = true;
	for (char c : text)
		digits = digits && c >= '0' && c <= '9';
	if (digits)
	{
		std::uint32_t value = 0;
		for (char c : text)
			value = value * 10u + static_cast<std::uint32_t>(c - '0');
		return value ? value : 1;
	}
	std::uint32_t hash = 2166136261u;
	for (unsigned char c : text)
	{
		hash ^= c;
		hash *= 16777619u;
	}
	return hash ? hash : 1;
}

MapModel::Map generateRandomMap(const RandomMapOptions &options)
{
	using namespace MapModel;
	const int players = (options.players == 4 || options.players == 6 || options.players == 8) ? options.players : 2;
	const int playable = randomMapCells(options.size);
	const int mapW = playable + 2 * BORDER;
	const int mapH = playable + 2 * BORDER;
	Rng rng(options.seed);

	TexturePick ground = pick(options.groundTexture, options.groundTiles, options.groundWidth, "GrassMediumType8", 16, 4);
	TexturePick patch = pick(options.patchTexture, options.patchTiles, options.patchWidth, "DirtRoadType1", 16, 4);
	TexturePick cliff = pick(options.cliffTexture, options.cliffTiles, options.cliffWidth, "CliffMediumType8", 16, 4);
	const char *treeFallback = "TreePine";
	const char *rockFallback = "TreePine";
	const char *civilianFallback = "TechHospital";
	switch (options.biome)
	{
	case RandomBiome::Desert:
		ground = pick(options.groundTexture, options.groundTiles, options.groundWidth, "SandType1", 4, 2);
		treeFallback = "TreePine";
		break;
	case RandomBiome::Snow:
		ground = pick(options.groundTexture, options.groundTiles, options.groundWidth, "SnowLargeType1", 36, 6);
		break;
	case RandomBiome::Urban:
		ground = pick(options.groundTexture, options.groundTiles, options.groundWidth, "AsphaltType1", 16, 4);
		patch = pick(options.patchTexture, options.patchTiles, options.patchWidth, "DirtRoadType1", 16, 4);
		break;
	case RandomBiome::Temperate:
	default:
		break;
	}

	const std::string supplyName = named(options.supplyTemplate, "SupplyDock");
	const std::string oilName = named(options.oilTemplate, "TechOilDerrick");
	const std::string hospitalName = named(options.hospitalTemplate, "TechHospital");
	const std::string artilleryName = named(options.artilleryTemplate, "TechArtilleryPlatform");
	const std::string reinforcementName = named(options.reinforcementTemplate, "TechReinforcementPad");
	const std::string civilianName = named(options.civilianTemplate, civilianFallback);
	const std::string treeName = named(options.treeTemplate, treeFallback);
	const std::string rockName = named(options.rockTemplate, rockFallback);

	std::vector<std::uint8_t> heights(static_cast<std::size_t>(mapW * mapH), static_cast<std::uint8_t>(BASE_HEIGHT));
	const int hillAmp = options.hills == RandomHills::Flat ? 0 : (options.hills == RandomHills::Hilly ? 28 : 14);
	const float phase = static_cast<float>(rng.range(0, 40));
	for (int y = 0; y < mapH; ++y)
	{
		for (int x = 0; x < mapW; ++x)
		{
			float h = static_cast<float>(BASE_HEIGHT);
			if (hillAmp > 0)
			{
				h += hillAmp * std::sin((x + phase) / 18.0f) * std::cos((y - phase) / 21.0f);
				h += (hillAmp / 2) * std::sin((x + y) / 11.0f);
			}
			if (options.symmetry == RandomSymmetry::Mirror)
			{
				const int mx = mapW - 1 - x;
				h = 0.5f * (h + static_cast<float>(BASE_HEIGHT) + hillAmp * std::sin((mx + phase) / 18.0f) * std::cos((y - phase) / 21.0f));
			}
			heights[static_cast<std::size_t>(indexOf(mapW, x, y))] = static_cast<std::uint8_t>(std::clamp(h, 4.0f, 220.0f));
		}
	}
	if (options.symmetry == RandomSymmetry::Rotational)
	{
		for (int y = 0; y < mapH; ++y)
		{
			for (int x = 0; x < mapW; ++x)
			{
				const int rx = mapW - 1 - x;
				const int ry = mapH - 1 - y;
				if (y > ry || (y == ry && x > rx))
					continue;
				const std::uint8_t h = heights[static_cast<std::size_t>(indexOf(mapW, x, y))];
				heights[static_cast<std::size_t>(indexOf(mapW, rx, ry))] = h;
			}
		}
	}

	const StartLayout layout = options.symmetry == RandomSymmetry::Organic ? StartLayout::Circle : StartLayout::Corners;
	const std::vector<std::array<float, 2>> starts = startPositions(playable, playable, players, layout);
	std::vector<std::pair<int, int>> startCells;
	for (const std::array<float, 2> &start : starts)
	{
		const int cx = BORDER + static_cast<int>(std::lround(start[0] / CELL));
		const int cy = BORDER + static_cast<int>(std::lround(start[1] / CELL));
		startCells.push_back({cx, cy});
		flattenPad(heights, mapW, mapH, cx, cy, PAD_RADIUS, BASE_HEIGHT);
	}

	std::vector<std::uint8_t> waterCell(heights.size(), 0);
	std::vector<PolygonArea> areas;
	int areaId = 1;
	auto markWaterRect = [&](int x0, int y0, int x1, int y1) {
		for (int y = std::max(1, y0); y <= std::min(mapH - 2, y1); ++y)
			for (int x = std::max(1, x0); x <= std::min(mapW - 2, x1); ++x)
			{
				heights[static_cast<std::size_t>(indexOf(mapW, x, y))] = static_cast<std::uint8_t>(WATER_HEIGHT - 2);
				waterCell[static_cast<std::size_t>(indexOf(mapW, x, y))] = 1;
			}
	};
	if (options.water == RandomWater::River)
	{
		const int mid = mapH / 2;
		const int half = 5;
		const int crossA = mapW / 3;
		const int crossB = (2 * mapW) / 3;
		const int crossHalf = 4;
		auto inCrossing = [&](int x) {
			return std::abs(x - crossA) <= crossHalf || std::abs(x - crossB) <= crossHalf;
		};
		int runStart = -1;
		auto flush = [&](int runEnd) {
			if (runStart < 0)
				return;
			PolygonArea river;
			river.name = "River";
			river.id = areaId++;
			river.isWater = true;
			river.isRiver = true;
			const std::int32_t wx0 = (runStart - BORDER) * 10;
			const std::int32_t wx1 = (runEnd - BORDER) * 10;
			const std::int32_t wy0 = (mid - half - BORDER) * 10;
			const std::int32_t wy1 = (mid + half - BORDER) * 10;
			river.points = {{wx0, wy0, WATER_HEIGHT}, {wx1, wy0, WATER_HEIGHT}, {wx1, wy1, WATER_HEIGHT}, {wx0, wy1, WATER_HEIGHT}};
			areas.push_back(river);
			runStart = -1;
		};
		for (int x = BORDER; x < mapW - BORDER; ++x)
		{
			if (inCrossing(x))
			{
				flush(x - 1);
				for (int y = mid - half; y <= mid + half; ++y)
					heights[static_cast<std::size_t>(indexOf(mapW, x, y))] = static_cast<std::uint8_t>(BASE_HEIGHT);
				continue;
			}
			if (runStart < 0)
				runStart = x;
			markWaterRect(x, mid - half, x, mid + half);
		}
		flush(mapW - BORDER - 1);
	}
	else if (options.water == RandomWater::Lakes)
	{
		const int lakes = options.resources == RandomResources::Rich ? 4 : 3;
		for (int n = 0; n < lakes; ++n)
		{
			const int cx = BORDER + playable / 2 + rng.range(-playable / 6, playable / 6);
			const int cy = BORDER + playable / 2 + rng.range(-playable / 6, playable / 6);
			const int radius = rng.range(6, 10);
			bool nearStart = false;
			for (const auto &cell : startCells)
			{
				const int dx = cell.first - cx;
				const int dy = cell.second - cy;
				if (dx * dx + dy * dy < (PAD_RADIUS + radius + 6) * (PAD_RADIUS + radius + 6))
					nearStart = true;
			}
			if (nearStart)
				continue;
			markWaterRect(cx - radius, cy - radius, cx + radius, cy + radius);
			PolygonArea lake;
			lake.name = "Lake";
			lake.id = areaId++;
			lake.isWater = true;
			const std::int32_t wx0 = (cx - radius - BORDER) * 10;
			const std::int32_t wy0 = (cy - radius - BORDER) * 10;
			const std::int32_t wx1 = (cx + radius - BORDER) * 10;
			const std::int32_t wy1 = (cy + radius - BORDER) * 10;
			lake.points = {{wx0, wy0, WATER_HEIGHT}, {wx1, wy0, WATER_HEIGHT}, {wx1, wy1, WATER_HEIGHT}, {wx0, wy1, WATER_HEIGHT}};
			areas.push_back(lake);
		}
	}

	for (const auto &cell : startCells)
		flattenPad(heights, mapW, mapH, cell.first, cell.second, PAD_RADIUS, BASE_HEIGHT);
	limitSlope(heights, mapW, mapH, 6);
	for (const auto &cell : startCells)
		flattenPad(heights, mapW, mapH, cell.first, cell.second, PAD_RADIUS, BASE_HEIGHT);

	Map map;
	HeightMap hm;
	hm.width = mapW;
	hm.height = mapH;
	hm.borderSize = BORDER;
	hm.boundaries = {{playable, playable}};
	hm.heights = heights;
	map.heightMap = hm;

	BlendTiles tiles;
	const int groundClass = addTextureClass(tiles, ground.name, ground.tiles, ground.width);
	const int patchClass = addTextureClass(tiles, patch.name, patch.tiles, patch.width);
	const int cliffClass = addTextureClass(tiles, cliff.name, cliff.tiles, cliff.width);
	tiles.tiles.resize(heights.size());
	tiles.blends.assign(heights.size(), 0);
	tiles.extraBlends.assign(heights.size(), 0);
	tiles.cliffInfoIndices.assign(heights.size(), 0);
	tiles.cliffState.assign(cliffRowBytes(mapW) * static_cast<std::size_t>(mapH), 0);
	updateCliffFlags(hm, tiles.cliffState, 0, 0, mapW - 1, mapH - 1);
	for (int y = 0; y < mapH; ++y)
	{
		for (int x = 0; x < mapW; ++x)
		{
			const std::size_t i = static_cast<std::size_t>(indexOf(mapW, x, y));
			int cls = groundClass;
			if (cliffFlag(tiles.cliffState, mapW, x, y) && cliffClass >= 0)
				cls = cliffClass;
			else if (patchClass >= 0 && ((x / 8 + y / 9 + static_cast<int>(options.seed)) % 7 == 0))
				cls = patchClass;
			const TextureClass &texture = tiles.textureClasses[static_cast<std::size_t>(std::max(cls, 0))];
			tiles.tiles[i] = tileForClass(texture, x, y);
		}
	}
	map.blendTiles = tiles;
	if (map.blendTiles && map.heightMap)
		textureAllCliffs(*map.blendTiles, *map.heightMap);

	PropertyMap world;
	world.set("mapName", std::string("Random"));
	world.set("weather", std::int32_t(options.biome == RandomBiome::Snow ? 1 : 0));
	map.worldInfo = world;

	Sides sides;
	Side neutral;
	neutral.properties.set("playerName", std::string());
	neutral.properties.set("playerIsHuman", false);
	neutral.properties.set("playerDisplayName", std::u16string(u"Neutral"));
	neutral.properties.set("playerFaction", std::string());
	sides.sides.push_back(neutral);
	PropertyMap team;
	team.set("teamName", std::string("team"));
	team.set("teamOwner", std::string());
	team.set("teamIsSingleton", true);
	sides.teams.push_back(team);
	map.sides = sides;
	addPlayer(*map.sides, "PlyrCivilian", u"Civilian", "FactionCivilian", false);

	std::vector<MapObject> objects;
	auto onLand = [&](int cx, int cy) {
		if (cx < BORDER + 2 || cy < BORDER + 2 || cx >= mapW - BORDER - 2 || cy >= mapH - BORDER - 2)
			return false;
		return waterCell[static_cast<std::size_t>(indexOf(mapW, cx, cy))] == 0;
	};
	auto place = [&](const std::string &name, int cx, int cy, const char *owner) {
		if (!onLand(cx, cy) || name.empty())
			return;
		const float x = static_cast<float>(cx - BORDER) * CELL;
		const float y = static_cast<float>(cy - BORDER) * CELL;
		for (const MapObject &existing : objects)
		{
			const float dx = existing.x - x;
			const float dy = existing.y - y;
			if (dx * dx + dy * dy < 4.0f)
				return;
		}
		objects.push_back(makeObject(name, x, y, owner));
	};

	for (int i = 0; i < players; ++i)
	{
		objects.push_back(makeWaypoint(i + 1, starts[static_cast<std::size_t>(i)][0], starts[static_cast<std::size_t>(i)][1]));
		const int cx = startCells[static_cast<std::size_t>(i)].first;
		const int cy = startCells[static_cast<std::size_t>(i)].second;
		const int towardX = cx < mapW / 2 ? 1 : -1;
		const int towardY = cy < mapH / 2 ? 1 : -1;
		place(supplyName, cx + towardX * (PAD_RADIUS + 4), cy + towardY * 2, "team");
		if (options.resources == RandomResources::Rich)
			place(supplyName, cx + towardX * 3, cy + towardY * (PAD_RADIUS + 5), "team");
	}

	const int midX = mapW / 2;
	const int midY = mapH / 2;
	place(supplyName, midX - 8, midY + 10, "team");
	place(supplyName, midX + 8, midY - 10, "team");
	place(oilName, midX + 12, midY + 12, "team");
	place(hospitalName, midX - 14, midY - 6, "team");
	place(artilleryName, midX + 4, midY + 16, "team");
	place(reinforcementName, midX - 4, midY - 16, "team");
	if (options.resources == RandomResources::Rich)
	{
		place(supplyName, midX, midY + 18, "team");
		place(oilName, midX - 16, midY + 8, "team");
		place(oilName, midX + 16, midY - 8, "team");
	}

	const int props = options.size == RandomSize::Large ? 90 : (options.size == RandomSize::Small ? 36 : 60);
	for (int n = 0; n < props; ++n)
	{
		const int cx = rng.range(BORDER + 4, mapW - BORDER - 5);
		const int cy = rng.range(BORDER + 4, mapH - BORDER - 5);
		bool nearStart = false;
		for (const auto &cell : startCells)
		{
			const int dx = cell.first - cx;
			const int dy = cell.second - cy;
			if (dx * dx + dy * dy < (PAD_RADIUS + 3) * (PAD_RADIUS + 3))
				nearStart = true;
		}
		if (nearStart || !onLand(cx, cy))
			continue;
		const bool rock = (n % 4) == 0 || options.biome == RandomBiome::Urban;
		place(rock ? rockName : treeName, cx, cy, rock ? "team" : "teamPlyrCivilian");
		if (n % 11 == 0)
			place(civilianName, cx + 2, cy + 2, "teamPlyrCivilian");
	}
	map.objects = std::move(objects);
	map.polygons = std::move(areas);
	map.waypointLinks = std::vector<WaypointLink>{};

	GlobalLighting lighting;
	lighting.timeOfDay = 2;
	const Light sun{{0.38f, 0.38f, 0.42f}, {0.95f, 0.92f, 0.85f}, {-0.70f, 0.30f, -0.65f}};
	for (TimeOfDayLighting &time : lighting.times)
	{
		time.terrain[0] = sun;
		time.objects[0] = sun;
	}
	map.lighting = lighting;
	return map;
}

} // namespace MapEditorCore
