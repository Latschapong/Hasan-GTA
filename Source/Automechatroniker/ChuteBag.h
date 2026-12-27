// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ChuteBag.generated.h"

class UProceduralMeshComponent;

/**
 * A parachute in its bag, standing where the view is good: on mountains, roofs and at the airport. Somebody always leaves a new one.
 * The same thing is also the heap of cloth that lies around after a landing.
 */
UCLASS()
class AUTOMECHATRONIKER_API AChuteBag : public AActor
{
	GENERATED_BODY()

public:
	AChuteBag();

	/** Ground: where it stands. Yaw: where its back looks */
	static AChuteBag* Put(UWorld* World, const FVector& Ground, float Yaw);
	/** The cloth after a landing. It is gone after a while */
	static void LeaveHeap(UWorld* World, const FVector& Ground, float Yaw);
	/** The bag on somebody's back */
	static void BuildPack(UProceduralMeshComponent* Target);

	virtual void Tick(float DeltaSeconds) override;

	bool IsThere() const { return bThere && !bHeap; }

private:
	bool CanTake(const class AHasanCharacter& Hasan) const;
	void Show(bool bNewThere);

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Mesh;

	bool bThere = true;
	bool bHeap = false;
	float Age = 0.f;
};
