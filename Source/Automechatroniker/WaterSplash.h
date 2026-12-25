// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WaterSplash.generated.h"

class UMaterialInstanceDynamic;
class UProceduralMeshComponent;

/** Everything that water does around people and cars: drops, spray, rings on the surface, bubbles, wet footprints. */
UCLASS()
class AUTOMECHATRONIKER_API AWaterSplash : public AActor
{
	GENERATED_BODY()

public:
	AWaterSplash();

	virtual void Tick(float DeltaSeconds) override;

	/** The one of this world. Made when it is needed for the first time. */
	static AWaterSplash* Get(UWorld* World);

	/** Something falls into the water, at its surface. Power: 0 = a hand, 1 = Hasan from the bridge, 2 = a car */
	void AddSplash(const FVector& Place, const FVector& Along, float Power);
	/** A few drops fly off, down to this height: the water, or the ground */
	void AddDrops(const FVector& Place, const FVector& Way, int32 Count, float Spread, float Size, double Floor);
	/** A ring that runs over the water */
	void AddRing(const FVector& Place, float Size, float Seconds);
	/** White water. Drift: where it goes (cm/s) */
	void AddFoam(const FVector& Place, const FVector& Drift, float Size, float Seconds);
	/** Air on its way up. It bursts at the surface */
	void AddBubbles(const FVector& Place, double Surface, int32 Count, float Size);
	/** A dark wet spot on dry ground */
	void AddPrint(const FVector& Ground, float Size);

private:
	struct FDrop
	{
		FVector At = FVector::ZeroVector;
		FVector Speed = FVector::ZeroVector;
		float Size = 0.f;
		float Age = 0.f;
		float Life = 0.f;
		/** Bubbles rise until here, and drops fall until here */
		double End = 0.0;
	};

	struct FRing
	{
		FVector At = FVector::ZeroVector;
		FVector Drift = FVector::ZeroVector;
		float Size = 0.f;
		float Age = 0.f;
		float Life = 0.f;
	};

	void MakeSection(int32 Section, int32 NumQuads);
	/** Quads lie flat on the water */
	void ShowFlat(int32 Section, const TArray<FRing>& All, bool bGrows);
	void ShowRings();
	void ShowDrops(int32 Section, const TArray<FDrop>& All, const FVector& Eye);
	void SetColors();
	void Send(int32 Section, const TArray<FVector>& Positions);

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Mesh;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Looks;

	TArray<FDrop> Drops;
	TArray<FDrop> Bubbles;
	TArray<FDrop> Sprays;
	TArray<FRing> Rings;
	TArray<FRing> Foams;
	TArray<FRing> Prints;
	int32 NextDrop = 0;
	int32 NextBubble = 0;
	int32 NextSpray = 0;
	int32 NextRing = 0;
	int32 NextFoam = 0;
	int32 NextPrint = 0;
	/** The water does not shine by itself: darker at night */
	bool bDark = false;
	/** Nothing to draw when it reaches zero */
	float Busy = 0.f;
};
