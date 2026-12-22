// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LoosePart.generated.h"

class UBoxComponent;
class UProceduralMeshComponent;

/** A bumper or bonnet that has come off a car. It tumbles over the road and disappears after a while. */
UCLASS()
class AUTOMECHATRONIKER_API ALoosePart : public AActor
{
	GENERATED_BODY()

public:
	ALoosePart();

	/** Makes a loose copy of Source where it is now, and hides Source. */
	static void BreakOff(UProceduralMeshComponent* Source, const FVector& Velocity, const FVector& Spin);

private:
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UBoxComponent> Box;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Mesh;
};
