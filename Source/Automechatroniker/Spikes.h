// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Spikes.generated.h"

class UProceduralMeshComponent;

/** A strip of nails across the road. Every tyre that rolls over it goes flat. */
UCLASS(NotPlaceable, Transient)
class AUTOMECHATRONIKER_API ASpikes : public AActor
{
	GENERATED_BODY()

public:
	ASpikes();

	virtual void Tick(float DeltaSeconds) override;

	/** Middle: on the road. Yaw: along the road, the strip lies across it. */
	static ASpikes* Lay(UWorld* World, const FVector& Middle, float Yaw);

private:
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Mesh;

	void Build();
	/** It unrolls from the roadside: 0..1 */
	float Unrolled = 0.f;
};
