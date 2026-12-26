// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "LootBag.generated.h"

class AHasanCharacter;
class UGunStrapComponent;

/**
 * The sports bag on Hasan's back with what he has stolen. It gets thicker and heavier, and he gets slower.
 * What is in it is no money yet: some of the notes are on a list at the police. Edi swaps all of them for a share, or he counts them at home and takes the risk.
 */
UCLASS()
class AUTOMECHATRONIKER_API ULootBagComponent : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	ULootBagComponent(const FObjectInitializer& Initializer);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Marked: how many of these francs are on the list */
	void Add(int32 Francs, int32 Marked);
	int32 GetValue() const { return Value; }
	/** Nobody can see that from outside */
	int32 GetMarked() const { return MarkedValue; }
	/** 0..1 */
	float GetFill() const;
	/** How fast he still is with it: 1 = as always */
	float GetSpeedPart() const { return 1.f - 0.2f * GetFill(); }
	/** The same bag somewhere else */
	static void BuildBag(UProceduralMeshComponent* Target);
	/** Somebody has taken it from him, or it has been emptied */
	void Clear();

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<AHasanCharacter> Hasan;

	UPROPERTY(Transient)
	TObjectPtr<UGunStrapComponent> Strap;

	int32 Value = 0;
	int32 MarkedValue = 0;
	/** The bag swings a little behind his steps (cm) */
	FVector Swing = FVector::ZeroVector;
	FVector SwingSpeed = FVector::ZeroVector;
	FVector LastVelocity = FVector::ZeroVector;
};
