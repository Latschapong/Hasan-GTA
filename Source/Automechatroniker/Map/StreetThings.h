// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IslandData.h"
#include "IslandMesher.h"
#include "Radars.h"
#include "StreetThings.generated.h"

class AHasanCar;
class ACrate;
class AIslandMap;
class ASpeedCamera;
class AStreetBin;
class UBoxComponent;
class UMaterialInterface;
class UProceduralMeshComponent;
class USpotLightComponent;

/** A lamp or a sign that somebody drove over. It tumbles over the road and disappears after a while. */
UCLASS()
class AUTOMECHATRONIKER_API AFallenThing : public AActor
{
	GENERATED_BODY()

public:
	AFallenThing();

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UBoxComponent> Box;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Mesh;
};

/**
 * What stands along the streets of the island: lamps, signs, bus stops, benches, bins, hydrants and parked cars.
 *
 * It is only there around the player. A car at speed knocks most things over; close to the player the simple parked cars
 * turn into real ones that Hasan can take. Where everything stands comes from Tools/Map/street.py.
 */
UCLASS()
class AUTOMECHATRONIKER_API AStreetThings : public AActor
{
	GENERATED_BODY()

public:
	AStreetThings();

	void Setup(AIslandMap* InMap, const TSharedPtr<FIslandData>& InData, UMaterialInterface* InMaterial, UMaterialInterface* InLeaves, UMaterialInterface* InGrass);

	virtual void Tick(float DeltaSeconds) override;

	/** Darkness: 0 by day, 1 at night. The lamps come on one after the other in between. Sun: brightness of the sun. */
	void SetNight(float InDarkness, float InSun) { Darkness = InDarkness; Sun = InSun; }

	/** Tiles closer than this get their things (metres). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	float ShowDistance = 260.f;

	/** ... and lose them again when they are further away than this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	float DropDistance = 340.f;

	/** Trees closer than this have real branches (metres), further away they are pictures. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	float BranchDistance = 80.f;

	/** Tufts of grass grow this far around the player (metres). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	float GrassDistance = 58.f;

	/** Parked cars closer than this are real ones (metres). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	float RealCarDistance = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
	int32 MaxRealCars = 10;

private:
	/** A real car on a parking space. */
	struct FRealCar
	{
		TWeakObjectPtr<AHasanCar> Car;
		int32 Thing = INDEX_NONE;
		FVector Place = FVector::ZeroVector;
	};

	/** A solid box that stands in for one thing near the player. */
	struct FSolidBox
	{
		TWeakObjectPtr<UBoxComponent> Box;
		int32 Thing = INDEX_NONE;
	};

	void UpdateTiles(const FVector& Viewer);
	void FillTile(int32 Tile);
	void DropTile(int32 Tile);
	/** All lamps, signs ... of a tile that still stand, as one mesh. */
	void BuildThings(int32 Tile);
	double DistanceToTile(int32 Tile, const FVector& Viewer) const;
	/** Calls Visit(index, thing) for everything in the tiles within Reach metres. */
	template <class FVisit>
	void ForThingsNear(const FVector& Viewer, double Reach, FVisit Visit) const;

	/** Something green that is only there around the player, on squares of the ground. */
	struct FGreenery
	{
		TMap<FIntPoint, TWeakObjectPtr<UProceduralMeshComponent>> Squares;
		/** Meshes that wait for the next square */
		TArray<TWeakObjectPtr<UProceduralMeshComponent>> Spare;
	};

	/** Adds the closest missing square, forgets those that are too far away. Side: of a square, in metres. */
	void UpdateGreenery(FGreenery& Greenery, const FVector& Viewer, double Side, double Distance, bool bShadow, UMaterialInterface* Look,
		void (*Fill)(const FIslandData& Data, int32 SquareX, int32 SquareY, FIslandMesh& Out));
	void UpdateSolids(const FVector& Viewer);
	void UpdateLamps(const FVector& Viewer);
	void KnockOver(AHasanCar& Car, float DeltaSeconds);
	void Fall(int32 Index, const FVector& Velocity);
	/** Crates beside the halls around the player. Broken ones are whole again when the player has been away. */
	void UpdateCrates(const FVector& Viewer);
	/** The speed cameras around the player. A broken one is replaced when the player has been away. */
	void UpdateRadars(const FVector& Viewer);
	/** The big bins on wheels, beside some of the lamps in small streets. */
	void FindBins();
	void UpdateBins(const FVector& Viewer);

	void UpdateRealCars(const FVector& Viewer);
	void PutCar(FRealCar& Real, int32 Index);
	void ShowSimpleCar(int32 Index, bool bShow);

	FVector WorldPlace(const FIslandThing& Thing) const;
	FRotator WorldTurn(const FIslandThing& Thing) const;
	UProceduralMeshComponent* MakeMesh(bool bShadow);

	UPROPERTY(Transient)
	TObjectPtr<AIslandMap> Map;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> Material;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> LeavesMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> GrassMaterial;

	TSharedPtr<FIslandData> Data;
	/** Tiles that are there, with their mesh (null if nothing stands in them). */
	TMap<int32, TWeakObjectPtr<UProceduralMeshComponent>> Tiles;
	TMap<int32, TWeakObjectPtr<UProceduralMeshComponent>> SimpleCars;
	FGreenery Grass;
	FGreenery Branches;
	/** Knocked over or driven away; stands there again when the player has been far away. */
	TSet<int32> Gone;
	TArray<FSolidBox> Solids;
	TArray<FRealCar> RealCars;

	/** A real light in one of the closest lamps. The others just look lit. */
	struct FLampLight
	{
		TWeakObjectPtr<USpotLightComponent> Light;
		int32 Thing = INDEX_NONE;
	};
	TArray<FLampLight> LampLights;
	float Darkness = 0.f;
	float Sun = 10.f;
	/** Cars that have left their parking space. */
	TArray<TWeakObjectPtr<AHasanCar>> LooseCars;
	TArray<TWeakObjectPtr<AFallenThing>> Fallen;
	float NextCarCheck = 0.f;
	/** By the number of the hall */
	TMap<int32, TArray<TWeakObjectPtr<ACrate>>> Crates;
	TArray<Radars::FRadar> RadarPlaces;
	/** One for each place, or null */
	TArray<TWeakObjectPtr<ASpeedCamera>> SpeedCameras;

	struct FBinPlace
	{
		FVector Place = FVector::ZeroVector;   // map metres
		FVector2D Front = FVector2D::ZeroVector;
		TWeakObjectPtr<AStreetBin> Bin;
	};
	TArray<FBinPlace> BinPlaces;
};
