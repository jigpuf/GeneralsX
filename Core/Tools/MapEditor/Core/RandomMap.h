// GeneralsX @feature Cursor 22/12/2026 Random skirmish maps for WorldBuilderX.
// The generator writes a complete MapModel map: terrain, textures, water, starts,
// supplies and tech. Names are the retail Zero Hour / Generals templates; the
// dialog replaces any name the loaded game data does not have.

#pragma once

#include "Model/Map.h"

#include <cstdint>
#include <string>

namespace MapEditorCore
{

enum class RandomBiome
{
	Desert,
	Temperate,
	Snow,
	Urban
};

enum class RandomSymmetry
{
	Mirror,
	Rotational,
	Organic
};

enum class RandomHills
{
	Flat,
	Moderate,
	Hilly
};

enum class RandomWater
{
	None,
	River,
	Lakes
};

enum class RandomResources
{
	Standard,
	Rich
};

enum class RandomSize
{
	Small,
	Medium,
	Large
};

struct RandomMapOptions
{
	std::uint32_t seed = 1;
	int players = 2;
	RandomSize size = RandomSize::Medium;
	RandomBiome biome = RandomBiome::Temperate;
	RandomSymmetry symmetry = RandomSymmetry::Mirror;
	RandomHills hills = RandomHills::Moderate;
	RandomWater water = RandomWater::None;
	RandomResources resources = RandomResources::Standard;
	// Empty keeps the built-in retail name. The dialog fills these from the game data.
	std::string groundTexture;
	std::string patchTexture;
	std::string cliffTexture;
	std::string supplyTemplate;
	std::string oilTemplate;
	std::string hospitalTemplate;
	std::string artilleryTemplate;
	std::string reinforcementTemplate;
	std::string civilianTemplate;
	std::string treeTemplate;
	std::string rockTemplate;
	std::int32_t groundTiles = 0;
	std::int32_t groundWidth = 0;
	std::int32_t patchTiles = 0;
	std::int32_t patchWidth = 0;
	std::int32_t cliffTiles = 0;
	std::int32_t cliffWidth = 0;
};

// Playable cells for a size. Border padding is added around this.
int randomMapCells(RandomSize size);

// Builds a skirmish map. players must be 2, 4, 6 or 8.
MapModel::Map generateRandomMap(const RandomMapOptions &options);

// Hash a typed seed. An empty string uses 1.
std::uint32_t randomMapSeed(const std::string &text);

} // namespace MapEditorCore
