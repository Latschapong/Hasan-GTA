// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CrashEffects.generated.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;

/** One glowing bit of metal. */
struct FCrashSpark
{
	FVector Position = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	float Age = 1.f;
	float Life = 0.f;
	float GroundHeight = 0.f;
	/** 1 = off crushed metal, less = off a bullet */
	float Size = 1.f;
};

/** One splinter of paint, plastic or glass that tumbles through the air. */
struct FCrashChip
{
	FVector Position = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	FVector SpinAxis = FVector(0.0, 0.0, 1.0);
	FVector Shape = FVector(1.0, 1.0, 1.0);
	float Angle = 0.f;
	float Spin = 0.f;
};

/** All splinters of one colour from one crash. */
struct FCrashChips
{
	TArray<FCrashChip> Chips;
	float Age = 100.f;
	float GroundHeight = 0.f;
};

struct FCrashPuff
{
	FVector Position = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	float Age = 100.f;
	float Life = 1.f;
	float Size = 40.f;
	float Turn = 0.f;
	float Darkness = 0.f;
	/** 1 = as thick as engine smoke */
	float Strength = 1.f;
	/** 1 = fire that turns into black smoke */
	float Heat = 0.f;
	/** How many times its size it grows */
	float Growth = 2.6f;
};

/** The fire at the muzzle of a gun: only there for a blink. */
struct FMuzzleFlash
{
	FVector Position = FVector::ZeroVector;
	FVector Direction = FVector(1.0, 0.0, 0.0);
	float Size = 1.f;
	float Turn = 0.f;
	float Age = 1.f;
};

/** The glowing streak of a bullet on its way. */
struct FBulletTracer
{
	FVector Start = FVector::ZeroVector;
	FVector Way = FVector::ZeroVector;
	double Length = 0.0;
	double Travelled = 0.0;
	bool bFlying = false;
};

/**
 * Everything that flies around in a crash: sparks, splinters and smoke, for all cars together.
 * Small and home-made: a fixed number of triangles, nothing to import.
 */
UCLASS()
class AUTOMECHATRONIKER_API ACrashEffects : public AActor
{
	GENERATED_BODY()

public:
	ACrashEffects();

	virtual void Tick(float DeltaSeconds) override;

	/** The one of this world. Made when it is needed for the first time. */
	static ACrashEffects* Get(UWorld* World);

	/** Away: the way they fly off. Along: speed of the car, they take a part of it with them. */
	void AddSparks(const FVector& Location, const FVector& Away, const FVector& Along, int32 Count, float Size = 1.f);
	void AddChips(const FVector& Location, const FVector& Away, const FVector& Along, const FLinearColor& Color, int32 Count, float Size);
	/** Darkness: 0 = white steam, 1 = black smoke. */
	void AddSmoke(const FVector& Location, const FVector& Along, float Darkness);
	/** White smoke of rubber on the road. Amount: 0..1 */
	void AddTyreSmoke(const FVector& Location, const FVector& Along, float Amount);
	/** A short puff of stone dust where a bullet went in. */
	void AddDust(const FVector& Location, const FVector& Away, float Size);
	void AddMuzzleFlash(const FVector& Location, const FVector& Direction, float Size);
	void AddTracer(const FVector& Start, const FVector& End);
	/** Fireball, black smoke, sparks, splinters, light and a burnt spot. Power: 1 = a grenade. */
	void AddExplosion(const FVector& Location, float Power);
	/** A blinding white bang without fire. */
	void AddFlashbang(const FVector& Location);
	/** One flame of something that burns. */
	void AddFlame(const FVector& Location, const FVector& Along, float Size);
	/** White smoke behind a rocket. */
	void AddTrail(const FVector& Location, const FVector& Away);
	/** An empty case that jumps out of a gun. */
	void AddCasing(const FVector& Location, const FVector& Away, const FVector& Along, const FLinearColor& Color, float Size);

protected:
	virtual void BeginPlay() override;

private:
	void UpdateSparks(float DeltaSeconds, const FVector& Eye);
	void UpdateChips(float DeltaSeconds);
	void UpdateSmoke(float DeltaSeconds, const FVector& Eye);
	FCrashPuff& NewPuff(const FVector& Location, const FVector& Velocity, float Life, float Size);
	void AddScorch(const FVector& Location, float Size);
	void UpdateShots(float DeltaSeconds, const FVector& Eye);
	float FindGround(const FVector& Location) const;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> SparkMesh;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> ChipMesh;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> SmokeMesh;

	/** Muzzle flashes and tracers */
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> ShotMesh;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Flash;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> MuzzleLight;

	/** Explosions */
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> BlastLight;

	/** Burnt spots on the road */
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> ScorchMesh;

	TArray<FVector> ScorchPositions;
	TArray<FVector> ScorchNormals;
	int32 NextScorch = 0;
	float BlastPower = 0.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> SmokeMaterials;

	TArray<FCrashSpark> Sparks;
	TArray<FCrashChips> ChipGroups;
	TArray<FCrashPuff> Puffs;
	TArray<FMuzzleFlash> MuzzleFlashes;
	TArray<FBulletTracer> Tracers;
	int32 NextFlash = 0;
	int32 NextTracer = 0;
	int32 NextCasing = 0;
	float MuzzlePower = 0.f;
	int32 NextSpark = 0;
	int32 NextChips = 0;
	int32 NextPuff = 0;
	float FlashPower = 0.f;
};
