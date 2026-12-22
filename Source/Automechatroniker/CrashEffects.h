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
	void AddSparks(const FVector& Location, const FVector& Away, const FVector& Along, int32 Count);
	void AddChips(const FVector& Location, const FVector& Away, const FVector& Along, const FLinearColor& Color, int32 Count, float Size);
	/** Darkness: 0 = white steam, 1 = black smoke. */
	void AddSmoke(const FVector& Location, const FVector& Along, float Darkness);

protected:
	virtual void BeginPlay() override;

private:
	void UpdateSparks(float DeltaSeconds, const FVector& Eye);
	void UpdateChips(float DeltaSeconds);
	void UpdateSmoke(float DeltaSeconds, const FVector& Eye);
	float FindGround(const FVector& Location) const;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> SparkMesh;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> ChipMesh;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> SmokeMesh;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Flash;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> SmokeMaterials;

	TArray<FCrashSpark> Sparks;
	TArray<FCrashChips> ChipGroups;
	TArray<FCrashPuff> Puffs;
	int32 NextSpark = 0;
	int32 NextChips = 0;
	int32 NextPuff = 0;
	float FlashPower = 0.f;
};
