// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShopHouse.generated.h"

class AHasanCharacter;
class AMate;
class AMissions;
class UBoxComponent;
class UPointLightComponent;
class UProceduralMeshComponent;

/**
 * A small house with one room, a big window, and a glass door that opens by itself: what the village shop, the clothes shop and the barber have in common.
 * Needs a flat place of 11.6 x 12.8 m. Origin = the middle on the ground, X out through the door, Y to the right.
 */
UCLASS(Abstract)
class AUTOMECHATRONIKER_API AShopHouse : public AActor
{
	GENERATED_BODY()

public:
	AShopHouse();

	virtual void Tick(float DeltaSeconds) override;

	FVector ToWorld(const FVector& Local) const { return GetActorTransform().TransformPosition(Local); }
	FVector ToLocal(const FVector& Spot) const { return GetActorTransform().InverseTransformPosition(Spot); }

protected:
	virtual void BeginPlay() override;

	/** With Hasan, as soon as the game has one */
	virtual void Live(AHasanCharacter& Hasan, float DeltaSeconds) {}
	/** Does the door open for him? */
	virtual bool IsDoorFree(const AHasanCharacter& Hasan) const { return true; }
	virtual void Greet() {}

	// ---- The same numbers as in Tools/Blender/laedeli.py and stylists.py, with Y to the right ----
	static constexpr double Back = -400.0;
	static constexpr double Front = 290.0;
	static constexpr double HalfY = 440.0;
	static constexpr double High = 290.0;

	/** Between the walls, or so much further out through the door */
	bool IsInside(const FVector& Local, double Further = 0.0) const;
	void AddWall(const FVector& Middle, const FVector& Half);
	/** Here only as long as Hasan is near, and only once there is ground to stand on. True: has just come */
	bool UpdateClerk(const AHasanCharacter& Hasan, TArrayView<const int32> Kinds, const FVector& Spot, float Yaw, int32 GunSlot, bool bMayCome);
	bool HasClerk() const;
	void SayOne(TArrayView<const TCHAR* const> Lines);
	/** Is his gun on the shopkeeper right now? */
	bool IsAimedAt(const AHasanCharacter& Hasan) const { return IsAimedAt(Hasan, Clerk.Get()); }
	bool IsAimedAt(const AHasanCharacter& Hasan, const AMate* Somebody) const;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Place;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Door;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPointLightComponent> Lamp;

	/** Outside, at night */
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPointLightComponent> SignLamp;

	UPROPERTY(Transient)
	TObjectPtr<UBoxComponent> DoorWall;

	TWeakObjectPtr<AMissions> Missions;
	TWeakObjectPtr<AMate> Clerk;
	float LinePause = 0.f;
	bool bGreeted = false;

private:
	void UpdateDoor(const AHasanCharacter& Hasan, float DeltaSeconds);

	int32 Topic = 0;
	/** 0 closed, 1 open */
	float DoorOpen = 0.f;
};
