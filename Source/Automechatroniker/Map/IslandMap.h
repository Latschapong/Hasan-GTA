// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "GameFramework/Actor.h"
#include "IslandMesher.h"
#include "IslandMap.generated.h"

class AHasanCar;
class UMaterialInterface;
class UProceduralMeshComponent;
class UTexture2D;
struct FWalkway;

/**
 * The whole island: Zurich, Limmattal, Mettmenstetten, Luzern, Winterthur, Goldkueste and the Gotthard.
 *
 * Everything comes from Art/Map/Island.bin (made by Tools/Map from real height and road data).
 * The island is cut into 10 x 10 blocks of 768 m. Around the player the blocks are built with all details
 * and can be touched; the rest is a simpler version that you only see from far away.
 * The actor stands at Hasan's start point in Schlieren.
 */
UCLASS()
class AUTOMECHATRONIKER_API AIslandMap : public AActor
{
	GENERATED_BODY()

public:
	AIslandMap();

	virtual void Tick(float DeltaSeconds) override;

	/** Puts the player (and the car, if they sit in one) on the road closest to a place such as "Luzern". */
	bool TravelTo(const FString& PlaceName);
	/** Any place in the world. Holds him there until the ground is loaded. Yaw: as in Unreal. */
	bool Arrive(APawn& Who, const FVector& Place, float Yaw);

	/** The solid ground of the tile at this place (map metres), once it can be touched. */
	bool FindSolidGround(const FVector& MapPlace, double& OutHeight) const;

	// ---- For the minimap and the big map ----
	bool IsLoaded() const { return Data.IsValid(); }
	/** Only once it is loaded. */
	const FIslandData& GetData() const { return *Data; }
	/** Unreal position to map metres (x east, y north). */
	FVector MapPosition(const FVector& World) const;
	/** ... and back */
	FVector WorldPosition(const FVector& Map) const;

	/** Is there the crown of a tree above this place (in the world)? They are only pictures and leaves, nothing can touch them. */
	bool IsUnderTree(const FVector& World) const;

	/** What the solid ground, a house or a wall is made of. Part and Face: what a line has hit. False if that is none of ours. */
	bool FindStuff(const USceneComponent* Part, int32 Face, EIslandStuff& OutStuff) const;

	/** Windows, shops and lamps. Darkness: 0 by day, 1 at night. The shares of lit windows go from 0 to 1, Sun is the brightness of the sun. */
	void ShowNight(float Darkness, float LitWindows, float LitShops, float Sun);

	/** 0 = dry streets, 1 = wet with puddles. */
	void ShowWet(float Wetness);

	/** The pavements around a place, for the people on the street. Everything in the world, Radius in cm. */
	void FindWalkways(const FVector& Near, double Radius, TArray<FWalkway>& OutWays) const;
	const TArray<FIslandPlace>& GetPlaces() const { return Data->Places; }
	const FString& GetPlaceName() const { return CurrentPlace; }
	/** The town at a place, map metres */
	FString TownAt(const FVector& MapPlace) const;
	const FString& GetRoadName() const { return CurrentRoad; }
	UTexture2D* GetOverview() const { return Overview; }
	/** Garage Bünzli, map metres. */
	FVector2D GetGarage() const { return FVector2D(Data->Start.X, Data->Start.Y); }

	/** Blocks closer than this get all their details (metres). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	float DetailDistance = 350.f;

	/** ... and lose them again when they are further away than this (metres). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	float ForgetDistance = 560.f;

protected:
	virtual void BeginPlay() override;

private:
	/** Triangles made on another thread, waiting to become a component. */
	struct FBuilt
	{
		FIslandMeshSet Visible;
		FIslandMesh Solid;
		TArray<EIslandStuff> Stuff;   // of each triangle of Solid
	};

	struct FJob
	{
		int32 Block = 0;
		int32 Tile = INDEX_NONE;   // 0..15 inside the block, or the far version of the whole block
		TFuture<TSharedPtr<FBuilt>> Result;
	};

	static constexpr int32 TilesInBlock = FIslandData::BlockTiles * FIslandData::BlockTiles;

	struct FBlock
	{
		TWeakObjectPtr<UProceduralMeshComponent> Far;
		TWeakObjectPtr<UProceduralMeshComponent> Near[TilesInBlock];
		TWeakObjectPtr<UProceduralMeshComponent> Marks[TilesInBlock];
		TWeakObjectPtr<UProceduralMeshComponent> Solid[TilesInBlock];
		TArray<EIslandStuff> Stuff[TilesInBlock];
		uint32 TilesAsked = 0;     // one bit per tile
		uint32 TilesReady = 0;
		bool bWantNear = false;
		bool bShowsNear = false;
		bool bFarAsked = false;
	};

	bool LoadData();
	void AddSea();
	void StartJobs(const FVector& Viewer);
	void FinishJobs();
	void UpdateBlocks(const FVector& Viewer);
	void ForgetDetails(FBlock& Block);
	double DistanceToBlock(int32 Index, const FVector& Viewer) const;

	UProceduralMeshComponent* MakeMeshComponent(bool bShadow);
	void Fill(UProceduralMeshComponent* Target, const FIslandMeshSet& Meshes);

	/** Fell into the water or through the ground: back to the nearest road. */
	void RescuePlayer(APawn* Player);
	void HoldPlayer(APawn* Player);
	/** What a saved game keeps of the island. */
	void ConnectSaving();
	/** The map and the names of the towns in his phone. */
	void ConnectPhone();
	/** Where the lakes, rivers and the sea are, for everybody who swims or sinks. */
	void ConnectWater();
	/** Where a taxi can bring him: his own point on the map, the nearest towns, and the big ones. */
	void ConnectRides();
	/** The yard of the police, the car wash and the shops: their ground is made flat in Tools/Map/regions.py. */
	void PutPlots();
	bool PutOnRoad(APawn* Player, double MapX, double MapY);

	/** Cars far away sleep, or they would fall through the ground that is not there. */
	void UpdateCars();
	void FindPlaceName(const FVector& MapPlace);

	TSharedPtr<FIslandData> Data;
	TArray<FBlock> Blocks;
	TArray<FJob> Jobs;
	int32 BlocksPerSide = 0;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> Materials;

	/** The painted map. */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Overview;

	/** Where the player waits until the ground is there. */
	TOptional<FTransform> Hold;
	float HoldTime = 0.f;
	/** Where the player was a moment ago, map metres. Zero: not known */
	FVector PlayerPlace = FVector::ZeroVector;

	TSet<TWeakObjectPtr<AHasanCar>> SleepingCars;
	FString CurrentPlace;
	FString CurrentRoad;
	float NextCheck = 0.f;
};
