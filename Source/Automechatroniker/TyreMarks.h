// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TyreMarks.generated.h"

class UProceduralMeshComponent;

/** Where the black line of one wheel ended last time. */
struct FTyreTrack
{
	FVector Left = FVector::ZeroVector;
	FVector Right = FVector::ZeroVector;
	float Strength = 0.f;
	bool bDrawing = false;
};

/** The black lines that sliding and spinning wheels leave on the road, for all cars together. The oldest ones make room for new ones. */
UCLASS()
class AUTOMECHATRONIKER_API ATyreMarks : public AActor
{
	GENERATED_BODY()

public:
	ATyreMarks();

	/** The one of this world. Made when it is needed for the first time. */
	static ATyreMarks* Get(UWorld* World);

	/** Draws the line of one wheel on to this place. Across: along the axle. Strength: 0 = lifts the brush, 1 = black. */
	void Extend(FTyreTrack& Track, const FVector& Place, const FVector& Normal, const FVector& Across, float HalfWidth, float Strength);

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Lines;

	/** The lines are cut in blocks, so that only a small part is drawn anew */
	struct FBlock
	{
		TArray<FVector> Positions;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
	};
	TArray<FBlock> Blocks;
	int32 NextQuad = 0;
};
