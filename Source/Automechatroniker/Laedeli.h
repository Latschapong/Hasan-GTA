// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ListMenu.h"
#include "Laedeli.generated.h"

class ACameraActor;
class AHasanCharacter;
class AMate;
class AMissions;
class UBoxComponent;
class UPointLightComponent;
class UProceduralMeshComponent;

/**
 * The village shop. It is open day and night, one walks in through the door, and at the counter there is something to eat.
 * Whoever points a gun at the shopkeeper gets a bag with what is in the till. Some of them press a button below the counter, some have a shotgun there.
 * In the back room is a safe: turn the dial and listen, or blow it open, and part of the money burns.
 */
UCLASS()
class AUTOMECHATRONIKER_API ALaedeli : public AActor
{
	GENERATED_BODY()

public:
	ALaedeli();

	virtual void Tick(float DeltaSeconds) override;

	/** Needs a flat place of 11 x 12 m. Yaw: where the door looks */
	static ALaedeli* Put(UWorld* World, const FVector& Ground, float Yaw);

	/** Places in the shop: X out through the door, Y to the right, 0 = the middle on the ground */
	FVector ToWorld(const FVector& Local) const { return GetActorTransform().TransformPosition(Local); }
	FVector ToLocal(const FVector& Spot) const { return GetActorTransform().InverseTransformPosition(Spot); }

	/** Something explodes. Blows the safe open if it is near enough */
	void TakeBlast(const FVector& Location, float Power);

	enum class ERobbery : uint8
	{
		/** Nobody robs anybody */
		None,
		HandsUp,
		/** Puts the notes into the bag */
		Fills,
		/** The bag is on the counter */
		Ready,
		/** Has had enough, and has a shotgun */
		Fights,
		/** There is nothing left, and it stays closed for a while */
		Over
	};
	ERobbery GetRobbery() const { return Robbery; }
	bool IsSafeOpen() const { return bSafeOpen; }

protected:
	virtual void BeginPlay() override;

private:
	/** What the shopkeeper does if somebody points a gun at them */
	enum class ECourage : uint8
	{
		None,
		/** Presses the button as soon as nobody looks */
		Button,
		Shotgun
	};

	void AddWall(const FVector& Middle, const FVector& Half);
	/** Everything is new: another shopkeeper, a full till, a closed safe */
	void Reopen();
	void UpdateClerk(const AHasanCharacter& Hasan, float DeltaSeconds);
	void UpdateDoor(const AHasanCharacter& Hasan, float DeltaSeconds);
	void UpdateRobbery(AHasanCharacter& Hasan, float DeltaSeconds);
	void UpdateAlarm(const AHasanCharacter& Hasan, float DeltaSeconds);
	void SetRobbery(ERobbery NewRobbery);
	/** Is his gun on the shopkeeper right now? */
	bool IsAimedAt(const AHasanCharacter& Hasan) const;
	bool HasClerk() const;
	/** Scares them so much for a while (seconds) that everything goes faster */
	void Hurry(float Seconds, float Fear);
	void PressButton(const TCHAR* Text);
	void SayOne(TArrayView<const TCHAR* const> Lines);
	/** From the shopkeeper's side of the counter, or from the back room */
	bool IsBehindCounter(const FVector& Local) const;

	FString FindHint(const AHasanCharacter& Hasan) const;
	bool Use(AHasanCharacter& Hasan);

	// ---- Buying ----
	void OpenList(AHasanCharacter& Hasan);
	void DescribeList(const AHasanCharacter& Hasan);
	void Buy(AHasanCharacter& Hasan);

	// ---- The safe ----
	void BeginDial(AHasanCharacter& Hasan);
	void EndDial(bool bOpened);
	void UpdateDial(AHasanCharacter& Hasan, float DeltaSeconds);
	void DescribeDial();
	/** He tries the number that the dial shows now */
	void TryNumber(const AHasanCharacter& Hasan);
	void OpenSafe(float Burnt);
	int32 GetDialNumber() const;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Place;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Door;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> SafeDoor;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Dial;

	/** What is in the safe */
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Notes;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> BagOnCounter;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPointLightComponent> Lamp;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPointLightComponent> OfficeLamp;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPointLightComponent> SignLamp;

	UPROPERTY(Transient)
	TObjectPtr<UBoxComponent> DoorWall;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;

	TWeakObjectPtr<AMissions> Missions;
	TWeakObjectPtr<AMate> Clerk;
	ERobbery Robbery = ERobbery::None;
	float RobberyTime = 0.f;
	ECourage Courage = ECourage::None;
	/** How full the bag is, 0..1 */
	float Filled = 0.f;
	/** Seconds that they still work faster, and how much respect they have by now (0..1) */
	float HurryTime = 0.f;
	float FearNow = 0.f;
	float SinceAimed = 0.f;
	float ShotPause = 0.f;
	int32 LastAmmo = 0;
	int32 LastSlot = 0;
	float ClerkHealth = 100.f;
	float LinePause = 0.f;
	int32 Topic = 0;
	/** Seconds that Hasan has been where he does not belong */
	float TrespassTime = 0.f;
	int32 TillFrancs = 0;
	int32 TillMarked = 0;
	/** Seconds until the police know about it, below 0 = nobody has called them. And how long it rings */
	float CallTime = -1.f;
	float RingTime = 0.f;
	float RingPause = 0.f;
	/** Seconds until it opens again */
	float ClosedTime = 0.f;
	bool bGreeted = false;
	/** 0 closed, 1 open */
	float DoorOpen = 0.f;

	// ---- Buying ----
	FListMenu Menu;
	bool bListOpen = false;

	// ---- The safe ----
	bool bSafeOpen = false;
	float SafeSwing = 0.f;
	int32 SafeFrancs = 0;
	int32 SafeMarked = 0;
	static constexpr int32 NumCodes = 3;
	int32 Codes[NumCodes] = {};
	bool bDialing = false;
	int32 CodeStep = 0;
	/** 0..100, one round */
	double DialPlace = 0.0;
	double DialSpeed = 0.0;
	int32 LastNumber = 0;
	float DialShake = 0.f;
};
