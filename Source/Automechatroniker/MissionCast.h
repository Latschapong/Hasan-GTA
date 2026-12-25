// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Citizen.h"
#include "MissionCast.generated.h"

struct FAutoModel;

/** What is in the hands of somebody from the story */
enum class EMateThing : uint8
{
	None,
	/** Kevin's weed burner, with the bottle of gas on his back. For weeds */
	Burner,
	/** With a silencer made out of a Thermos */
	Grinder,
	/** A car wheel, carried in front of the belly */
	Wheel
};

/**
 * Somebody from the story: Kevin, Herr Buenzli, Edi, Frau Hufschmid. Does what the mission says, and nothing else impresses them.
 * Can still be hurt, and Kevin rides along in Hasan's car.
 */
UCLASS()
class AUTOMECHATRONIKER_API AMate : public ACitizen
{
	GENERATED_BODY()

public:
	/** Ground: where the feet are. GunSlot: 0 = no gun, see UHasanWeaponsComponent */
	static AMate* Make(UWorld* World, int32 Kind, const FVector& Ground, float Yaw, int32 GunSlot = 0);

	// ---- Orders. The last one counts ----
	/** Stands there. Face: where they look, or null */
	void Stay(const FVector* Face = nullptr);
	/** Walks behind Hasan, and rides with him if he drives */
	void Follow();
	/** From point to point. Speed in cm/s */
	void WalkTo(const TArray<FVector>& Points, float Speed);
	/** Has nothing to walk any more */
	bool IsThere() const { return Order != EOrder::Walk; }
	/** Walks on tiptoe, below the sensors */
	void SetQuiet(bool bNewQuiet) { bQuiet = bNewQuiet; }
	/** Puts them there at once, on their feet */
	void PutAt(const FVector& Ground, float Yaw);
	void PutInCar(AHasanCar* Car);
	/** Sits behind the wheel of this car at once. See FCarPilot for the driving */
	void TakeWheel(AHasanCar* Car);
	/** Opens the door and gets out, and then does what the last order says. The car should stand */
	void GetOut();
	/** On something soft: Ground is where the feet are, Yaw where they look. Ends with PutAt */
	void SitAt(const FVector& Ground, float Yaw);

	/** What they do while they stand */
	void Play(EPersonAct NewAct) { StandAct = NewAct; }
	/** Says something for so long: looks at the listener and moves an arm if it is loud. */
	void Talk(float Seconds, bool bLoud);
	void LookTo(const FVector& Place, float Seconds);

	void Hold(EMateThing NewThing);
	EMateThing GetThing() const { return Thing; }
	/** Holds the burner up to this place and lets it burn. Null: off */
	void Burn(const FVector* Target);
	/** Points the gun there, and shoots once if asked. The gun goes away with the next order. Beside the driver they only point it */
	void AimAt(const FVector& Target, bool bFire);

	bool IsRiding() const { return bInSeat && RideTime < 0.f; }
	/** There should only be one of him at a time */
	bool IsKevin() const;
	AHasanCar* GetRide() const { return Ride.Get(); }

	virtual bool IsFriend() const override { return true; }
	virtual bool IsQuiet() const override { return bQuiet; }
	virtual void Threaten(AActor* By) override {}
	virtual void Hear(EStreetNoise Noise, const FVector& Place, AActor* By) override {}
	virtual void FeelBullet(const FVector& From, AActor* By) override {}
	virtual void Destroyed() override;

protected:
	virtual bool Act(float DeltaSeconds) override;
	virtual void SeeHasan(float DeltaSeconds) override {}
	virtual void FleeFrom(const FVector& Place, float Seconds) override {}
	virtual void React(AActor* By, bool bWithGun) override;

private:
	enum class EOrder : uint8
	{
		Stay,
		Follow,
		Walk
	};

	void FollowHasan(float DeltaSeconds);
	void WalkAlong();
	/** Into the seat beside the driver, or out of it: a short moment through the door */
	void MoveThroughDoor(float DeltaSeconds);
	void StepOut();
	void UpdateThing(float DeltaSeconds);
	/** Large maps bring the ground a moment later than the people: until then nobody falls */
	void WaitForGround(float DeltaSeconds);

	EOrder Order = EOrder::Stay;
	TArray<FVector> Points;
	float PointsSpeed = 150.f;
	bool bFaces = false;
	FVector Face = FVector::ZeroVector;
	EPersonAct StandAct = EPersonAct::None;
	float TalkTime = 0.f;
	bool bLoudTalk = false;
	float LookTime = 0.f;
	FVector LookPlace = FVector::ZeroVector;
	bool bQuiet = false;
	bool bSitsDown = false;
	/** Seconds that he still waits for it, 0 = he stands on it */
	float GroundTime = 0.f;
	bool bHangs = false;

	TWeakObjectPtr<AHasanCar> Ride;
	/** Seconds since they began to get in or out, negative = does neither */
	float RideTime = -1.f;
	bool bGetsOut = false;

	EMateThing Thing = EMateThing::None;
	bool bBurns = false;
	FVector BurnTarget = FVector::ZeroVector;
	float FlamePause = 0.f;
	float HissPause = 0.f;
	bool bAims = false;
	FVector AimTarget = FVector::ZeroVector;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> ThingMesh;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> BottleMesh;
};
