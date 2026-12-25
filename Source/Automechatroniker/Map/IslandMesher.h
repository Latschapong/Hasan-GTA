// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "IslandData.h"

/** Parts of the map that share one material. */
enum class EIslandLayer : uint8
{
	Ground,
	Asphalt,
	OldTown,
	CityBlock,
	Apartments,
	House,
	Hall,
	Glass,
	GroundFloor,
	Roof,
	Plain,
	Leaves,
	Water,
	Pavement,
	/** White and yellow paint on the asphalt: no shadow, and wheels do not feel it */
	Marks,
	/** Signs with names, see Tools/Map/boards.py */
	Boards,
	Count
};

/** Triangles for a procedural mesh: Unreal axes, centimetres, measured from Hasan's start point. */
struct FIslandMesh
{
	TArray<FVector> Vertices;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FColor> Colors;
	TArray<int32> Triangles;
};

struct FIslandMeshSet
{
	FIslandMesh Layers[static_cast<int32>(EIslandLayer::Count)];

	FIslandMesh& operator[](EIslandLayer Layer) { return Layers[static_cast<int32>(Layer)]; }
};

/** What a triangle is made of, for shots and noises. */
enum class EIslandStuff : uint8
{
	Stone, Metal, Wood, Glass, Soil
};

/** Turns the numbers of the map into triangles. No Unreal objects, so it can run on any thread. */
namespace IslandMesher
{
	/** Everything in one tile, for close up. */
	void BuildTile(const FIslandData& Data, int32 TileX, int32 TileY, FIslandMeshSet& Out);

	/** 4 x 4 tiles with fewer details, for far away. */
	void BuildBlock(const FIslandData& Data, int32 BlockX, int32 BlockY, FIslandMeshSet& Out);

	/** A lamp, a sign, a parked car ... Everything is painted by its corners, so it needs just the plain material. */
	void AddThing(const FIslandData& Data, const FIslandThing& Thing, FIslandMesh& Out);

	/** When a street lamp comes on: at this darkness, 0 to 0.9 (see Daylight.h). Each has its own moment. */
	float LampMoment(const FIslandThing& Lamp);

	/** The light of a lamp, in metres from its foot: how far over the road, and how high. */
	FVector2D LampHead(const FIslandThing& Lamp);

	/** Side of a square of grass in metres. A whole number of them fits into a tile. */
	constexpr double GrassSquare = 16.0;

	/** Tufts of grass on one square, only for right around the player. Counted from the south-western corner of the map. */
	void AddGrass(const FIslandData& Data, int32 SquareX, int32 SquareY, FIslandMesh& Out);

	/** The same for the branches of trees. */
	constexpr double BranchSquare = 32.0;

	/** Branches and bunches of leaves for the trees on one square. The tile itself has just their trunks and pictures. */
	void AddBranches(const FIslandData& Data, int32 SquareX, int32 SquareY, FIslandMesh& Out);

	/** All solid layers in one, for bumping into. */
	void MergeSolid(const FIslandMeshSet& In, FIslandMesh& Out, TArray<EIslandStuff>& OutStuff);

	/** Map metres to Unreal centimetres around the start point. */
	FVector ToUnreal(const FIslandData& Data, const FVector& Map);
	FVector ToMap(const FIslandData& Data, const FVector& Unreal);
}
