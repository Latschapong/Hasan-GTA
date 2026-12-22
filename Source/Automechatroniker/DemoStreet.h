// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DemoStreet.generated.h"

class UPostProcessComponent;
class UProceduralMeshComponent;
struct FAutoModel;

/**
 * The first playable bit of Schlieren: Garage Buenzli, apartment blocks, a ring road, a parking lot
 * with a stunt ramp. Everything is built from code when the game starts.
 * The real Limmattal map replaces this later.
 */
UCLASS()
class AUTOMECHATRONIKER_API ADemoStreet : public AActor
{
	GENERATED_BODY()

public:
	ADemoStreet();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Demo")
	TObjectPtr<UProceduralMeshComponent> StreetMesh;

	/** Warm, slightly hazy San Andreas colours */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Demo")
	TObjectPtr<UPostProcessComponent> ColorGrading;

protected:
	virtual void BeginPlay() override;

private:
	void AddWall(const FVector& Center, const FVector& Size, const FRotator& Rotation);
	void AddParkedCar(const FVector& Location, float Yaw, uint32 HexColor);
	UProceduralMeshComponent* AddMesh(const FAutoModel& Model, const FVector& Location, const FRotator& Rotation);
};
