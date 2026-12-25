// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "CitizenBodyComponent.h"
#include "GameFramework/Character.h"
#include "Gore.h"
#include "PersonHit.h"
#include "StreetPeople.h"
#include "Citizen.generated.h"

enum class EPersonAct : uint8;
class AHasanCar;
class AHasanCharacter;
class AThrowable;
class UProceduralMeshComponent;

/** What somebody is like. The same punch makes one run and the other one hit back. */
enum class ETemper : uint8
{
	Scared,
	/** Stops and stares, runs when it comes too close */
	Nosy,
	/** Steps in and hits back */
	Brave,
	/** Looks for trouble */
	Aggressive
};

enum class ECitizenState : uint8
{
	Stroll,
	/** Stands around for a moment */
	Pause,
	/** Looks at something that is going on */
	Stare,
	/** Somebody follows: looks back, walks faster */
	Wary,
	/** Stands in front of him and tells him what he thinks */
	Confront,
	HandsUp,
	Flee,
	/** Has the police on the phone */
	Call,
	Cower,
	Fight,
	Shoot,
	/** Lies on the ground: thrown there, and gets up again */
	Fallen,
	GetUp,
	/** Too badly hurt to stand: crawls, begs, bleeds */
	Wounded,
	/** Hasan holds them in front of himself */
	Held,
	Dead
};

/**
 * Somebody on the street. Has a temper, a way to go, and a body that can be hurt.
 * Walks by itself, without navigation data: along the pavements that AStreetPeople knows, and around what is in the way.
 */
UCLASS()
class AUTOMECHATRONIKER_API ACitizen : public ACharacter
{
	GENERATED_BODY()

public:
	ACitizen();

	virtual void Tick(float DeltaSeconds) override;

	/** Looks after the streets, not a passer-by */
	virtual bool IsOfficer() const { return false; }
	/** Belongs to the story: does not phone the police and does not go away by itself */
	virtual bool IsFriend() const { return false; }
	/** Makes no noise and no light goes on: sneaks */
	virtual bool IsQuiet() const { return false; }

	/** Who this is. Called once, right after the spawn. */
	void Setup(AStreetPeople* InPeople, int32 Kind, int32 Look, ETemper InTemper, int32 GunSlot, const FWalkway& InWay, int32 InPoint, int32 InStep);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Look")
	TObjectPtr<UCitizenBodyComponent> Body;

	// ---- What happens to them ----
	/** Returns true if there is still somebody to hit behind this one: a rifle bullet goes through. */
	bool TakeHit(const FPersonHit& Hit);
	void TakeBlast(const FVector& Location, float Power, double Radius);
	/** Something throws them into the air. Who already lies there or flies gets faster by this. */
	void Toss(const FVector& Velocity);
	/** Somebody points a gun at them. Called all the time while it lasts. */
	virtual void Threaten(AActor* By);
	/** Dead, and lies there: somebody can shoulder the body. See FPersonRagdoll::Hold. */
	bool CanBeCarried() const { return IsDead() && Body->IsLimp() && !Body->GetRagdoll().IsHeld() && Body->GetRagdoll().GetSpeed() < 80.0; }
	/** In flames, called all the time while it lasts: runs around in panic, and gets black. By: who lit the fire */
	void BurnOn(float DeltaSeconds, AActor* By);
	/** Paint in the eyes: called all the time while it lasts. Sees nothing for a while, coughs, and stumbles around */
	void SprayFace(const FLinearColor& Color, AActor* By);
	bool IsBlinded() const { return BlindTime > 0.f; }
	virtual void Hear(EStreetNoise Noise, const FVector& Place, AActor* By);
	/** Somebody honks at them. CarWay: where the car points. */
	void HearHorn(const FVector& Place, const FVector& CarWay);
	/** Gets away from Hasan and calls the police. False if they cannot do that now. */
	bool StartCall(const FVector& About);
	/** Goes for him, with a gun if there is one */
	void Attack(AActor* Whom);
	/** Knows this house: where to go next to get from one place to another. Without one they walk straight ahead */
	void SetGuide(TFunction<FVector(const FVector& From, const FVector& To)>&& NewGuide) { Guide = MoveTemp(NewGuide); }
	bool IsCalling() const { return State == ECitizenState::Call; }
	/** 0..1, stays at 0 until the number is dialled */
	float GetCallPart() const;
	/** Stops and holds the phone up to film Hasan, for so many seconds or until something happens. False if they cannot do that now. */
	bool Film(float Seconds);
	bool IsFilming() const { return bFilming && State == ECitizenState::Stare; }
	/** Has said everything. Only true once. */
	bool TakeCallDone();
	/** An alarm goes on and on */
	void Complain();
	/** A bullet just missed. */
	virtual void FeelBullet(const FVector& From, AActor* By);
	/** Knocks them over without much harm. */
	void Knock(const FVector& Velocity);
	/** From behind, before they notice: without a sound */
	void TakeDown(AActor* By);

	/** Hasan grabs them from behind. False if that does not work. */
	bool Grab(AHasanCharacter* By);
	/** He holds them here now. */
	void CarryTo(const FVector& Location, float Yaw, const FVector& Velocity);
	/** He lets go, or pushes them away. */
	void Release(const FVector& Velocity);
	/** Sits in a car now, at this place measured from its middle, and stays there until somebody pulls. */
	void SitIn(AActor* Car, const FVector& Place);
	/** Somebody drags them out of the seat. All measured from the middle of the car. */
	void DragOut(const FVector& Place, float Yaw, bool bOnFeet);
	/** Lets go of them: they land on the road. */
	void ThrowOut(const FVector& Velocity, AActor* By);
	/** Somebody ruined their day: walks up to him, scolds, and then it depends on the temper. Text: what they say first */
	void GetAngryAt(AActor* By, const TCHAR* Text = nullptr);
	/** 0..1: at 1 they have wriggled free */
	float GetStruggle() const { return Struggle; }

	// ---- What the others want to know ----
	ECitizenState GetState() const { return State; }
	ETemper GetTemper() const { return Temper; }
	float GetBleeding() const { return Bleeding; }
	bool IsDead() const { return State == ECitizenState::Dead; }
	/** On the feet, or at least not lying on the ground */
	bool IsCalm() const { return State <= ECitizenState::Stare; }
	bool IsUpright() const { return State < ECitizenState::Fallen || State == ECitizenState::Held; }
	bool IsFighting() const { return State == ECitizenState::Fight || State == ECitizenState::Shoot; }
	bool HasGunInHand() const { return bGunOut; }
	/** Has not noticed him: then he can sneak up. */
	bool IsUnaware() const { return State == ECitizenState::Stroll || State == ECitizenState::Pause; }
	float GetHealth() const { return Health; }
	bool Sees(const FVector& Place) const { return CanSee(Place); }
	/** Where the middle of the body is, also when it lies somewhere */
	FVector GetMiddle() const;
	const TCHAR* GetLine() const { return Line; }
	float GetLineTime() const { return LineTime; }
	void Say(const TCHAR* Text, float Seconds = 2.6f);
	/** Stands around at this place for so long, unless something happens. */
	void WaitHere(float Seconds);
	/** The same, but has something to do there and looks at it: somebody to talk to, the keys of a cash machine */
	void Occupy(const FVector& What, EPersonAct Act, float Seconds);
	bool IsOccupied() const { return bOccupied && State == ECitizenState::Pause; }
	/** Turns to this place, if they stand around */
	void LookBehind(const FVector& Place);
	/** Has so many francs with them, and drops them as soon as somebody points a gun at them or hits them. From: whose money it is */
	void SetPurse(int32 Francs, ACitizen* From);
	/** All of it is gone. Returns how much it was */
	int32 TakePurse();
	/** The player should not lose sight of this one */
	virtual bool IsMarked() const { return false; }

protected:
	/** For those who follow orders: called before anything else. True = that was all for now. */
	virtual bool Act(float DeltaSeconds) { return false; }
	void Enter(ECitizenState NewState);
	virtual void SeeHasan(float DeltaSeconds);
	void Call(float DeltaSeconds);
	/** Somebody has a phone, and here it is */
	void ShowPhone();
	/** The gun goes back to where it came from. */
	void PutGunAway();
	void Stroll(float DeltaSeconds);
	void Flee(float DeltaSeconds);
	void Fight(float DeltaSeconds);
	/** Picks something up and throws it. True as long as they are busy with that. */
	bool FightWithStones(const FVector& ToHim, float DeltaSeconds);
	void DropStone();
	void Shoot(float DeltaSeconds);
	void UpdateFallen(float DeltaSeconds);
	void UpdateWounded(float DeltaSeconds);
	void UpdateDead(float DeltaSeconds);
	void UpdateBlood(float DeltaSeconds);
	void UpdateCars(float DeltaSeconds);
	void UpdateGun(float DeltaSeconds);
	void MakeGun();
	/** Slung over the back for everybody to see, while it is not in the hands */
	bool HasSlungGun() const;
	void Walk(float DeltaSeconds);
	void StumbleBlind(float DeltaSeconds);

	virtual void FleeFrom(const FVector& Place, float Seconds);
	void Confront(float DeltaSeconds);
	/** Someone has hurt them, and they are still standing. */
	virtual void React(AActor* By, bool bWithGun);
	void Collapse(const FVector& Velocity);
	void StandUp();
	void Die(AActor* By);
	void LoseGun();
	void DropPurse();
	void LosePart(PersonParts::EPart Part, const FVector& Way, float Strength);
	void FireGun(const FVector& Target);
	void FirePellet(const FVector& Muzzle, const FVector& Target);
	/** Where the next shot should go. Him: the middle of Hasan */
	virtual FVector FindShotTarget(const FVector& Him) { return Him; }
	void PullOutGun();
	/** The next piece of the way: true if the end is reached. */
	void NextPoint();
	/** The best way around what is in front of them. Away: where they want to go. */
	FVector FindFreeWay(const FVector& Wanted, double Distance) const;
	/** 0..1: how far they could walk this way */
	double GetFreePart(const FVector& Way, double Distance) const;
	bool CanSee(const FVector& Place) const;
	/** The way to him, through doors if they know them */
	FVector FindWayTo(const FVector& Him) const;
	double GetWalkingPace() const;
	AHasanCharacter* GetHasan() const;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> GunMesh;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> PhoneMesh;

	TWeakObjectPtr<AStreetPeople> People;
	TWeakObjectPtr<AActor> Enemy;
	TWeakObjectPtr<AHasanCharacter> Holder;

	ETemper Temper = ETemper::Scared;
	ECitizenState State = ECitizenState::Stroll;
	float StateTime = 0.f;
	float Size = 1.f;
	float Toughness = 1.f;
	float Health = 100.f;
	float SinceHurt = 100.f;

	// ---- Where to ----
	FWalkway Path;
	int32 WayPoint = 0;
	int32 WayStep = 1;
	double WaySide = 0.0;
	FVector WantedWay = FVector::ZeroVector;
	float WantedSpeed = 0.f;
	FVector FreeWay = FVector::ZeroVector;
	float FreeWayPause = 0.f;
	/** Turns to this place instead of the way they walk */
	bool bFacing = false;
	FVector FacePlace = FVector::ZeroVector;
	float Stuck = 0.f;
	float NextPause = 20.f;

	// ---- What bothers them ----
	FVector Danger = FVector::ZeroVector;
	float DangerTime = 0.f;
	float CallTime = 0.f;
	bool bCallDone = false;
	bool bFilming = false;
	float FollowTime = 0.f;
	int32 FollowStep = 0;
	/** Seconds since somebody aimed at them, and how long that lasted */
	float SinceAimed = 100.f;
	float AimedTime = 0.f;
	float NervePause = 0.f;
	bool bSawGun = false;
	/** Has already seen the one on his back */
	bool bSawStrap = false;
	float Patience = 3.f;
	/** Comes after him to tell him off */
	bool bComesCloser = false;
	/** In a car seat, or on the way out of it */
	bool bInSeat = false;

	// ---- Fighting ----
	float AttackPause = 1.f;
	bool bStriking = false;
	bool bStruck = false;
	bool bHeavyStrike = false;
	/** Something from the street in their hand, meant for Hasan's head */
	TWeakObjectPtr<AThrowable> Stone;
	float CircleSide = 1.f;
	float SinceSeen = 0.f;
	int32 GunSlot = 0;
	int32 ShotsLeft = 0;
	bool bGunOut = false;
	float GunRaised = 0.f;
	bool bLastShotDone = false;
	float Struggle = 0.f;

	// ---- Hurt ----
	bool bLegHurt = false;
	bool bArmHurt = false;
	bool bGutHurt = false;
	/** Loses this much health per second */
	float Bleeding = 0.f;
	float DripPause = 0.f;
	/** Seconds that a cut artery still squirts */
	float SquirtTime = 0.f;
	float RestTime = 0.f;
	float WoundedTime = 0.f;
	bool bPoolMade = false;
	bool bOnBack = false;
	float CarPause = 0.f;
	int32 LastStep = 0;
	FBloodyFoot Feet[2];
	FVector LastSmear = FVector::ZeroVector;
	FVector LastWound = FVector::ZeroVector;

	TFunction<FVector(const FVector& From, const FVector& To)> Guide;
	bool bOccupied = false;
	FVector OccupiedWith = FVector::ZeroVector;
	int32 Purse = 0;
	TWeakObjectPtr<ACitizen> PurseOwner;

	const TCHAR* Line = nullptr;
	float LineTime = 0.f;
	/** Seconds in flames so far */
	float Burnt = 0.f;
	float PanicTurn = 0.f;
	/** Seconds until the eyes work again */
	float BlindTime = 0.f;
	float CoughPause = 0.f;
	float ScreamPause = 0.f;
};
