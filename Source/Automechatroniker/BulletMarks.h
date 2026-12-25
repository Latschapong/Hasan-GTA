// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "BulletMarks.generated.h"

/** The bullet holes in one thing (a car door, a street). They stick to it and move with it; the oldest ones make room for new ones. */
UCLASS()
class AUTOMECHATRONIKER_API UBulletMarksComponent : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	explicit UBulletMarksComponent(const FObjectInitializer& ObjectInitializer);

	/** Makes a hole in this thing. All in the world. bMetal: bare metal around the hole, otherwise crumbled stone. */
	static void AddMark(USceneComponent* Target, const FVector& Point, const FVector& Normal, bool bMetal, float Size);

	/** The metal here has just been bent: the holes would hang in the air. Point in the space of Target. */
	static void ClearNear(USceneComponent* Target, const FVector& Point, double Radius);
	static UBulletMarksComponent* Find(USceneComponent* Target);

private:
	void Draw();

	TArray<FVector> Places;
	TArray<FVector> Holes;
	TArray<FVector> Rims;
	TArray<FVector> HoleNormals;
	TArray<FVector> RimNormals;
	int32 NextMark = 0;
};
