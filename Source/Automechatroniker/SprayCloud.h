// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SprayCloud.generated.h"

class AHasanCharacter;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;
class UWaterSoundComponent;

/** One of the colours that Hasan has with him, or the lighter that he holds in front of the nozzle */
struct FSprayInk
{
	const TCHAR* Name;
	FLinearColor Color;
	bool bBurns;
};

/**
 * What comes out of Hasan's spray can: a cloud that paints walls and cars, and faces. Whoever gets it into the eyes sees nothing for a while.
 * With a lighter in front of it, it is a small flamethrower.
 */
UCLASS()
class AUTOMECHATRONIKER_API ASprayCloud : public AActor
{
	GENERATED_BODY()

public:
	ASprayCloud();

	virtual void Tick(float DeltaSeconds) override;

	/** The one of this world. Made when it is needed for the first time. */
	static ASprayCloud* Get(UWorld* World);

	/** Called 20 times per second while he sprays */
	void Puff(AHasanCharacter& Hasan, const FVector& Nozzle, const FVector& Way, int32 Ink);

	static int32 CountInks();
	static const FSprayInk& GetInk(int32 Ink);

private:
	void Paint(AHasanCharacter& Hasan, const FVector& Nozzle, const FVector& Way, const FSprayInk& Ink);
	void Burn(AHasanCharacter& Hasan, const FVector& Nozzle, const FVector& Way);
	void Draw();

	struct FMistDrop
	{
		FVector Place = FVector::ZeroVector;
		FVector Speed = FVector::ZeroVector;
		float Age = 100.f;
		float Life = 1.f;
	/** How far it can still fly (cm) */
	double Room = 0.0;
	};

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Mist;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPointLightComponent> Glow;

	UPROPERTY(VisibleAnywhere, Category = "Sound")
	TObjectPtr<UWaterSoundComponent> Hiss;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Look;

	TArray<FMistDrop> Drops;
	int32 NextDrop = 0;
	float SincePuff = 100.f;
	/** Where the last spot sits, in the space of the thing it is on: the next one is joined to it */
	TWeakObjectPtr<USceneComponent> LineTarget;
	FVector LineEnd = FVector::ZeroVector;
	bool bLineGoesOn = false;
	bool bFlame = false;
	bool bAnyMist = false;
	float GroundPause = 0.f;
	float CrimePause = 0.f;
};
