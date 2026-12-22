// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CarDamage.generated.h"

class UMaterialInterface;
class UProceduralMeshComponent;
struct FAutoModel;

/** One colour section of the car's model with its dents. */
struct FDentedSection
{
	TArray<FVector> RestPositions;
	TArray<FVector> RestNormals;
	TArray<FVector> Positions;
	TArray<FVector> Normals;
};

struct FDentedPart
{
	UProceduralMeshComponent* Mesh = nullptr;
	const FAutoModel* Model = nullptr;
	/** Where the part sits in the car */
	FVector Offset = FVector::ZeroVector;
	TArray<FDentedSection> Sections;
};

struct FCarWindow
{
	int32 Section = -1;
	FVector Middle = FVector::ZeroVector;
	/** 0 = fine, above CrackedAt = cracked, 1 = gone */
	float Hurt = 0.f;
	bool bCracked = false;
	bool bGone = false;
};

/**
 * Crash damage: pushes the car's bodywork in where it was hit, cracks and breaks the windows and
 * tells the car when the engine should smoke. The car always stays drivable.
 */
UCLASS()
class AUTOMECHATRONIKER_API UCarDamageComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Once, after the models are built. */
	void Setup(UProceduralMeshComponent* Body, UProceduralMeshComponent* LeftDoor, UProceduralMeshComponent* RightDoor);

	/**
	 * All in the car's own space. Point: middle of the hit area on the body. Inwards: the way the metal is pushed.
	 * HalfWidth: how wide the thing is that it hit. Speed: how much speed the car lost in that direction (cm/s).
	 * Returns how deep the dent is (cm), 0 = nothing happened.
	 */
	float Crash(const FVector& Point, const FVector& Inwards, float HalfWidth, float Speed);

	/** 0 = like new, 1 = scrap metal. */
	float GetAmount() const { return Amount; }

	/** 0 = no smoke, 1 = black smoke. */
	float GetEngineSmoke() const { return FMath::Clamp((EngineHurt - 0.4f) / 0.6f, 0.f, 1.f); }

private:
	void ReadModels();
	void HurtWindows(const FVector& Point, const FVector& Inwards, float Speed);
	void CrackWindow(const FCarWindow& Window, const FVector& Point);
	void BreakWindow(FCarWindow& Window);

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> BodyMesh;

	/** Ready from the start, so that Unreal has finished its shaders before the first window cracks. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> Cracks;

	TArray<FDentedPart> Parts;
	TArray<FCarWindow> Windows;
	float Amount = 0.f;
	float EngineHurt = 0.f;
	int32 NumCrashes = 0;
};
