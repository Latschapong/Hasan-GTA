// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HasanWeapons.generated.h"

class AHasanCharacter;
class UAudioComponent;
class UHasanBodyComponent;
class UProceduralMeshComponent;
class USoundWaveProcedural;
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
	bool bHit = false;
};

/**
 * Hasan's weapons: pistol, SMG, shotgun, assault rifle, grenades, flashbangs, sticky bombs and a rocket launcher. He carries all of them, with spare ammunition that never runs out.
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
	/** 0 = empty hands, 1 pistol, 2 SMG, 3 shotgun, 4 assault rifle, 5 grenade, 6 flashbang, 7 sticky bomb, 8 rocket launcher */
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
	int32 GetAmmo() const { return Ammo[Slot]; }
	int32 GetMagazine() const;
	const TCHAR* GetGunName() const;

	/** Things you throw have no magazine */
	bool HasMagazine() const;
	bool IsSticky() const;

	static constexpr int32 NumSlots = 9;

	/** First thing on the way from Start to End, exactly as it looks: cars and the street by their triangles. Ignored: may be null. */
	static FBulletHit Trace(UWorld* World, const FVector& Start, const FVector& End, const AActor* Ignored);

	/** A sound somewhere in the world, quieter when it is far from Hasan. */
	static void PlayAt(UWorld* World, EGunSound Sound, const FVector& Location, float Volume = 1.f);

protected:
	virtual void BeginPlay() override;

private:
	void ShowGun(int32 NewSlot);
	void UpdateHands(float DeltaTime, bool bHandsFree);
	void UpdateReload(float DeltaTime);
	void UpdateRecoil(float DeltaTime);
	void MoveParts();
	void Fire();
	void FireBullet(const FVector& Muzzle, const FVector& Way, float Range, bool bTracer);
	void Throw();
	void FireRocket(const FVector& Muzzle, const FVector& Way);
	/** Marks, sparks, dust, broken windows. Returns true if the bullet flies on (glass). */
	bool React(const FBulletHit& Hit, const FVector& Way);
	/** The point in the middle of the screen */
	FBulletHit FindAim(FVector& OutEye, FVector& OutWay) const;
	void Play(EGunSound Sound, float Volume = 1.f);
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

	int32 Slot = 0;
	int32 WantedSlot = 0;
	int32 LastGun = 1;
	int32 Ammo[NumSlots] = {};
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
	bool bHeardMetal = false;
	bool bHeardGlass = false;
	int32 NextVoice = 0;
	int32 SoundVersion = 0;
};
