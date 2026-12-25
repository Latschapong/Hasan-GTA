// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StreetProp.generated.h"

class UProceduralMeshComponent;
struct FAutoModel;

/** One small thing that stands around or is carried by somebody, and does nothing by itself */
UCLASS()
class AUTOMECHATRONIKER_API AStreetProp : public AActor
{
	GENERATED_BODY()

public:
	AStreetProp();

	/** Block: half the size of what one runs into, zero = nothing */
	static AStreetProp* Put(UWorld* World, const FAutoModel& Model, const FTransform& Place, const FVector& Block = FVector::ZeroVector);

	void Show(bool bVisible);
	void MoveTo(const FTransform& Place);

private:
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Mesh;
};
