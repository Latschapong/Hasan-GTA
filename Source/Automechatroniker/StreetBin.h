// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StreetBin.generated.h"

class UBoxComponent;
class UProceduralMeshComponent;

/** A bin on wheels at the edge of the road. Stands there until a car comes; then it flies, and so does what is in it. */
UCLASS()
class AUTOMECHATRONIKER_API AStreetBin : public AActor
{
	GENERATED_BODY()

public:
	AStreetBin();

	virtual void Tick(float DeltaSeconds) override;

	/** Ground: the middle of its foot. Its front looks along Yaw */
	static AStreetBin* Put(UWorld* World, const FVector& Ground, float Yaw);

	/** Everything flies. Push: speed in cm/s */
	void KnockOver(const FVector& Push);
	void TakeBlast(const FVector& Location, float Power, double Radius);
	bool IsStanding() const { return !bGone; }

private:
	/** Somebody has put it up again */
	void PutUp();
	/** One full bag in the air */
	void ThrowBag(const FVector& Push);

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UBoxComponent> Box;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Lid;

	bool bGone = false;
	/** Seconds since it was knocked over */
	float GoneTime = 0.f;
};
