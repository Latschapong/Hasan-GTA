// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

/** Kinds of roads, most important first. The same numbers as in Tools/Map/export.py. */
enum class EIslandRoad : uint8
{
	Motorway,
	Trunk,
	Primary,
	Secondary,
	Tertiary,
	Street,
	Link,
	Rail
};

/** What the painted lines at the ends of a road tell the drivers; added up in FIslandRoad::Ends. The same numbers as in Tools/Map/street.py. */
enum class EIslandEnd : uint8
{
	GiveWayAtStart = 1, GiveWayAtEnd = 2, TracksAtStart = 4, TracksAtEnd = 8
};

struct FIslandRoad
{
	EIslandRoad Kind = EIslandRoad::Street;
	bool bUrban = false;    // in town: with pavements
	float Width = 7.f;
	uint8 Ends = 0;         // what waits at the ends, see EIslandEnd
	float TrimStart = 0.f;  // no lines this close to the junction; tracks: no gravel this close to a level crossing
	float TrimEnd = 0.f;
	TArray<FVector3f> Points;
	TArray<float> Along;    // metres from the start, per point
	TArray<uint8> Deck;     // 1 = bridge, per point
	FString Name;
};

/** Road surfaces of one tile, already cut into triangles by Tools/Map/surfaces.py. */
struct FIslandSurface
{
	enum ELayer { Asphalt, Pavement, Green, DeckAsphalt, DeckPavement, Lines, NumLayers };

	TArray<FVector3f> Corners[NumLayers];
	TArray<uint16> Triangles[NumLayers];
	/** Four points each: start and end of a piece of the outline, then the end and the start further outside. Outside is on the right. */
	TArray<FVector3f> SoftEdges;
	TArray<FVector3f> Railings;
};

/** One building. Exactly as in the file. */
struct FIslandBuilding
{
	float X, Y, Z;       // middle, ground floor height
	float Yaw;           // radians, counterclockwise seen from above
	float Width, Depth, Height;
	float Sink;          // how far the foundation reaches down
	float RoofHeight;
	uint8 Style;         // 0 old town, 1 city block, 2 apartments, 3 house, 4 hall, 5 glass, 6 landmark, 7 plain, 8 wooden bridge with a roof, 9 Wasserturm, 10 sign with a name (wall colour = its field in the picture, height = lower edge)
	uint8 Roof;          // 0 flat, 1 gable, 2 pyramid
	uint16 Unused;
	uint32 WallColor;    // 0xRRGGBB
	uint32 RoofColor;
};
static_assert(sizeof(FIslandBuilding) == 48, "Must match Tools/Map/export.py");

struct FIslandTree
{
	float X, Y, Height;
	uint32 Kind;         // 1 leafy, otherwise a fir; 2 more for those that are often seen from close by

	bool IsLeafy() const { return (Kind & 1) != 0; }
	bool IsClose() const { return (Kind & 2) != 0; }
};
static_assert(sizeof(FIslandTree) == 16, "Must match Tools/Map/export.py");

/** What stands along the streets. The same numbers as in Tools/Map/street.py. */
enum class EIslandThing : uint8
{
	Lamp, Bench, Bin, Shelter, Sign, Post, Hydrant, ParkingSpace, ParkedCar, Barrier, Count
};

struct FIslandThing
{
	float X, Y, Z;
	float Yaw;           // radians, counterclockwise seen from above; things look away from their back, cars along their length
	float Pitch;         // of the road below parked cars
	EIslandThing Kind;
	uint8 Variant;       // which sign; 1 = a tall lamp; length of a barrier in decimetres
	uint16 Unused;
	uint32 Color;        // paint of a parked car, 0xRRGGBB
};
static_assert(sizeof(FIslandThing) == 28, "Must match Tools/Map/export.py");

/** A box or a round column that holds up a bridge. See Tools/Map/bridges.py. */
struct FIslandBlock
{
	float X, Y;
	float Low, High;
	float Yaw;           // radians, counterclockwise seen from above
	float HalfWidth, HalfDepth;
	uint32 bRound;
};
static_assert(sizeof(FIslandBlock) == 32, "Must match Tools/Map/export.py");

struct FIslandPlace
{
	float X, Y, Radius;
	FString Name;
};

/** A piece of a road: the points First to Last (both included). */
struct FIslandRoadPiece
{
	int32 Road;
	int32 First;
	int32 Last;
};

/** What stands in one tile. */
struct FIslandTile
{
	TArray<FIslandRoadPiece> Roads;
	int32 Surface = INDEX_NONE;
	TArray<int32> Buildings;
	TArray<int32> Trees;
	TArray<int32> Things;
	TArray<int32> Blocks;
};

/** What grows on the ground. The same numbers as in Tools/Map/terrain.py. */
enum class EIslandCover : uint8
{
	Grass, Field, Forest, Rock, Snow, Town, Gravel, Park, Vineyard, Works, Sand
};

/**
 * The whole island as numbers, read from Art/Map/Island.bin (made by Tools/Map).
 * Map coordinates: metres, X east, Y north, Z up, (0, 0) in the south-west.
 */
class FIslandData
{
public:
	static constexpr int32 TileCells = 64;    // cells along one side of a tile (192 m)
	static constexpr int32 BlockTiles = 4;    // tiles along one side of a block (768 m)
	static constexpr float NoWater = -1.0e6f;

	/** Reads the unpacked file. False if it is broken. */
	bool Parse(const uint8* Bytes, int64 NumBytes);

	float GroundAt(int32 Column, int32 Row) const { return Ground[Row * Size + Column]; }
	float LevelAt(int32 Column, int32 Row) const { return Level[Row * Size + Column]; }
	EIslandCover CoverAt(int32 Column, int32 Row) const { return static_cast<EIslandCover>(Cover[Row * Size + Column]); }

	/** Height of the ground anywhere. */
	float GroundHeight(double X, double Y) const;
	/** Height of the water surface, or NoWater. The sea counts. */
	float WaterHeight(double X, double Y) const;

	/** Closest point on a normal road (no motorway, no bridge). False if there is none within about 1 km. */
	bool NearestRoad(double X, double Y, FVector& OutPoint, float& OutYaw) const;

	/** Name of the road at this place, empty beside the roads. */
	FString RoadName(double X, double Y) const;

	double CellX(int32 Column) const { return Column * static_cast<double>(Cell) - Border; }
	double TileSize() const { return TileCells * static_cast<double>(Cell); }
	int32 TileOf(double Value) const { return FMath::Clamp(static_cast<int32>(FMath::FloorToDouble((Value + Border) / TileSize())), 0, TilesPerSide - 1); }
	const FIslandTile& Tile(int32 TileX, int32 TileY) const { return Tiles[TileY * TilesPerSide + TileX]; }

	int32 Size = 0;          // height values along one side
	int32 TilesPerSide = 0;
	float Cell = 3.f;
	float Border = 0.f;
	float SeaLevel = 0.f;
	FVector Start = FVector::ZeroVector;  // Hasan's start point: the demo street

	TArray<FIslandRoad> Roads;
	TArray<FIslandSurface> Surfaces;
	TArray<FIslandBuilding> Buildings;
	TArray<FIslandTree> Trees;
	TArray<FIslandThing> Things;
	TArray<FIslandBlock> Blocks;
	TArray<FIslandPlace> Places;

private:
	void SortIntoTiles();

	TArray<float> Ground;
	TArray<float> Level;
	TArray<uint8> Cover;
	TArray<FIslandTile> Tiles;
	TArray<int32> SurfaceTiles;   // which tile each surface belongs to
};
