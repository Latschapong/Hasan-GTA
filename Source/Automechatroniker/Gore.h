// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Gore.generated.h"

class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
struct FBodyPiece;
struct FHitResult;

/** Blood under one sole or on one tyre, and where it was put down last. */
struct FBloodyFoot
{
	/** 0..1 */
	float Wet = 0.f;
	FVector Last = FVector::ZeroVector;
	FVector LastLeft = FVector::ZeroVector;
	FVector LastRight = FVector::ZeroVector;
};

/**
 * Blood and worse, for the whole street together: drops that fly and leave spots, splashes on walls that run down, pools that grow,
 * red footprints and tyre marks, lumps of flesh and whole limbs. The oldest things make room for new ones.
 */
UCLASS()
class AUTOMECHATRONIKER_API AGore : public AActor
{
	GENERATED_BODY()

public:
	AGore();

	virtual void Tick(float DeltaSeconds) override;

	/** The one of this world. Made when it is needed for the first time. */
	static AGore* Get(UWorld* World);
	/** The same, or null if nothing has happened yet. */
	static AGore* Find(const UWorld* World);

	/** A bullet or a blow goes in here. Way: where it flies. Power: 0.3 = a fist, 1 = a pistol, 2 = a shotgun. Behind the body it splashes on the wall. */
	void Hit(const FVector& Place, const FVector& Way, float Power, const AActor* Body);
	/** Something bursts: a head, a body in an explosion. */
	void Burst(const FVector& Place, const FVector& Way, float Power);
	/** A few drops. */
	void Drip(const FVector& Place, const FVector& Speed, int32 Count, float Size = 1.f);
	/** A jet out of a cut artery: called all the time while it lasts. */
	void Squirt(const FVector& Place, const FVector& Way, float Strength);
	/** Slowly grows to this radius (cm) in this time (s). */
	void AddPool(const FVector& Place, float Radius, float Seconds);
	/** A limb or a head flies away. */
	void AddPiece(const FBodyPiece& Piece, const TCHAR* Texture, const FVector& Velocity);
	/** Dragged over the ground from one place to the next. */
	void AddSmear(const FVector& From, const FVector& To, float HalfWidth, float Strength);

	/** A foot comes down. If it has stepped into blood, it leaves prints. */
	void Step(FBloodyFoot& Foot, const FVector& Place, const FVector& Forward, bool bLeft);
	/** A tyre rolls on to here. */
	void Roll(FBloodyFoot& Tyre, const FVector& Place, const FVector& Normal, const FVector& Across, float HalfWidth);

	/** Everything clean again. */
	void Clean();

	int32 CountSpots() const { return SpotsMade; }
	int32 CountDrops() const;

protected:
	virtual void BeginPlay() override;

private:
	/** The cells of T_Blood.jpg */
	enum ECell : int32 { FirstSplash = 0, NumSplashes = 6, FirstFlying = 6, NumFlying = 4, FirstPool = 10, FirstDrips = 12, ShoePrint = 14, SmearCell = 15 };

	/** One four-cornered bit of the picture on some surface */
	struct FSpot
	{
		FVector Corners[4];
		FVector2D UVs[4];
		FVector Normal = FVector(0.0, 0.0, 1.0);
		float From = 0.f;
		float To = 0.f;
		float GrowTime = 0.1f;
		float Age = 0.f;
	};
	struct FDrop
	{
		FVector Place = FVector::ZeroVector;
		FVector Checked = FVector::ZeroVector;
		FVector Speed = FVector::ZeroVector;
		float Size = 1.f;
		float Life = 0.f;
	};
	struct FLump
	{
		FVector Place = FVector::ZeroVector;
		FVector Speed = FVector::ZeroVector;
		FVector Shape = FVector::OneVector;
		FQuat Turned = FQuat::Identity;
		FVector SpinAxis = FVector(1.0, 0.0, 0.0);
		float Spin = 0.f;
		bool bFlying = false;
		bool bUsed = false;
	};
	struct FPool
	{
		FVector Place = FVector::ZeroVector;
		float Radius = 0.f;
		float GrowTime = 1.f;
		float Age = 0.f;
	};
	struct FMist
	{
		FVector Place = FVector::ZeroVector;
		FVector Speed = FVector::ZeroVector;
		float Size = 10.f;
		float Age = 10.f;
	};
	struct FFlyingPiece
	{
		FVector Speed = FVector::ZeroVector;
		FVector SpinAxis = FVector(0.0, 1.0, 0.0);
		/** The long side, in the space of the piece */
		FVector Long = FVector(1.0, 0.0, 0.0);
		float Spin = 0.f;
		float Radius = 5.f;
		bool bFlying = false;
		float Bleeding = 0.f;
	};

	bool Trace(const FVector& From, const FVector& To, FHitResult& OutHit) const;
	FSpot& NewSpot();
	/** Along: which way the picture's right side points. */
	void AddSpot(int32 Cell, const FVector& Place, const FVector& Normal, const FVector& Along, double HalfLength, double HalfWidth, float From, float To, float GrowTime);
	void SplashOn(const FHitResult& Surface, const FVector& Way, float Size);
	void AddDrop(const FVector& Place, const FVector& Speed, float Size);
	void AddMist(const FVector& Place, const FVector& Speed, float Size);
	void AddLump(const FVector& Place, const FVector& Speed, float Size);

	void UpdateSpots(float DeltaSeconds);
	void UpdateDrops(float DeltaSeconds, const FVector& Eye);
	void UpdateLumps(float DeltaSeconds);
	void UpdateMist(float DeltaSeconds, const FVector& Eye);
	void UpdatePieces(float DeltaSeconds);

	static constexpr int32 SpotsPerBlock = 40;
	static constexpr int32 NumBlocks = 40;
	static constexpr int32 NumDrops = 260;
	static constexpr int32 NumLumps = 60;
	static constexpr int32 NumMist = 10;
	static constexpr int32 MostPieces = 14;
	static constexpr int32 MostPools = 70;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> SpotMesh;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> DropMesh;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> LumpMesh;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> MistMesh;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UProceduralMeshComponent>> PieceMeshes;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> MistMaterials;

	TArray<FSpot> Spots;
	TArray<FDrop> Drops;
	TArray<FLump> Lumps;
	TArray<FPool> Pools;
	TArray<FMist> Mist;
	TArray<FFlyingPiece> Pieces;
	/** Seconds until the block is drawn again; negative = nothing to do */
	TArray<float> BlockWait;
	int32 NextDrop = 0;
	int32 NextLump = 0;
	int32 NextPool = 0;
	int32 NextMist = 0;
	int32 NextPiece = 0;
	int32 SpotsMade = 0;
	int32 Odd = 0;
	bool bDropsShown = false;
	bool bLumpsMoving = false;
};
