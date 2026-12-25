// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DemoStreet.generated.h"

class UPostProcessComponent;
class UProceduralMeshComponent;
struct FAutoBox;
struct FAutoModel;
enum class ESurfaceKind : uint8;

/**
 * The first playable bit of Schlieren: Garage Buenzli, apartment blocks, a ring road, a parking lot
 * with a stunt ramp. Everything is built from code when the game starts.
 * With the island map around it (see AIslandMap) this is a quarter of Schlieren with open roads out.
 */
UCLASS()
class AUTOMECHATRONIKER_API ADemoStreet : public AActor
{
	GENERATED_BODY()

public:
	ADemoStreet();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Demo")
	TObjectPtr<UProceduralMeshComponent> StreetMesh;

	/** Everything of the street that can be seen (and hit by bullets) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UProceduralMeshComponent>> Models;

	/** Warm, slightly hazy San Andreas colours */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Demo")
	TObjectPtr<UPostProcessComponent> ColorGrading;

	/** The island is there: leave out the painted hills and open the way out. Set this before BeginPlay. */
	bool bIslandAround = false;

	/** What a part of the street is made of: its colour tells. */
	ESurfaceKind FindSurface(const USceneComponent* Part, int32 Section) const;

protected:
	virtual void BeginPlay() override;

private:
	void AddWalls(TConstArrayView<FAutoBox> Boxes);
	/** Tells the police how to get around here, as long as there is no real map. */
	void TellRoads();
	void AddWall(const FVector& Center, const FVector& Size, const FRotator& Rotation);
	void AddParkedCar(const FVector& Location, float Yaw, uint32 HexColor);
	UProceduralMeshComponent* AddMesh(const FAutoModel& Model, const FVector& Location, const FRotator& Rotation);
};
