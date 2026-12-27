// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HasanWeapons.generated.h"

class AController;
class AHasanCar;
class AHasanCharacter;
class UAudioComponent;
class UGunStrapComponent;
class UHasanBodyComponent;
class UProceduralMeshComponent;
class USoundWaveProcedural;
class USpotLightComponent;
enum class EGunPart : uint8;
enum class EGunSound : uint8;
struct FGunData;

/** What a bullet has hit. */
struct FBulletHit
{
	FVector Point = FVector::ZeroVector;
	FVector Normal = FVector(0.0, 0.0, 1.0);
	double Distance = 0.0;
	AActor* Actor = nullptr;
	/** The thing the hole goes into */
	USceneComponent* Target = nullptr;
	/** Colour section of that mesh, or -1 */
	int32 Section = -1;
	/** Triangle of a complex collision, or -1 */
	int32 Face = -1;
	bool bHit = false;
};

/** What something is made of, for the holes, the splinters and the sound */
enum class ESurfaceKind : uint8
{
	Stone,
	Metal,
	Wood,
	Glass,
	/** Earth, grass, gravel */
	Soil,
	Water
};

/** Knows what a part of the world is made of. Returns false if it does not know the thing. */
using FSurfaceFinder = TFunction<bool(const FBulletHit& Hit, ESurfaceKind& OutKind)>;

/** Where a weapon of his is. */
enum class EWeaponPlace : uint8
{
	/** Not his: Cousin Edi sells it, see AGunCounter */
	None,
	OnHasan,
	InTrunk
};

/** What other people see when they look at him. For pedestrians and police later. */
enum class EArmedLook : uint8
{
	/** Empty hands, or everything under the hoodie */
	Harmless,
	/** A pistol or something like that in his hand */
	WeaponInHand,
	/** Rifle, shotgun or rocket launcher: that cannot be hidden */
	LongGun
};

/**
 * Hasan's weapons: pistol, SMG, shotgun, assault rifle, grenades, flashbangs, sticky bombs and a rocket launcher, with spare ammunition that never runs out.
 * Small ones disappear under his hoodie. Of the long ones he carries at most two, and everybody can see them: one on his back, one in his hand.
 * The others stay in the trunk of his car.
 * This component decides what the gun does; how he holds it is up to UHasanBodyComponent.
 */
UCLASS()
class AUTOMECHATRONIKER_API UHasanWeaponsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHasanWeaponsComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- What the player wants ----
	void SetAiming(bool bNewAiming) { bAimWanted = bNewAiming; }
	void SetTrigger(bool bPressed);
	/** Out of the window of the car he drives: only what fits into one hand. bShoot: fires as long as it is held. */
	void SetCarAim(bool bAim, bool bShoot);
	/** 0 = empty hands, 1 pistol, 2 SMG, 3 shotgun, 4 assault rifle, 5 grenade, 6 flashbang, 7 sticky bomb, 8 rocket launcher, 9 pipe wrench, 10 wheel brace, 11 spray can */
	void Select(int32 NewSlot);
	void SelectNext(int32 Step);
	void Reload();
	/** The button for the sticky bombs. */
	void SetOffBombs();
	/** Both hands are needed: the gun goes away at once and comes back by itself. */
	void PutAwayFor(float Seconds) { AwayTime = FMath::Max(AwayTime, Seconds); }

	// ---- What the others want to know ----
	bool HasGun() const { return Slot > 0 && !bHidden; }
	bool IsReloading() const { return bReloading; }
	bool IsAiming() const { return bAimWanted && bFacing; }
	/** He drives and has a gun in his hand */
	bool IsShootingFromCar() const { return bFacing && Ride.IsValid(); }
	bool IsThrowing() const { return ThrowTime >= 0.f; }
	/** Does he look where the camera looks, or where he walks? */
	bool IsFacingAim() const { return bFacing; }
	/** 0 = normal camera, 1 = close over the shoulder */
	float GetCameraZoom() const;
	/** The mouse gets slower while he aims. */
	float GetLookSpeed() const;
	float GetAimFieldOfView() const;
	float GetRaised() const { return Raised; }
	/** Half the opening angle of the shots right now (degrees) */
	float GetSpread() const;
	/** What he has in his hands right now, 0 = nothing */
	int32 GetHeldSlot() const { return HasGun() ? Slot : 0; }
	int32 GetAmmo() const { return Ammo[Slot]; }

	// ---- What he carries ----
	static constexpr int32 MaxLongGuns = 2;
	EWeaponPlace GetPlace(int32 OfSlot) const { return Places[OfSlot]; }
	/** Can he have it in his hands right now? Empty hands always work. */
	bool IsCarried(int32 OfSlot) const { return OfSlot == 0 || Places[OfSlot] == EWeaponPlace::OnHasan; }
	int32 CountLongGuns() const;
	/** Between his body and the trunk. False if he already carries two long guns; then he says so. */
	bool MoveTo(int32 OfSlot, EWeaponPlace NewPlace);
	/** As it was when the game was saved: for every slot, is it in the trunk, and how much is in the magazine */
	void Restore(const TArray<bool>& InTrunk, const TArray<int32>& NewAmmo);
	/** Puts what is in the trunk into the trunk of his car, so that you see it. */
	void ShowTrunk() const;
	EArmedLook GetArmedLook() const;
	static bool IsLong(int32 OfSlot);
	static const TCHAR* GetName(int32 OfSlot);
	int32 GetAmmoOf(int32 OfSlot) const { return Ammo[OfSlot]; }
	/** With what is fixed to it */
	int32 GetMagazineOf(int32 OfSlot) const;
	static bool HasMagazineOf(int32 OfSlot);

	// ---- What is his ----
	/** He starts with a pistol and two tools */
	bool IsOwned(int32 OfSlot) const { return OfSlot > 0 && Places[OfSlot] != EWeaponPlace::None; }
	/** Bought or found: into his hoodie, or into the trunk if he has enough on his shoulders */
	void Give(int32 NewSlot);
	/** Everything there is, for whoever only wants to play around */
	void OwnAll();
	/** For a while he has only this one with him, and nobody asks whose it is. The rest comes back with EndLending */
	void Lend(int32 OnlySlot);
	void EndLending();
	bool OwnsPart(int32 OfSlot, EGunPart Part) const;
	/** Is it on the gun? */
	bool HasPart(int32 OfSlot, EGunPart Part) const;
	/** All parts on this gun, see UGunPartsComponent::GetBit */
	int32 GetParts(int32 OfSlot) const { return FittedParts[OfSlot]; }
	/** Now it is his, and on the gun */
	void GivePart(int32 OfSlot, EGunPart Part);
	void FitPart(int32 OfSlot, EGunPart Part, bool bOn);

	// ---- The weapon wheel ----
	void OpenWheel();
	/** Takes what the wheel points at. A short tap without pointing: the last gun, or empty hands. */
	void CloseWheel(bool bTake);
	bool IsWheelOpen() const { return bWheelOpen; }
	/** Right: + = right, Up: + = up. A stick points by itself, a mouse adds up. */
	void PointWheel(const FVector2D& RightUp, bool bMouse);
	int32 GetWheelSlot() const { return WheelSlot; }
	/** Seconds since it opened, in real time */
	float GetWheelTime() const { return WheelTime; }
	/** The slots around the wheel, clockwise, starting at the bottom */
	static int32 GetWheelOrder(int32 Index);

	/** A short line on the screen. */
	void Say(const TCHAR* Text) { Notice = Text; NoticeTime = 3.f; }
	void EndNotice() { NoticeTime = 0.f; }
	const FString& GetNotice() const { return Notice; }
	float GetNoticeTime() const { return NoticeTime; }
	int32 GetMagazine() const;
	const TCHAR* GetGunName() const;

	/** Things you throw have no magazine */
	bool HasMagazine() const;
	bool IsSticky() const;
	/** The point in the middle of the screen */
	FBulletHit FindAim(FVector& OutEye, FVector& OutWay) const;
	/** Empty hands or a tool: then UHasanMeleeComponent is in charge. */
	bool IsUnarmed() const { return WantedSlot == 0 || IsTool(WantedSlot); }
	bool IsHoldingTool() const { return HasGun() && IsTool(Slot); }
	/** Something that shoots or explodes */
	bool HasFirearm() const { return HasGun() && !IsTool(Slot) && Slot != SpraySlot; }
	static bool IsTool(int32 OfSlot);

	/** The spray can is no gun, but he aims with it */
	static constexpr int32 SpraySlot = 11;
	bool IsHoldingSpray() const { return HasGun() && Slot == SpraySlot; }
	/** What is in it: a colour, or a lighter in front of it. See ASprayCloud */
	int32 GetSprayInk() const { return SprayInk; }

	static constexpr int32 NumSlots = 12;

	/** First thing on the way from Start to End, exactly as it looks: cars and the street by their triangles. Ignored: may be null. */
	static FBulletHit Trace(UWorld* World, const FVector& Start, const FVector& End, const AActor* Ignored);

	/** For maps: tells what their ground and houses are made of. It is kept until the next one: hold actors only weakly. */
	static void SetSurfaceFinder(const FSurfaceFinder& Finder);
	static ESurfaceKind FindSurface(const FBulletHit& Hit);

	/** A sound somewhere in the world, quieter when it is far from Hasan. */
	static void PlayAt(UWorld* World, EGunSound Sound, const FVector& Location, float Volume = 1.f);

protected:
	virtual void BeginPlay() override;

private:
	void ShowGun(int32 NewSlot);
	/** Silencers and so on, on everything that you can see */
	void ShowParts();
	void UpdateTorch();
	void KeepInSaves();
	/** Pistols and small machine guns */
	static bool FitsIntoCar(int32 OfSlot);
	AController* FindPlayer() const;
	/** The bullet has to get out first */
	void OpenWindow(const FVector& Way);

	/** The long guns that he does not use: one on his back, never two, and the other one in his left hand */
	void UpdateSpareGuns(float DeltaTime);
	void UpdateHands(float DeltaTime, bool bHandsFree);
	void UpdateReload(float DeltaTime);
	void UpdateRecoil(float DeltaTime);
	void MoveParts();
	void Fire();
	void FireBullet(const FVector& Muzzle, const FVector& Way, float Range, bool bTracer);
	void Throw();
	void FireRocket(const FVector& Muzzle, const FVector& Way);
	void Spray(const FVector& Nozzle, const FVector& Way);
	void ShowInk();
	/** Marks, sparks, dust, broken windows. Returns true if the bullet flies on (glass). */
	bool React(const FBulletHit& Hit, const FVector& Way);
	/** bMuffled: with a silencer */
	void Play(EGunSound Sound, float Volume = 1.f, bool bMuffled = false);
	void PrepareVoices();

	UPROPERTY(Transient)
	TObjectPtr<AHasanCharacter> Hasan;

	UPROPERTY(Transient)
	TObjectPtr<UHasanBodyComponent> Body;

	/** The gun, its slide and its magazine */
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> GunMesh;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> SlideMesh;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> MagazineMesh;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAudioComponent>> Voices;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundWaveProcedural>> Waves;

	/** A long gun that he only carries */
	struct FSpareGun
	{
		int32 Slot = 0;
		/** 0 = on his back, 1 = in his left hand */
		float InHand = 0.f;
		/** The left hand is needed for something else: 1 = the gun hangs beside him for a moment */
		float Beside = 0.f;
		/** From its middle to the side that lies on his back, and where the strap is fixed to it (its own space, cm) */
		double Depth = 3.0;
		/** The same without a drum */
		double Side = 3.0;
		FVector StrapTop = FVector::ZeroVector;
		FVector StrapBottom = FVector::ZeroVector;
	};
	FSpareGun Spares[MaxLongGuns];

	UPROPERTY(Transient)
	TArray<TObjectPtr<UProceduralMeshComponent>> SpareMeshes;

	/** Of the gun on his back */
	UPROPERTY(Transient)
	TObjectPtr<UGunStrapComponent> Strap;

	/** The torch below the barrel */
	UPROPERTY(Transient)
	TObjectPtr<USpotLightComponent> Torch;

	EWeaponPlace Places[NumSlots] = {};
	/** For every gun: which parts he has, and which of them are on it. See UGunPartsComponent::GetBit */
	int32 OwnedParts[NumSlots] = {};
	int32 FittedParts[NumSlots] = {};
	bool bOwnsAll = false;
	/** The long gun he used last goes into his left hand */
	int32 LastLongGun = 0;
	int32 LastUsed = 1;
	/** What was where before somebody has lent him one, or empty */
	TArray<EWeaponPlace> PlacesBefore;
	int32 LentSlot = 0;
	int32 AmmoBefore = 0;

	/** The car he drives, or null */
	TWeakObjectPtr<AHasanCar> Ride;
	bool bWheelOpen = false;
	bool bWheelPointed = false;
	int32 WheelSlot = 0;
	float WheelTime = 0.f;
	FVector2D WheelWay = FVector2D(0.0, 0.0);
	FString Notice;
	float NoticeTime = 0.f;

	int32 Slot = 0;
	int32 WantedSlot = 0;
	int32 LastGun = 1;
	int32 Ammo[NumSlots] = {};
	int32 SprayInk = 0;
	bool bHidden = true;
	bool bAimWanted = false;
	bool bTriggerHeld = false;
	bool bShotWanted = false;
	bool bFacing = false;
	bool bReloading = false;
	bool bMagazineSwapped = false;
	bool bPumped = true;
	float AwayTime = 0.f;
	/** 0 = in the hand, 1 = at the belt */
	float Draw = 1.f;
	float Raised = 0.f;
	/** He keeps the gun up for a moment after a shot */
	float KeepRaised = 0.f;
	float Cooldown = 0.f;
	float SinceShot = 10.f;
	float ReloadTime = 0.f;
	float ReloadPose = 0.f;
	/** Seconds since he started to throw, negative = he does not */
	float ThrowTime = -1.f;
	bool bThrown = false;
	/** Shooting fast makes it less precise (degrees) */
	float Bloom = 0.f;
	float KickBack = 0.f;
	float KickUp = 0.f;
	/** The camera still has to go up, and come down again (degrees) */
	float RecoilUp = 0.f;
	float RecoilSide = 0.f;
	float RecoilReturn = 0.f;
	double AimDistance = 2000.0;
	/** What the bullets of this shot have hit: heard once, not nine times */
	bool bHeardGround = false;
	bool bHeardMetal = false;
	bool bHeardGlass = false;
	int32 NextVoice = 0;
	int32 SoundVersion = 0;
};
