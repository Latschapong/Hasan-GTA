// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PersonActing.h"
#include "HasanMelee.generated.h"

class ACitizen;
class AHasanCar;
class AHasanCharacter;
class AThrowable;
struct FPersonHit;

/**
 * Everything Hasan does with his hands: punches, his belly, dodging and hitting back, the wrench, breaking a neck from behind,
 * holding somebody in front of himself, and throwing what lies around.
 */
UCLASS()
class AUTOMECHATRONIKER_API UHasanMeleeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHasanMeleeComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- What the player wants ----
	/** The attack button. A tap is a quick blow, holding it a heavy one. */
	void Press();
	void Release();
	/** Fists up, eyes on the nearest one. */
	void SetGuard(bool bNewGuard) { bGuardWanted = bNewGuard; }
	/** Jump button with the fists up: to the side the stick points to. False if he can not right now. */
	bool Dodge();
	/** Interact button: grabs, lets go or picks up. False if there is nothing for his hands to do. */
	bool UseHands();

	// ---- What the others want to know ----
	/** Hands empty, or something in them that is no gun */
	bool IsInCharge() const;
	bool IsGuarding() const { return bGuard; }
	bool IsStriking() const { return bStriking; }
	/** Fights, holds or throws: the left hand has no time for a second gun */
	bool NeedsBothHands() const { return bGuard || bStriking || bThrowing || IsHolding() || HasThing() || IsCarrying() || DodgeTime >= 0.f; }
	/** Does he keep looking at somebody (or ahead), whichever way he walks? */
	bool IsFacing() const { return bGuard || bStriking || IsHolding() || DodgeTime >= 0.f; }
	float GetFacingYaw() const { return FacingYaw; }
	/** A blow goes past him right now */
	bool IsDodging() const { return DodgeTime >= 0.02f && DodgeTime < 0.42f; }
	/** 1, or less while he moves slowly (cm/s) */
	float GetSpeedLimit() const;
	bool IsHolding() const { return Hostage.IsValid(); }
	bool HasThing() const { return Thing.IsValid(); }
	/** A dead body over his shoulder */
	bool IsCarrying() const { return Load.IsValid(); }
	/** Lets the body fall, or puts it into the trunk of his car if he stands there. */
	void PutDown();
	/** What the interact button would do, for the screen; null = nothing */
	const TCHAR* GetHint() const { return Hint; }

	/** Something hits him. Returns how much of it gets through, 0 = past him. */
	float Defend(const FPersonHit& Hit);
	/** He falls, gets into a car and so on: lets go of everything. */
	void Interrupt();

protected:
	virtual void BeginPlay() override;

private:
	void Strike(bool bHeavy);
	void Land();
	void LandOn(ACitizen& Somebody);
	void LandOnThings();
	void StartTakedown(ACitizen& Somebody);
	void UpdateHostage(float DeltaTime);
	void ThrowThing();
	void LetGoOfThing();
	ACitizen* FindTarget(double Distance, double Cosine) const;
	/** Behind somebody who does not see him, close enough to grab */
	ACitizen* FindVictim() const;
	FVector GetWantedWay() const;
	void UpdateHint();
	ACitizen* FindBody() const;
	void UpdateLoad(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<AHasanCharacter> Hasan;

	TWeakObjectPtr<ACitizen> Target;
	TWeakObjectPtr<ACitizen> Hostage;
	/** Pulls them in from where they stood */
	void Seize(ACitizen& Somebody);
	FVector HostageFrom = FVector::ZeroVector;
	float HostageYaw = 0.f;
	float HoldTime = 0.f;
	TWeakObjectPtr<ACitizen> WantedLoad;
	TWeakObjectPtr<ACitizen> Load;
	/** Goes into this trunk right now */
	TWeakObjectPtr<AHasanCar> LoadInto;
	float LoadTime = 0.f;
	FVector LoadFrom = FVector::ZeroVector;
	float StainPause = 0.f;
	float WitnessPause = 0.f;
	TWeakObjectPtr<AThrowable> Thing;
	TWeakObjectPtr<AThrowable> WantedThing;

	bool bGuardWanted = false;
	bool bGuard = false;
	float FacingYaw = 0.f;

	/** Seconds the button is held, negative = it is not */
	float Charge = -1.f;
	bool bStriking = false;
	bool bLanded = false;
	bool bHeavyBlow = false;
	bool bCounterBlow = false;
	bool bTakedown = false;
	bool bThrowing = false;
	/** Pressed during a blow: the next one follows at once. 0 = no, 1 = quick, 2 = heavy */
	int32 NextBlow = 0;
	int32 Combo = 0;
	float SinceBlow = 10.f;
	float DodgeTime = -1.f;
	FVector DodgeWay = FVector::ZeroVector;
	/** A dodge at the right moment: seconds left to hit back twice as hard */
	float CounterTime = 0.f;
	float HintPause = 0.f;
	const TCHAR* Hint = nullptr;
};
