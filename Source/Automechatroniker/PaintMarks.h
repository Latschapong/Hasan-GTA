// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "PaintMarks.generated.h"

/** What somebody has sprayed on one thing: a wall, a street, a car door. It sticks to it and moves with it; the oldest spots make room for new ones. */
UCLASS()
class AUTOMECHATRONIKER_API UPaintMarksComponent : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	explicit UPaintMarksComponent(const FObjectInitializer& ObjectInitializer);

	/** One soft spot of paint. All in the world. Radius in cm. Strength 0..1 */
	static void AddSpot(USceneComponent* Target, const FVector& Point, const FVector& Normal, const FLinearColor& Color, float Radius, float Strength);
	/** Too much of it: a drop runs down from here */
	static void AddDrip(USceneComponent* Target, const FVector& Point, const FVector& Normal, const FLinearColor& Color, float Length);

	/** The metal here has just been bent: the paint would hang in the air. Point in the space of Target. */
	static void ClearNear(USceneComponent* Target, const FVector& Point, double Radius);
	static UPaintMarksComponent* Find(USceneComponent* Target);

	int32 CountSpots() const { return SpotsMade; }

private:
	static UPaintMarksComponent* GetOn(USceneComponent* Target);
	/** Four corners around a place on the thing, all in its own space */
	void Add(const FVector& Place, const FVector& Out, const FVector& Along, const FVector& Across, const FColor& Color);
	void Draw();

	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<FColor> Colors;
	int32 NextSpot = 0;
	int32 SpotsMade = 0;
};
