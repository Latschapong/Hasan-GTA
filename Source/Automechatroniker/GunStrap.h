// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "GunStrap.generated.h"

class UHasanBodyComponent;

/**
 * The strap of the gun on his back: from the gun over the left shoulder, across the chest, under the right arm and back to the gun.
 * It lies on his hoodie and bends with it. It also knows where his back is, so the gun lies on it and does not float behind it.
 */
UCLASS()
class AUTOMECHATRONIKER_API UGunStrapComponent : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	/** Finds the way around his body, once, on the standing model. */
	void Prepare(const UHasanBodyComponent& Body);

	/**
	 * His back right now, in the space of the body: X = up along the back, Y = away from it, Z = to his left.
	 * The place is where a flat thing would touch it, between the shoulder blades.
	 */
	FTransform FindBack(const UHasanBodyComponent& Body) const;

	/** Bends the strap along with him. Top and Bottom: where it is fixed to the gun. */
	void Follow(const UHasanBodyComponent& Body, const FVector& Top, const FVector& Bottom);

private:
	/** A place on the hoodie, tied to the nearest point of the model */
	struct FAnchor
	{
		int32 Vertex = 0;
		/** From that point to the strap, and away from the body, on the standing model */
		FVector Offset = FVector::ZeroVector;
		FVector Out = FVector::ZeroVector;
	};

	static void Bend(const UHasanBodyComponent& Body, const FAnchor& Anchor, FVector& OutPlace, FVector& OutAway);

	TArray<FAnchor> Anchors;
	/** Points of his back, from the hips to the hood */
	TArray<int32> BackVertices;
};
