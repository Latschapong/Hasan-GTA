// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DroppedCash.generated.h"

class ACitizen;
class UProceduralMeshComponent;

/** A wallet on the ground, with the notes around it. Hasan picks it up by walking over it. */
UCLASS()
class AUTOMECHATRONIKER_API ADroppedCash : public AActor
{
	GENERATED_BODY()

public:
	ADroppedCash();

	virtual void Tick(float DeltaSeconds) override;

	/** Near: somewhere above the ground. From: whose money it really is, or null if it is his own or nobody asks */
	static ADroppedCash* Put(UWorld* World, const FVector& Near, int32 Francs, ACitizen* From = nullptr);

	int32 GetFrancs() const { return Francs; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Notes;

	int32 Francs = 0;
	float Age = 0.f;
	TWeakObjectPtr<ACitizen> From;
};
