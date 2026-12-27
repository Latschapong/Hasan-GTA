// Grand Theft Automechatroniker

#include "HasanWeapons.h"
#include "ArmyTank.h"
#include "Helicopter.h"
#include "AutoModel.h"
#include "AutoPlayerSettings.h"
#include "AutoSave.h"
#include "BulletMarks.h"
#include "CarDamage.h"
#include "Citizen.h"
#include "CrashEffects.h"
#include "Crate.h"
#include "PetrolStation.h"
#include "SpeedCamera.h"
#include "DemoStreet.h"
#include "Explosive.h"
#include "GunParts.h"
#include "GunSounds.h"
#include "GunStrap.h"
#include "HasanBodyComponent.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanCover.h"
#include "HasanMelee.h"
#include "HasanSkills.h"
#include "Map/Cow.h"
#include "SprayCloud.h"
#include "StreetFire.h"

#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundWaveProcedural.h"

enum class EGunKind : uint8
{
	Bullets,
	Rocket,
	Thrown,
	/** A tool: see UHasanMeleeComponent */
	Melee,
	/** A cloud: see ASprayCloud */
	Spray
};

/** Everything that makes the guns different. The points are in the gun's own space: +X = barrel, 0 = the hand on the grip (cm). */
struct FGunData
{
	const TCHAR* Name;
	EGunSound Sound;
	int32 Magazine;
	/** Seconds between two shots */
	float Interval;
	bool bAutomatic;
	int32 Pellets;
	/** Half the opening angle (degrees): the first shot, and what every shot adds */
	float Spread;
	float Bloom;
	/** How far the camera is thrown up with every shot (degrees) */
	float Recoil;
	/** How far the gun jumps back in his hands (cm) */
	float Kick;
	/** Whole magazine, or one shell */
	float ReloadTime;
	bool bShells;
	float Range;
	/** Push on what it hits (kg cm/s) and damage to glass, per bullet */
	float Push;
	float Power;
	float SlideTravel;
	float AimFieldOfView;
	FVector Muzzle;
	/** Where the empty cases fly out */
	FVector Ejection;
	FGunHold Hold;
	EGunKind Kind = EGunKind::Bullets;
	EExplosiveKind Bomb = EExplosiveKind::Grenade;
};

namespace
{
	const FGunHold ThrownHold = { false, false, true, false, 0.f, FVector::ZeroVector, FVector::ZeroVector };

	const FGunHold ToolHold = { false, true, false, false, 0.f, FVector::ZeroVector, FVector::ZeroVector };

	const FGunData Guns[] = {
		{ TEXT("Dorfpolizist 9"), EGunSound::Pistol, 15, 0.15f, false, 1, 0.35f, 0.55f, 1.0f, 2.6f, 1.6f, false, 9000.f, 2600.f, 0.36f, 3.4f, 58.f,
			FVector(15.6, 0.0, 6.1), FVector(3.9, 1.8, 6.8), { false, true, false, false, 0.f, FVector(1.0, -3.2, -1.5), FVector(-2.0, -1.0, -8.0) } },
		{ TEXT("Feierabend MP"), EGunSound::Smg, 32, 0.072f, true, 1, 0.8f, 0.28f, 0.27f, 1.5f, 1.9f, false, 9000.f, 2200.f, 0.3f, 4.f, 58.f,
			FVector(31.8, 0.0, 6.4), FVector(4.0, 2.4, 7.2), { false, true, false, false, 0.f, FVector(18.4, -1.2, -2.2), FVector(11.0, 0.0, -9.0) } },
		{ TEXT("Alpsegen 12"), EGunSound::Shotgun, 7, 0.95f, false, 9, 2.5f, 0.f, 3.0f, 5.5f, 0.62f, true, 5000.f, 1300.f, 0.16f, 9.f, 58.f,
			FVector(62.3, 0.0, 6.9), FVector(8.0, 2.6, 6.2), { true, false, false, false, 32.f, FVector(24.0, 0.0, 1.6), FVector(8.0, 0.0, 1.0) } },
		{ TEXT("Zeughaus 5.6"), EGunSound::Rifle, 30, 0.1f, true, 1, 0.25f, 0.22f, 0.42f, 2.1f, 2.2f, false, 20000.f, 4200.f, 0.45f, 5.f, 48.f,
			FVector(53.2, 0.0, 6.6), FVector(3.6, 2.4, 7.2), { true, false, false, false, 28.f, FVector(22.0, 0.0, 3.4), FVector(11.4, 0.0, -9.0) } },
		{ TEXT("Knallfrosch"), EGunSound::Throw, 1, 0.5f, false, 1, 0.4f, 0.f, 0.f, 0.f, 1.f, false, 4000.f, 0.f, 0.f, 0.f, 62.f,
			FVector::ZeroVector, FVector::ZeroVector, ThrownHold, EGunKind::Thrown, EExplosiveKind::Grenade },
		{ TEXT("Blitzbirne"), EGunSound::Throw, 1, 0.5f, false, 1, 0.4f, 0.f, 0.f, 0.f, 1.f, false, 4000.f, 0.f, 0.f, 0.f, 62.f,
			FVector::ZeroVector, FVector::ZeroVector, ThrownHold, EGunKind::Thrown, EExplosiveKind::Flashbang },
		{ TEXT("Klebebombe"), EGunSound::Throw, 1, 0.5f, false, 1, 0.4f, 0.f, 0.f, 0.f, 1.f, false, 4000.f, 0.f, 0.f, 0.f, 62.f,
			FVector::ZeroVector, FVector::ZeroVector, ThrownHold, EGunKind::Thrown, EExplosiveKind::Sticky },
		{ TEXT("Ofenrohr RPG"), EGunSound::Rocket, 1, 0.8f, false, 1, 0.3f, 0.f, 2.2f, 5.f, 2.6f, false, 20000.f, 0.f, 0.f, 0.f, 55.f,
			FVector(42.0, 0.0, 10.0), FVector::ZeroVector, { true, false, false, true, 28.f, FVector(19.4, 0.0, 1.5), FVector(30.0, 0.0, 6.0) }, EGunKind::Rocket, EExplosiveKind::Rocket },
		{ TEXT("Rosmarie"), EGunSound::Swing, 1, 0.5f, false, 1, 0.f, 0.f, 0.f, 0.f, 1.f, false, 200.f, 0.f, 0.f, 0.f, 62.f,
			FVector::ZeroVector, FVector::ZeroVector, ToolHold, EGunKind::Melee },
		{ TEXT("Radschlüssel"), EGunSound::Swing, 1, 0.5f, false, 1, 0.f, 0.f, 0.f, 0.f, 1.f, false, 200.f, 0.f, 0.f, 0.f, 62.f,
			FVector::ZeroVector, FVector::ZeroVector, ToolHold, EGunKind::Melee },
		{ TEXT("Tüpflischisser 400"), EGunSound::Shake, 240, 0.05f, true, 1, 0.f, 0.f, 0.f, 0.f, 1.1f, false, 380.f, 0.f, 0.f, 0.f, 62.f,
			FVector(2.4, 0.0, 12.6), FVector::ZeroVector, { false, true, false, false, 0.f, FVector::ZeroVector, FVector::ZeroVector }, EGunKind::Spray }
	};
	static_assert(UE_ARRAY_COUNT(Guns) + 1 == UHasanWeaponsComponent::NumSlots);

	constexpr float DrawTime = 0.26f;
	constexpr float RaiseTime = 0.16f;
	constexpr float KeepRaisedTime = 0.9f;
	/** Shooting without looking: at least this far away (cm) */
	constexpr double BlindDistance = 900.0;
	/** Shotgun: when he pumps after a shot, and how long that takes (s) */
	constexpr float PumpStart = 0.26f;
	constexpr float PumpTime = 0.4f;
	/** Camera distance while he shoots without aiming, as a part of the way to the shoulder */
	constexpr float HipZoom = 0.45f;
	constexpr int32 NumVoices = 12;
	/** How long a throw takes, and when the thing leaves his hand (s) */
	constexpr float ThrowLength = 0.62f;
	constexpr float ThrowRelease = 0.29f;
	constexpr double ThrowSpeed = 1750.0;
	/** Silencer: how loud the shot still is, how far one hears it, and what is left of the bullet */
	constexpr float SilencedVolume = 0.38f;
	constexpr float SilencedReach = 0.14f;
	constexpr float SilencedPower = 0.9f;
	/** A sight makes the shots of whoever aims more precise */
	constexpr float SightSpread = 0.6f;
	constexpr float SightFieldOfView = 47.f;
	constexpr float ScopeFieldOfView = 21.f;

	const FGunData& DataOf(int32 Slot)
	{
		return Guns[FMath::Clamp(Slot, 1, static_cast<int32>(UE_ARRAY_COUNT(Guns))) - 1];
	}

	/** Middle of each long gun, and where the left hand carries it (in the gun's own space, cm). Slots 1 to 8, the small ones are not used */
	const FVector GunMiddles[] = { FVector::ZeroVector, FVector::ZeroVector, FVector(15.0, 0.0, 2.5), FVector(12.0, 0.0, 3.0),
		FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, FVector(10.0, 0.0, 9.0) };
	const FVector GunBalance[] = { FVector::ZeroVector, FVector::ZeroVector, FVector(15.0, 0.0, 5.0), FVector(17.0, 0.0, 6.0),
		FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector, FVector(14.0, 0.0, 13.0) };

	/** Clockwise from the bottom: tools and small guns on the left, long ones at the top, things to throw on the right */
	const int32 WheelOrder[] = { 0, 9, 10, 11, 1, 2, 3, 4, 8, 5, 6, 7 };
	static_assert(UE_ARRAY_COUNT(WheelOrder) == UHasanWeaponsComponent::NumSlots);

	/** 0 -> 1 -> 0 while Time runs from 0 to Length */
	float ThereAndBack(float Time, float Length)
	{
		return Time <= 0.f || Time >= Length ? 0.f : FMath::Sin(Time / Length * UE_PI);
	}
}

UHasanWeaponsComponent::UHasanWeaponsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	for (int32 Index = 1; Index < NumSlots; ++Index)
	{
		Ammo[Index] = DataOf(Index).Magazine;
		// The pistol of a village policeman, and what every apprentice has. The rest costs money, see AGunCounter
		Places[Index] = Index == 1 || IsTool(Index) || Index == SpraySlot ? EWeaponPlace::OnHasan : EWeaponPlace::None;
	}
}

void UHasanWeaponsComponent::BeginPlay()
{
	Super::BeginPlay();

	Hasan = Cast<AHasanCharacter>(GetOwner());
	Body = Hasan ? Hasan->Body.Get() : nullptr;
	if (!Body)
	{
		return;
	}
	AddTickPrerequisiteComponent(Body); // the gun is where his hands are in this very picture

	GunMesh = NewObject<UProceduralMeshComponent>(GetOwner());
	SlideMesh = NewObject<UProceduralMeshComponent>(GetOwner());
	MagazineMesh = NewObject<UProceduralMeshComponent>(GetOwner());
	GunMesh->SetupAttachment(Body);
	SlideMesh->SetupAttachment(GunMesh);
	MagazineMesh->SetupAttachment(GunMesh);
	for (UProceduralMeshComponent* Part : { GunMesh.Get(), SlideMesh.Get(), MagazineMesh.Get() })
	{
		Part->RegisterComponent();
		Part->SetVisibility(false);
	}
	for (int32 Index = 0; Index < MaxLongGuns; ++Index)
	{
		UProceduralMeshComponent* Spare = NewObject<UProceduralMeshComponent>(GetOwner());
		Spare->SetupAttachment(Body);
		Spare->RegisterComponent();
		Spare->SetVisibility(false);
		SpareMeshes.Add(Spare);
	}
	Strap = NewObject<UGunStrapComponent>(GetOwner());
	Strap->SetupAttachment(Body);
	Strap->RegisterComponent();
	Strap->SetVisibility(false);
	Strap->Prepare(*Body);
	KeepInSaves();
	ShowTrunk();
}

// ---------------------------------------------------------------------------------------------
// What the player wants
// ---------------------------------------------------------------------------------------------

void UHasanWeaponsComponent::SetTrigger(bool bPressed)
{
	bTriggerHeld = bPressed;
	bShotWanted |= bPressed;
}

bool UHasanWeaponsComponent::FitsIntoCar(int32 OfSlot)
{
	return OfSlot > 0 && DataOf(OfSlot).Hold.bOneHand && DataOf(OfSlot).Kind == EGunKind::Bullets;
}

void UHasanWeaponsComponent::SetCarAim(bool bAim, bool bShoot)
{
	if ((bAim || bShoot) && !FitsIntoCar(WantedSlot))
	{
		// The machine gun, if he has it with him
		const int32 Small = FitsIntoCar(LastUsed) && IsCarried(LastUsed) ? LastUsed : IsCarried(2) ? 2 : IsCarried(1) ? 1 : 0;
		if (Small == 0)
		{
			Say(TEXT("Nothing small enough to shoot with from a car"));
			return;
		}
		Select(Small);
	}
	if ((bAim || bShoot) && Ride.IsValid())
	{
		// No time to wind it down
		Ride->OpenForGun();
	}
	bAimWanted = bAim;
	if (bShoot != bTriggerHeld)
	{
		SetTrigger(bShoot);
	}
}

AController* UHasanWeaponsComponent::FindPlayer() const
{
	const AHasanCar* Driving = Ride.Get();
	return Driving ? Driving->GetController() : Hasan->GetController();
}

void UHasanWeaponsComponent::OpenWindow(const FVector& Way)
{
	const AHasanCar* Driving = Ride.Get();
	if (Driving)
	{
		const FVector Local = Driving->GetActorTransform().InverseTransformVectorNoScale(Way);
		const double Side = Local.Y > 0.0 ? 1.0 : -1.0;
		const bool bSideways = FMath::Abs(Local.Y) > 0.75 * FMath::Abs(Local.X);
		Driving->Damage->SmashWindow(bSideways ? FVector(-5.0, 72.0 * Side, 42.0) : Local.X > 0.0 ? FVector(60.0, 0.0, 48.0) : FVector(-120.0, 0.0, 45.0));
	}
}

void UHasanWeaponsComponent::Select(int32 NewSlot)
{
	const int32 New = FMath::Clamp(NewSlot, 0, NumSlots - 1);
	if (!IsCarried(New))
	{
		Say(Places[New] == EWeaponPlace::InTrunk ? TEXT("That one is in the trunk of your car") : TEXT("Not yours. Cousin Edi in Dietikon sells it"));
		return;
	}
	if (WantedSlot > 0 && New == 0)
	{
		LastUsed = WantedSlot;
	}
	WantedSlot = New;
}

void UHasanWeaponsComponent::SelectNext(int32 Step)
{
	int32 New = WantedSlot;
	do
	{
		New = (New + Step + NumSlots) % NumSlots;
	}
	while (!IsCarried(New));
	Select(New);
}

// ---------------------------------------------------------------------------------------------
// What he carries
// ---------------------------------------------------------------------------------------------

bool UHasanWeaponsComponent::IsLong(int32 OfSlot)
{
	return OfSlot > 0 && DataOf(OfSlot).Hold.bLong;
}

const TCHAR* UHasanWeaponsComponent::GetName(int32 OfSlot)
{
	return OfSlot > 0 ? DataOf(OfSlot).Name : TEXT("Empty hands");
}

int32 UHasanWeaponsComponent::GetMagazineOf(int32 OfSlot) const
{
	return HasPart(OfSlot, EGunPart::Magazine) ? UGunPartsComponent::GetBigMagazine(OfSlot) : DataOf(OfSlot).Magazine;
}

bool UHasanWeaponsComponent::HasMagazineOf(int32 OfSlot)
{
	return OfSlot > 0 && DataOf(OfSlot).Kind != EGunKind::Thrown && DataOf(OfSlot).Kind != EGunKind::Melee;
}

int32 UHasanWeaponsComponent::CountLongGuns() const
{
	int32 Count = 0;
	for (int32 Index = 1; Index < NumSlots; ++Index)
	{
		Count += IsLong(Index) && Places[Index] == EWeaponPlace::OnHasan ? 1 : 0;
	}
	return Count;
}

void UHasanWeaponsComponent::Restore(const TArray<bool>& InTrunk, const TArray<int32>& NewAmmo)
{
	Select(0);
	for (int32 Each = 1; Each < NumSlots; ++Each)
	{
		if (InTrunk.IsValidIndex(Each))
		{
			Places[Each] = InTrunk[Each] ? EWeaponPlace::InTrunk : EWeaponPlace::OnHasan;
		}
		if (NewAmmo.IsValidIndex(Each) && HasMagazineOf(Each))
		{
			Ammo[Each] = FMath::Clamp(NewAmmo[Each], 0, GetMagazineOf(Each));
		}
	}
	LastUsed = 0;
	ShowTrunk();
}

void UHasanWeaponsComponent::KeepInSaves()
{
	const TWeakObjectPtr<UHasanWeaponsComponent> Self(this);
	AutoSaves::AddPart(TEXT("Guns"),
		[Self](UAutoSaveGame& Game)
		{
			if (!Self.IsValid())
			{
				return;
			}
			int32 Owned = 0;
			for (int32 Each = 1; Each < NumSlots; ++Each)
			{
				Owned |= Self->IsOwned(Each) ? 1 << Each : 0;
				if (Self->OwnedParts[Each] != 0)
				{
					Game.Numbers.Add(FString::Printf(TEXT("Guns.Parts%d"), Each), Self->OwnedParts[Each]);
					Game.Numbers.Add(FString::Printf(TEXT("Guns.Fitted%d"), Each), Self->FittedParts[Each]);
				}
			}
			Game.Numbers.Add(TEXT("Guns.Owned"), Owned);
		},
		[Self](const UAutoSaveGame& Game)
		{
			// Older files do not know this: in those days he had everything
			if (!Self.IsValid() || !Game.Numbers.Contains(TEXT("Guns.Owned")))
			{
				return;
			}
			const int32 Owned = FMath::RoundToInt32(Game.Numbers.FindRef(TEXT("Guns.Owned")));
			constexpr int32 AllParts = (1 << UGunPartsComponent::NumParts) - 1;
			for (int32 Each = 1; Each < NumSlots; ++Each)
			{
				// The spray can came later: older files do not know it
				if ((Owned & (1 << Each)) == 0 && Each != SpraySlot)
				{
					Self->Places[Each] = EWeaponPlace::None;
				}
				Self->OwnedParts[Each] = AllParts & FMath::RoundToInt32(Game.Numbers.FindRef(FString::Printf(TEXT("Guns.Parts%d"), Each)));
				Self->FittedParts[Each] = Self->OwnedParts[Each] & FMath::RoundToInt32(Game.Numbers.FindRef(FString::Printf(TEXT("Guns.Fitted%d"), Each)));
				if (Game.Ammo.IsValidIndex(Each) && HasMagazineOf(Each))
				{
					Self->Ammo[Each] = FMath::Clamp(Game.Ammo[Each], 0, Self->GetMagazineOf(Each));
				}
			}
			Self->bOwnsAll = false; // the settings may give him everything again
			Self->ShowParts();
		});
}

// ---------------------------------------------------------------------------------------------
// What is his
// ---------------------------------------------------------------------------------------------

void UHasanWeaponsComponent::Give(int32 NewSlot)
{
	if (NewSlot <= 0 || NewSlot >= NumSlots || IsOwned(NewSlot))
	{
		return;
	}
	const bool bTrunk = IsLong(NewSlot) && CountLongGuns() >= MaxLongGuns;
	Places[NewSlot] = bTrunk ? EWeaponPlace::InTrunk : EWeaponPlace::OnHasan;
	Ammo[NewSlot] = GetMagazineOf(NewSlot);
	ShowTrunk();
}

void UHasanWeaponsComponent::OwnAll()
{
	bOwnsAll = true;
	for (int32 Each = 1; Each < NumSlots; ++Each)
	{
		if (!IsOwned(Each))
		{
			// The rocket launcher and the shotgun wait in the trunk
			Places[Each] = Each == 8 || Each == 3 ? EWeaponPlace::InTrunk : EWeaponPlace::OnHasan;
			Ammo[Each] = GetMagazineOf(Each);
		}
		OwnedParts[Each] = UGunPartsComponent::FitsOn(Each) ? (1 << UGunPartsComponent::NumParts) - 1 : 0;
	}
	ShowTrunk();
}

void UHasanWeaponsComponent::Lend(int32 OnlySlot)
{
	if (OnlySlot <= 0 || OnlySlot >= NumSlots)
	{
		return;
	}
	if (PlacesBefore.Num() == 0)
	{
		PlacesBefore.Append(Places, NumSlots);
		AmmoBefore = Ammo[OnlySlot];
		LentSlot = OnlySlot;
	}
	for (int32 Each = 1; Each < NumSlots; ++Each)
	{
		Places[Each] = Each == OnlySlot ? EWeaponPlace::OnHasan : EWeaponPlace::None;
	}
	Ammo[OnlySlot] = GetMagazineOf(OnlySlot);
	LastUsed = 0;
	Select(OnlySlot);
	ShowTrunk();
}

void UHasanWeaponsComponent::EndLending()
{
	if (PlacesBefore.Num() == 0)
	{
		return;
	}
	for (int32 Each = 1; Each < NumSlots; ++Each)
	{
		Places[Each] = PlacesBefore[Each];
	}
	Ammo[LentSlot] = AmmoBefore;
	PlacesBefore.Reset();
	LastUsed = 0;
	if (!IsCarried(LentSlot))
	{
		Select(0);
	}
	ShowTrunk();
}

bool UHasanWeaponsComponent::OwnsPart(int32 OfSlot, EGunPart Part) const
{
	return OfSlot > 0 && OfSlot < NumSlots && (OwnedParts[OfSlot] & UGunPartsComponent::GetBit(Part)) != 0;
}

bool UHasanWeaponsComponent::HasPart(int32 OfSlot, EGunPart Part) const
{
	return OfSlot > 0 && OfSlot < NumSlots && (FittedParts[OfSlot] & UGunPartsComponent::GetBit(Part)) != 0;
}

void UHasanWeaponsComponent::GivePart(int32 OfSlot, EGunPart Part)
{
	if (UGunPartsComponent::FitsOn(OfSlot))
	{
		OwnedParts[OfSlot] |= UGunPartsComponent::GetBit(Part);
		FitPart(OfSlot, Part, true);
	}
}

void UHasanWeaponsComponent::FitPart(int32 OfSlot, EGunPart Part, bool bOn)
{
	if (!OwnsPart(OfSlot, Part) || HasPart(OfSlot, Part) == bOn)
	{
		return;
	}
	FittedParts[OfSlot] ^= UGunPartsComponent::GetBit(Part);
	if (Part == EGunPart::Magazine)
	{
		Ammo[OfSlot] = GetMagazineOf(OfSlot); // he fills it before he puts it in
	}
	ShowParts();
}

void UHasanWeaponsComponent::ShowParts()
{
	if (GunMesh && Slot > 0)
	{
		// The magazine goes to his belt when he reloads, and so does the big one
		const int32 Big = FittedParts[Slot] & UGunPartsComponent::GetBit(EGunPart::Magazine);
		UGunPartsComponent::Show(GunMesh, Slot, FittedParts[Slot] & ~Big);
		UGunPartsComponent::Show(MagazineMesh, Slot, Big);
	}
	for (int32 Index = 0; Index < SpareMeshes.Num(); ++Index)
	{
		const int32 SpareSlot = Spares[Index].Slot;
		UGunPartsComponent::Show(SpareMeshes[Index], SpareSlot, SpareSlot > 0 ? FittedParts[SpareSlot] : 0);
	}
	ShowTrunk();
}

void UHasanWeaponsComponent::UpdateTorch()
{
	const bool bShine = HasGun() && Raised > 0.4f && GunMesh->IsVisible() && HasPart(Slot, EGunPart::Torch);
	if (bShine && !Torch)
	{
		Torch = NewObject<USpotLightComponent>(GetOwner());
		Torch->SetupAttachment(GunMesh);
		Torch->SetLightColor(FLinearColor(0.93f, 0.97f, 1.f));
		Torch->SetIntensity(26000.f);
		Torch->SetAttenuationRadius(3500.f);
		Torch->SetInnerConeAngle(7.f);
		Torch->SetOuterConeAngle(19.f);
		Torch->RegisterComponent();
	}
	if (Torch)
	{
		// In front of its own glass, or it only shines on itself
		Torch->SetRelativeLocation(UGunPartsComponent::FindPlace(Slot, EGunPart::Torch) + FVector(9.0, 0.0, 0.0));
		if (Torch->IsVisible() != bShine)
		{
			Torch->SetVisibility(bShine);
		}
	}
}

bool UHasanWeaponsComponent::MoveTo(int32 OfSlot, EWeaponPlace NewPlace)
{
	if (!IsOwned(OfSlot) || OfSlot >= NumSlots || Places[OfSlot] == NewPlace)
	{
		return false;
	}
	if (NewPlace == EWeaponPlace::OnHasan && IsLong(OfSlot) && CountLongGuns() >= MaxLongGuns)
	{
		Say(TEXT("Two long guns are enough. Put one back first"));
		return false;
	}
	Places[OfSlot] = NewPlace;
	NoticeTime = 0.f; // whatever was wrong before is solved
	if (NewPlace != EWeaponPlace::OnHasan)
	{
		WantedSlot = WantedSlot == OfSlot ? 0 : WantedSlot;
		LastUsed = LastUsed == OfSlot ? 0 : LastUsed;
	}
	PrepareVoices();
	Play(EGunSound::Click);
	ShowTrunk();
	return true;
}

void UHasanWeaponsComponent::ShowTrunk() const
{
	TArray<int32> Inside;
	for (int32 Index = 1; Index < NumSlots; ++Index)
	{
		if (Places[Index] == EWeaponPlace::InTrunk)
		{
			Inside.Add(Index);
		}
	}
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		if (It->IsOwnedByHasan() && !It->IsWrecked())
		{
			It->ShowInTrunk(Inside, FittedParts);
		}
	}
}

EArmedLook UHasanWeaponsComponent::GetArmedLook() const
{
	if (CountLongGuns() > 0)
	{
		return EArmedLook::LongGun;
	}
	return HasGun() && Slot != SpraySlot ? EArmedLook::WeaponInHand : EArmedLook::Harmless;
}

void UHasanWeaponsComponent::UpdateSpareGuns(float DeltaTime)
{
	// ---- Which ones ----
	if (IsLong(Slot) && HasGun())
	{
		LastLongGun = Slot;
	}
	const int32 InUse = HasGun() && IsLong(Slot) ? Slot : 0;
	int32 Others[MaxLongGuns] = {};
	int32 Count = 0;
	for (int32 Index = 1; Index < NumSlots && Count < MaxLongGuns; ++Index)
	{
		if (IsLong(Index) && Places[Index] == EWeaponPlace::OnHasan && Index != InUse)
		{
			Others[Count++] = Index;
		}
	}
	// A gun keeps its mesh while he carries it, so nothing jumps
	for (FSpareGun& Spare : Spares)
	{
		if (Spare.Slot != 0 && Spare.Slot != Others[0] && Spare.Slot != Others[1])
		{
			Spare.Slot = 0;
		}
	}
	const bool bPair = Count == 2;
	const int32 ForHand = !bPair ? 0 : Others[1] == LastLongGun ? Others[1] : Others[0];
	for (const int32 Wanted : Others)
	{
		if (Wanted == 0 || Wanted == Spares[0].Slot || Wanted == Spares[1].Slot)
		{
			continue;
		}
		const int32 Free = Spares[0].Slot == 0 ? 0 : 1;
		FSpareGun& Spare = Spares[Free];
		Spare.Slot = Wanted;
		// Out of the right hand past his hip into the left one, or straight onto his back
		Spare.InHand = Wanted == ForHand ? 1.f : 0.f;
		Spare.Beside = Spare.InHand;
		const FAutoModel& Model = AutoModels::Weapon(Wanted - 1);
		SpareMeshes[Free]->ClearAllMeshSections();
		AutoModels::Build(SpareMeshes[Free], Model);
		UGunPartsComponent::Show(SpareMeshes[Free], Wanted, FittedParts[Wanted]);

		FBox Bounds(ForceInit);
		const FAutoModelSection& Last = Model.Sections[Model.NumSections - 1];
		for (int32 Vertex = 0; Vertex < Last.FirstVertex + Last.NumVertices; ++Vertex)
		{
			Bounds += FVector(Model.Positions[3 * Vertex], Model.Positions[3 * Vertex + 1], Model.Positions[3 * Vertex + 2]) * Model.Scale;
		}
		Spare.Side = -Bounds.Min.Y;
		const double Height = GunMiddles[Wanted - 1].Z;
		Spare.StrapTop = FVector(FMath::Lerp(Bounds.Min.X, Bounds.Max.X, 0.74), 0.0, Height + 1.0);
		Spare.StrapBottom = FVector(FMath::Lerp(Bounds.Min.X, Bounds.Max.X, 0.12), 0.0, Height - 2.0);
	}

	// ---- Never two on his back: the second one is in his left hand. If he needs that hand, it hangs beside him ----
	const bool bHandBusy = Body->IsLeftHandBusy() || Body->IsTumbling() || Hasan->Melee->NeedsBothHands() || (bReloading && HasGun()) || !Hasan->GetController();
	float Carry = 0.f;
	float OnBack = 0.f;
	bool bStrap = false;
	for (int32 Index = 0; Index < MaxLongGuns; ++Index)
	{
		FSpareGun& Spare = Spares[Index];
		UProceduralMeshComponent* Mesh = SpareMeshes[Index];
		// Behind the wheel they lie on the back seat
		const bool bShow = Spare.Slot > 0 && Body->IsVisible() && !Body->IsSitting();
		if (Mesh->IsVisible() != bShow)
		{
			Mesh->SetVisibility(bShow, /*bPropagateToChildren*/ true);
		}
		if (Spare.Slot == 0)
		{
			continue;
		}
		Spare.Depth = Spare.Slot == 4 && HasPart(4, EGunPart::Magazine) ? FMath::Max(Spare.Side, 4.4) : Spare.Side;
		Spare.InHand = FMath::FInterpConstantTo(Spare.InHand, Spare.Slot == ForHand ? 1.f : 0.f, DeltaTime, 1.f / 0.35f);
		Spare.Beside = FMath::FInterpConstantTo(Spare.Beside, bHandBusy ? 1.f : 0.f, DeltaTime, 1.f / 0.25f);

		// ---- On his back: flat on the hoodie, nearly upright, muzzle a bit to the left ----
		const int32 Kind = Spare.Slot - 1;
		const FTransform Back = Strap->FindBack(*Body);
		const FQuat BackTurn = Back.GetRotation() * FQuat(FVector(0.0, 1.0, 0.0), FMath::DegreesToRadians(-9.0));
		const FVector BackPlace = Back.TransformPosition(FVector(-1.0, Spare.Depth - 0.4, 0.0)) - BackTurn.RotateVector(FVector(GunMiddles[Kind].X, 0.0, GunMiddles[Kind].Z));
		FVector Place = BackPlace;
		FQuat Turned = BackTurn;
		if (Spare.InHand > 0.f)
		{
			const auto Smooth = [](float Part) { return Part * Part * (3.f - 2.f * Part); };
			const float Part = Smooth(Spare.InHand);
			const float Beside = Smooth(Spare.Beside);
			Carry = Part * (1.f - Beside);
			Body->SetLeftCarry(GunBalance[Kind], Carry);
			const FTransform& Hand = Body->GetLeftCarryPlace();
			// Beside him: muzzle down along his left leg
			const FTransform& Chest = Body->GetChestMove();
			const FQuat DownTurn = Chest.GetRotation() * FRotationMatrix::MakeFromXZ(FVector(0.12, -0.1, -1.0), FVector(1.0, 0.0, 0.12)).ToQuat();
			const FVector DownPlace = Chest.TransformPosition(FVector(-13.0, -27.0 - Spare.Depth, 98.0)) - DownTurn.RotateVector(GunMiddles[Kind]);
			Place = FMath::Lerp(Hand.GetLocation(), DownPlace, static_cast<double>(Beside));
			Turned = FQuat::Slerp(Hand.GetRotation(), DownTurn, Beside);
			// Rolling he hugs it, muzzle to the left: like that it turns with him and never digs into the road
			const float Hug = Smooth(Body->GetBall());
			if (Hug > 0.f)
			{
				const FQuat HugTurn = Chest.GetRotation() * FRotationMatrix::MakeFromXZ(FVector(0.0, -1.0, 0.0), FVector(0.3, 0.0, 1.0)).ToQuat();
				const FVector HugPlace = Chest.TransformPosition(FVector(33.0, 0.0, 112.0)) - HugTurn.RotateVector(GunMiddles[Kind]);
				Place = FMath::Lerp(Place, HugPlace, static_cast<double>(Hug));
				Turned = FQuat::Slerp(Turned, HugTurn, Hug);
			}
			// On the way to his back he swings it around his side, not through his belly
			const FVector Around = FVector(-6.0, -34.0, 0.0) * FMath::Sin(Part * UE_PI);
			Place = FMath::Lerp(BackPlace, Place, static_cast<double>(Part)) + (Part < 1.f ? Around : FVector::ZeroVector);
			Turned = FQuat::Slerp(BackTurn, Turned, Part);
		}
		else if (bShow)
		{
			bStrap = true;
			OnBack = 2.f * Spare.Depth;
			Strap->Follow(*Body, Place + Turned.RotateVector(Spare.StrapTop), Place + Turned.RotateVector(Spare.StrapBottom));
		}
		Mesh->SetRelativeLocationAndRotation(Place, Turned);
	}
	if (Strap->IsVisible() != bStrap)
	{
		Strap->SetVisibility(bStrap);
	}
	Body->SetBackLoad(OnBack);
	if (Carry <= 0.f)
	{
		Body->SetLeftCarry(FVector::ZeroVector, 0.f);
	}
}

// ---------------------------------------------------------------------------------------------
// The weapon wheel
// ---------------------------------------------------------------------------------------------

int32 UHasanWeaponsComponent::GetWheelOrder(int32 Index)
{
	return WheelOrder[(Index % NumSlots + NumSlots) % NumSlots];
}

void UHasanWeaponsComponent::OpenWheel()
{
	bWheelOpen = true;
	bWheelPointed = false;
	WheelSlot = WantedSlot;
	WheelTime = 0.f;
	WheelWay = FVector2D(0.0, 0.0);
	bTriggerHeld = false;
	bShotWanted = false;
}

void UHasanWeaponsComponent::PointWheel(const FVector2D& RightUp, bool bMouse)
{
	if (!bWheelOpen)
	{
		return;
	}
	const double Size = RightUp.Size();
	if (bMouse)
	{
		// Only the direction counts, so it feels the same with every mouse
		if (Size > 0.0)
		{
			WheelWay += RightUp * (0.24 / Size);
			const double Length = WheelWay.Size();
			WheelWay = Length > 1.0 ? WheelWay * (1.0 / Length) : WheelWay;
		}
	}
	else
	{
		WheelWay = RightUp;
	}
	if (WheelWay.Size() > 0.5)
	{
		// Clockwise from the bottom
		const double Angle = FMath::RadiansToDegrees(FMath::Atan2(-WheelWay.X, -WheelWay.Y));
		WheelSlot = GetWheelOrder(FMath::RoundToInt32(Angle / (360.0 / NumSlots)));
		bWheelPointed = true;
	}
}

void UHasanWeaponsComponent::CloseWheel(bool bTake)
{
	if (!bWheelOpen)
	{
		return;
	}
	bWheelOpen = false;
	if (!bTake)
	{
		return;
	}
	if (bWheelPointed)
	{
		Select(WheelSlot);
	}
	else if (WheelTime < 0.22f)
	{
		Select(WantedSlot > 0 ? 0 : LastUsed);
	}
}

void UHasanWeaponsComponent::Reload()
{
	if (IsHoldingSpray() && !bReloading && Draw <= 0.f)
	{
		// A full can of the same colour if this one is empty, otherwise the next colour
		SprayInk = Ammo[Slot] > 0 ? (SprayInk + 1) % ASprayCloud::CountInks() : SprayInk;
		bReloading = true;
		bMagazineSwapped = false;
		ReloadTime = 0.f;
		ShowInk();
		Say(ASprayCloud::GetInk(SprayInk).Name);
		Play(EGunSound::Shake);
		return;
	}
	if (HasGun() && HasMagazine() && !bReloading && Draw <= 0.f && Ammo[Slot] < GetMagazine())
	{
		bReloading = true;
		bMagazineSwapped = false;
		ReloadTime = 0.f;
	}
}

void UHasanWeaponsComponent::SetOffBombs()
{
	if (AExplosive::CountStickies(GetWorld()) > 0)
	{
		Play(EGunSound::Beep);
		AExplosive::SetOffStickies(GetWorld());
	}
}

bool UHasanWeaponsComponent::HasMagazine() const
{
	return DataOf(Slot).Kind != EGunKind::Thrown && DataOf(Slot).Kind != EGunKind::Melee;
}

bool UHasanWeaponsComponent::IsTool(int32 OfSlot)
{
	return OfSlot > 0 && DataOf(OfSlot).Kind == EGunKind::Melee;
}

bool UHasanWeaponsComponent::IsSticky() const
{
	return Slot > 0 && DataOf(Slot).Kind == EGunKind::Thrown && DataOf(Slot).Bomb == EExplosiveKind::Sticky;
}

// ---------------------------------------------------------------------------------------------
// What the others want to know
// ---------------------------------------------------------------------------------------------

float UHasanWeaponsComponent::GetCameraZoom() const
{
	// It stays at his shoulder while he rolls
	return !bFacing && !(bAimWanted && Hasan && Hasan->IsRolling()) ? 0.f : bAimWanted ? 1.f : HipZoom;
}

float UHasanWeaponsComponent::GetLookSpeed() const
{
	return !bFacing || !bAimWanted ? 1.f : Slot == 4 && HasPart(Slot, EGunPart::Sight) ? 0.24f : 0.55f;
}

float UHasanWeaponsComponent::GetAimFieldOfView() const
{
	return !HasPart(Slot, EGunPart::Sight) ? DataOf(Slot).AimFieldOfView : Slot == 4 ? ScopeFieldOfView : FMath::Min(SightFieldOfView, DataOf(Slot).AimFieldOfView);
}

float UHasanWeaponsComponent::GetSpread() const
{
	const FGunData& Gun = DataOf(Slot);
	const float Walking = Hasan ? FMath::Clamp(static_cast<float>(Hasan->GetVelocity().Size2D()) / 170.f, 0.f, 1.5f) : 0.f;
	const float Sight = bAimWanted && HasPart(Slot, EGunPart::Sight) ? SightSpread : 1.f;
	return Sight * Hasan->Skills->GetSpread() * (Gun.Spread * (bAimWanted ? 1.f : 1.5f) * (1.f - 0.3f * Body->GetSneak()) + Bloom) + (bAimWanted ? 0.f : 0.5f) + 0.5f * Walking;
}

int32 UHasanWeaponsComponent::GetMagazine() const
{
	return GetMagazineOf(Slot);
}

const TCHAR* UHasanWeaponsComponent::GetGunName() const
{
	return DataOf(Slot).Name;
}

// ---------------------------------------------------------------------------------------------
// Every picture
// ---------------------------------------------------------------------------------------------

void UHasanWeaponsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Hasan || !Body || !GunMesh)
	{
		return;
	}

	const float RealTime = DeltaTime / FMath::Max(0.01f, GetOwner()->GetActorTimeDilation());
	WheelTime += RealTime;
	if (!bOwnsAll && UAutoPlayerSettings::Get()->HasAllWeapons())
	{
		OwnAll();
	}
	NoticeTime = FMath::Max(0.f, NoticeTime - RealTime);
	AwayTime = FMath::Max(0.f, AwayTime - DeltaTime);
	AHasanCar* const Around = Cast<AHasanCar>(Hasan->GetAttachParentActor());
	Ride = Around && Around->IsDriven() ? Around : nullptr;
	const bool bOutOfWindow = Ride.IsValid() && FitsIntoCar(WantedSlot) && (bAimWanted || bTriggerHeld || KeepRaised > 0.f || bReloading);
	const bool bHandsFree = AwayTime <= 0.f && (Around ? bOutOfWindow : Hasan->GetController() && !Body->IsBusyWithCar() && !Body->IsTumbling());
	UpdateHands(DeltaTime, bHandsFree);
	UpdateSpareGuns(DeltaTime);

	UpdateTorch();

	const FGunData& Gun = DataOf(Slot);
	const bool bReady = HasGun() && bHandsFree && Slot == WantedSlot && !Hasan->IsRolling();
	if (!bReady)
	{
		bReloading = false;
		bShotWanted = false;
		ThrowTime = -1.f;
	}
	// Out of a car every gun goes on shooting while the button is held
	const bool bGoesOn = bTriggerHeld && (Gun.bAutomatic || Ride.IsValid());
	if (ThrowTime >= 0.f || bShotWanted || bGoesOn)
	{
		KeepRaised = KeepRaisedTime;
	}
	KeepRaised = FMath::Max(0.f, KeepRaised - DeltaTime);
	bFacing = bReady && Gun.Kind != EGunKind::Melee && (bAimWanted || KeepRaised > 0.f);

	// ---- Where to: the middle of the screen ----
	double Off = 0.0; // how far he still has to turn (degrees)
	if (bFacing || Raised > 0.f)
	{
		FVector Eye;
		FVector Way;
		const FBulletHit Aim = FindAim(Eye, Way);
		// The distance glides: from a near car to the far street his arms would jump
		AimDistance = FMath::Exp(FMath::FInterpTo(static_cast<float>(FMath::Loge(AimDistance)), static_cast<float>(FMath::Loge(FMath::Max(150.0, Aim.Distance))), DeltaTime, 14.f));
		// In the car he turns his chest, not the car
		if (Hasan->Cover->IsBlind())
		{
			AimDistance = FMath::Max(AimDistance, BlindDistance); // not at the wall in front of him
		}
		Off = Ride.IsValid() || Hasan->Cover->IsBlind() ? 0.0 : FMath::Abs(FRotator::NormalizeAxis(Way.Rotation().Yaw - Hasan->GetActorRotation().Yaw));
		Body->SetGunAim(Raised, Eye + Way * AimDistance);
	}
	else
	{
		Body->SetGunAim(0.f, Hasan->GetActorLocation() + Hasan->GetActorForwardVector() * 1000.0);
	}
	const bool bMayRaise = bFacing && Off < 60.0 && Draw <= 0.f;
	Raised = FMath::FInterpConstantTo(Raised, bMayRaise ? 1.f : 0.f, DeltaTime, 1.f / RaiseTime);

	UpdateReload(DeltaTime);

	// ---- Shooting. The clock runs on inside a picture, so the guns are as fast at 30 as at 144 pictures per second ----
	SinceShot += DeltaTime;
	Cooldown -= DeltaTime;
	const bool bCanShoot = bReady && Raised >= 1.f && Off < 25.0 && (!bReloading || (Gun.bShells && Ammo[Slot] > 0));
	for (int32 Shot = 0; Shot < 4 && bCanShoot && Cooldown <= 0.f && (bShotWanted || bGoesOn); ++Shot)
	{
		bShotWanted = false;
		if (Ammo[Slot] <= 0)
		{
			Play(EGunSound::Click);
			Cooldown = 0.25f;
			Reload();
			break;
		}
		bReloading = false;
		if (Gun.Kind == EGunKind::Thrown)
		{
			if (ThrowTime < 0.f)
			{
				ThrowTime = 0.f;
				bThrown = false;
			}
			break;
		}
		Fire();
		Cooldown = FMath::Max(Cooldown, -DeltaTime) + (Gun.bAutomatic || !Ride.IsValid() ? Gun.Interval : FMath::Max(Gun.Interval, 0.26f));
	}
	Cooldown = FMath::Max(Cooldown, bTriggerHeld && Gun.bAutomatic && bCanShoot ? -DeltaTime : 0.f);
	if (bReady && Ammo[Slot] == 0 && !bReloading && SinceShot > 0.35f && SinceShot < 5.f)
	{
		Reload(); // like in most games: an empty gun is reloaded at once
	}

	// ---- The shotgun is pumped after every shot ----
	if (Gun.bShells && !bPumped && SinceShot > PumpStart && HasGun())
	{
		bPumped = true;
		Play(EGunSound::Pump);
		if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
		{
			const FTransform& Place = GunMesh->GetComponentTransform();
			Effects->AddCasing(Place.TransformPosition(Gun.Ejection), Place.TransformVectorNoScale(FVector(-0.3, 0.8, 0.5)), Hasan->GetVelocity(), FLinearColor(0.5f, 0.03f, 0.02f), 2.4f);
		}
	}

	// ---- Throwing: arm back, release, and the next one comes out of the pocket ----
	if (ThrowTime >= 0.f)
	{
		ThrowTime += DeltaTime;
		KeepRaised = FMath::Max(KeepRaised, 0.3f);
		if (ThrowTime >= ThrowRelease && !bThrown)
		{
			bThrown = true;
			Throw();
			for (UProceduralMeshComponent* Part : { GunMesh.Get(), SlideMesh.Get(), MagazineMesh.Get() })
			{
				Part->SetVisibility(false); // from now on it flies
			}
		}
		if (ThrowTime >= ThrowLength)
		{
			ThrowTime = -1.f;
			bThrown = false;
			Draw = 1.f;
			Raised = 0.f;
			Cooldown = Gun.Interval;
		}
	}
	Body->SetGunThrow(ThrowTime < 0.f ? 0.f : ThrowTime / ThrowLength);

	UpdateRecoil(DeltaTime);
	MoveParts();
}

void UHasanWeaponsComponent::UpdateHands(float DeltaTime, bool bHandsFree)
{
	const bool bWrongGun = Slot != WantedSlot;
	const bool bPutAway = !bHandsFree || bWrongGun;
	if (Slot > 0)
	{
		Draw = FMath::FInterpConstantTo(Draw, bPutAway ? 1.f : 0.f, DeltaTime, (bHandsFree ? 1.f : 1.6f) / DrawTime);
	}
	if (Slot == 0 || Draw >= 1.f)
	{
		if (bWrongGun && bHandsFree)
		{
			ShowGun(WantedSlot);
		}
		else if (bPutAway && !bHidden)
		{
			bHidden = true;
			Body->SetGun(nullptr, FGunHold());
		}
	}
	if (Slot > 0 && Slot == WantedSlot && bHandsFree && bHidden)
	{
		ShowGun(Slot);
	}
	const bool bShow = HasGun() && Body->IsVisible() && !bThrown;
	if (GunMesh->IsVisible() != bShow)
	{
		GunMesh->SetVisibility(bShow, /*bPropagateToChildren*/ true); // the torch decides by itself
	}
	Body->SetGunDraw(Slot > 0 ? Draw : 0.f);
}

void UHasanWeaponsComponent::ShowGun(int32 NewSlot)
{
	const bool bNewModel = NewSlot > 0 && NewSlot != LastGun;
	Slot = NewSlot;
	bHidden = Slot == 0;
	Draw = 1.f;
	bReloading = false;
	ReloadPose = 0.f;
	bPumped = true;
	ThrowTime = -1.f;
	bThrown = false;
	SinceShot = 10.f;
	Cooldown = 0.f;
	Bloom = 0.f;
	if (Slot == 0)
	{
		Body->SetGun(nullptr, FGunHold());
		return;
	}

	const FAutoModel& Model = AutoModels::Weapon(Slot - 1);
	if (bNewModel || GunMesh->GetNumSections() == 0)
	{
		// The whole gun three times; each one shows only its own part
		LastGun = Slot;
		for (UProceduralMeshComponent* Part : { GunMesh.Get(), SlideMesh.Get(), MagazineMesh.Get() })
		{
			Part->ClearAllMeshSections();
			AutoModels::Build(Part, Model);
			for (int32 Section = 0; Section < Model.NumSections; ++Section)
			{
				const uint32 Color = Model.Sections[Section].Color;
				const bool bSlide = Color == AutoModels::GunSlideColor || Color == AutoModels::GunPumpColor;
				const bool bMagazine = Color == AutoModels::GunMagazineColor || Color == AutoModels::GunRocketColor;
				Part->SetMeshSectionVisible(Section, Part == SlideMesh ? bSlide : Part == MagazineMesh ? bMagazine : !bSlide && !bMagazine);
			}
		}
	}
	if (Slot == SpraySlot)
	{
		ShowInk();
	}
	Body->SetGun(GunMesh, DataOf(Slot).Hold);
	MagazineMesh->SetVisibility(GunMesh->IsVisible());
	ShowParts();
	PrepareVoices();
	Play(EGunSound::Click);
}

void UHasanWeaponsComponent::UpdateReload(float DeltaTime)
{
	const FGunData& Gun = DataOf(Slot);
	float WantedPose = 0.f;
	if (bReloading)
	{
		ReloadTime += DeltaTime / Hasan->Skills->GetReload();
		const float Part = ReloadTime / Gun.ReloadTime;
		if (Gun.bShells)
		{
			// One shell after the other: from the belt into the gun
			WantedPose = Part < 0.45f ? 2.f : 1.f;
			if (Part >= 1.f)
			{
				ReloadTime -= Gun.ReloadTime;
				Ammo[Slot] = FMath::Min(GetMagazine(), Ammo[Slot] + 1);
				Play(EGunSound::Click);
				bReloading = Ammo[Slot] < GetMagazine();
			}
		}
		else
		{
			// Hand to the magazine, magazine to the belt, a full one back, and the hand to its place
			WantedPose = Gun.Kind == EGunKind::Spray ? 0.f : Part < 0.2f ? 1.f : Part < 0.45f ? 2.f : Part < 0.72f ? 1.f : 0.f;
			if (Part >= 0.72f && !bMagazineSwapped)
			{
				bMagazineSwapped = true;
				Ammo[Slot] = GetMagazine();
				if (Gun.Kind != EGunKind::Spray)
				{
					Play(EGunSound::Click);
				}
			}
			if (Part >= 1.f)
			{
				bReloading = false;
			}
		}
	}
	const float HandSpeed = Gun.bShells ? 4.4f / Gun.ReloadTime * 0.5f : 5.f / Gun.ReloadTime;
	ReloadPose = FMath::FInterpConstantTo(ReloadPose, WantedPose, DeltaTime, HandSpeed);
	Body->SetGunReload(ReloadPose);
}

void UHasanWeaponsComponent::UpdateRecoil(float DeltaTime)
{
	// The gun falls back into his hands
	KickBack *= FMath::Exp(-DeltaTime * 13.f);
	KickUp *= FMath::Exp(-DeltaTime * 11.f);
	Bloom *= FMath::Exp(-DeltaTime * 5.f);
	const float Pump = DataOf(Slot).bShells ? 8.f * ThereAndBack(SinceShot - PumpStart, PumpTime) : 0.f;
	// The can is shaken: there is a little ball in it
	const float Shaken = bReloading && DataOf(Slot).Kind == EGunKind::Spray ? 24.f * FMath::Sin(ReloadTime * 34.f) * ThereAndBack(ReloadTime, DataOf(Slot).ReloadTime) : 0.f;
	Body->SetGunKick(KickBack, KickUp + Shaken, Pump);

	// The camera goes up fast and comes most of the way down again
	AController* Player = FindPlayer();
	if (!Player || (RecoilUp <= 0.f && RecoilReturn <= 0.f))
	{
		return;
	}
	const float Share = 1.f - FMath::Exp(-DeltaTime * 32.f);
	const float Up = RecoilUp * Share;
	const float Sideways = RecoilSide * Share;
	RecoilUp = RecoilUp < 0.002f ? 0.f : RecoilUp - Up;
	RecoilSide -= Sideways;
	RecoilReturn += Up * 0.8f;
	float Down = 0.f;
	if (SinceShot > 0.09f)
	{
		Down = RecoilReturn * (1.f - FMath::Exp(-DeltaTime * 7.f));
		RecoilReturn = RecoilReturn < 0.002f ? 0.f : RecoilReturn - Down;
	}
	FRotator View = Player->GetControlRotation();
	View.Pitch = FMath::Clamp(FRotator::NormalizeAxis(View.Pitch) + Up - Down, -85.0, 85.0);
	View.Yaw += Sideways;
	Player->SetControlRotation(View);
}

void UHasanWeaponsComponent::MoveParts()
{
	if (!HasGun())
	{
		return;
	}
	const FGunData& Gun = DataOf(Slot);
	float Back = 0.f;
	if (Gun.bShells)
	{
		Back = ThereAndBack(SinceShot - PumpStart, PumpTime);
	}
	else
	{
		Back = ThereAndBack(SinceShot + 0.012f, FMath::Min(0.075f, Gun.Interval * 0.9f));
		if (Ammo[Slot] == 0 && SinceShot > 0.03f && Gun.Kind == EGunKind::Bullets)
		{
			Back = 1.f; // empty: the slide stays open
		}
	}
	SlideMesh->SetRelativeLocation(FVector(-Gun.SlideTravel * Back, 0.0, 0.0));

	// While he changes it, the magazine is in his left hand
	FVector Magazine = FVector::ZeroVector;
	const float Part = ReloadTime / Gun.ReloadTime;
	if (bReloading && !Gun.bShells && Part > 0.2f && Part < 0.72f)
	{
		Magazine = GunMesh->GetComponentTransform().InverseTransformPosition(Body->GetLeftPalm()) - Gun.Hold.Magazine;
	}
	MagazineMesh->SetRelativeLocation(Magazine);
	if (Gun.Kind == EGunKind::Rocket)
	{
		MagazineMesh->SetVisibility(GunMesh->IsVisible() && (Ammo[Slot] > 0 || (bReloading && Part > 0.45f)));
	}
}

// ---------------------------------------------------------------------------------------------
// Shooting
// ---------------------------------------------------------------------------------------------

FBulletHit UHasanWeaponsComponent::FindAim(FVector& OutEye, FVector& OutWay) const
{
	const FRotator View = Hasan->GetControlRotation();
	const AHasanCar* Driving = Ride.Get();
	OutWay = Driving ? Driving->ChaseCamera->GetForwardVector() : View.Vector();
	OutEye = (Driving ? Driving->ChaseCamera : Hasan->FollowCamera)->GetComponentLocation();
	// Nothing between the camera and him can be hit
	const double Behind = FMath::Max(0.0, FVector::DotProduct(Hasan->GetActorLocation() - OutEye, OutWay));
	const float Range = DataOf(Slot).Range;
	FBulletHit Hit = Trace(GetWorld(), OutEye + OutWay * Behind, OutEye + OutWay * (Behind + Range), Driving ? static_cast<const AActor*>(Driving) : GetOwner());
	Hit.Distance = Hit.bHit ? Hit.Distance + Behind : Behind + Range;
	return Hit;
}

void UHasanWeaponsComponent::Fire()
{
	const FGunData& Gun = DataOf(Slot);
	--Ammo[Slot];
	Hasan->Skills->Count(EHasanCount::Bullets);

	FVector Eye;
	FVector Way;
	const FBulletHit Aim = FindAim(Eye, Way);
	const bool bBlind = Hasan->Cover->IsBlind();
	const FVector Target = Eye + Way * (bBlind ? FMath::Max(static_cast<double>(Aim.Distance), BlindDistance) : static_cast<double>(Aim.Distance));
	const FTransform& Place = GunMesh->GetComponentTransform();
	const bool bSilenced = HasPart(Slot, EGunPart::Silencer);
	const FVector Muzzle = Place.TransformPosition(Gun.Muzzle + FVector(bSilenced ? UGunPartsComponent::SilencerLength : 0.0, 0.0, 0.0));
	const FVector Barrel = Place.TransformVectorNoScale(FVector(1.0, 0.0, 0.0));

	// Something right in front of the barrel (or the barrel in a wall): aim along the barrel instead of backwards
	FVector ToTarget = (Target - Muzzle).GetSafeNormal();
	if (FVector::DotProduct(ToTarget, Barrel) < 0.7)
	{
		ToTarget = Barrel;
	}

	if (Gun.Kind == EGunKind::Spray)
	{
		Spray(Muzzle, ToTarget);
		return;
	}
	OpenWindow(ToTarget);
	const double Opening = FMath::DegreesToRadians(GetSpread() + (Ride.IsValid() ? 0.7f : 0.f) + (bBlind ? 4.5f : 0.f));
	const FVector Right = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), ToTarget).GetSafeNormal();
	const FVector Above = FVector::CrossProduct(ToTarget, Right);
	if (Gun.Kind == EGunKind::Rocket)
	{
		FireRocket(Muzzle, ToTarget);
	}
	for (int32 Pellet = 0; Pellet < Gun.Pellets && Gun.Kind == EGunKind::Bullets; ++Pellet)
	{
		const double Angle = FMath::FRandRange(0.0, 6.2831853);
		const double Out = Opening * FMath::Sqrt(FMath::FRandRange(0.0, 1.0));
		FireBullet(Muzzle, (ToTarget + (Right * FMath::Cos(Angle) + Above * FMath::Sin(Angle)) * Out).GetSafeNormal(), Gun.Range, Gun.Pellets == 1 || Pellet % 3 == 0);
	}

	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		Effects->AddMuzzleFlash(Muzzle, Barrel, (Gun.bShells ? 1.5f : Gun.Hold.bLong ? 1.15f : 0.85f) * (bSilenced ? 0.3f : 1.f));
		if (!Gun.bShells && Gun.Kind == EGunKind::Bullets)
		{
			Effects->AddCasing(Place.TransformPosition(Gun.Ejection), Place.TransformVectorNoScale(FVector(-0.25, 0.85, 0.55)), Hasan->GetVelocity(), FLinearColor(0.55f, 0.33f, 0.09f), Gun.Hold.bLong ? 1.9f : 1.4f);
		}
	}
	Play(Gun.Sound, bSilenced ? SilencedVolume : 1.f, bSilenced);
	AStreetPeople::Report(GetWorld(), EStreetNoise::Shot, Muzzle, Hasan, bSilenced ? SilencedReach : 1.f);
	if (bHeardGlass || bHeardMetal)
	{
		Play(bHeardGlass ? EGunSound::HitGlass : EGunSound::HitMetal);
		bHeardGlass = bHeardMetal = false;
	}
	bHeardGround = false;

	SinceShot = 0.f;
	bPumped = false;
	KeepRaised = KeepRaisedTime;
	KickBack = FMath::Min(KickBack + Gun.Kick, Gun.Kick * 1.6f);
	KickUp = FMath::Min(KickUp + Gun.Kick * 1.5f, Gun.Kick * 2.4f);
	Bloom = FMath::Min(Bloom + Gun.Bloom, 2.2f);
	AHasanCharacter::Rumble(GetWorld(), Gun.bShells ? 0.8f : Gun.Hold.bLong ? 0.4f : 0.3f, Gun.bShells ? 0.2f : 0.09f);
	RecoilUp += Gun.Recoil * FMath::FRandRange(0.85f, 1.15f);
	RecoilSide += Gun.Recoil * FMath::FRandRange(-0.4f, 0.4f);
}

void UHasanWeaponsComponent::Spray(const FVector& Nozzle, const FVector& Way)
{
	if (ASprayCloud* Cloud = ASprayCloud::Get(GetWorld()))
	{
		Cloud->Puff(*Hasan, Nozzle, Way, SprayInk);
	}
	SinceShot = 0.f;
	KeepRaised = 0.4f;
}

void UHasanWeaponsComponent::ShowInk()
{
	const FAutoModel& Can = AutoModels::Weapon(SpraySlot - 1);
	for (int32 Section = 0; Section < Can.NumSections; ++Section)
	{
		if (Can.Sections[Section].Color == AutoModels::SprayLabelColor)
		{
			AutoModels::Paint(GunMesh, Section, ASprayCloud::GetInk(SprayInk).Color);
		}
	}
}

void UHasanWeaponsComponent::Throw()
{
	const FGunData& Gun = DataOf(Slot);
	FVector Eye;
	FVector Way;
	const FBulletHit Aim = FindAim(Eye, Way);
	FVector From = Body->GetRightPalm();
	// The hand can be behind a wall that he stands at. Then it drops at his feet
	const FVector Chest = Hasan->GetActorLocation() + FVector(0.0, 0.0, 45.0);
	const FBulletHit Wall = Trace(GetWorld(), Chest, From, GetOwner());
	if (Wall.bHit)
	{
		From = Wall.Point + Wall.Normal * 6.0;
	}
	const FVector Speed = AExplosive::FindThrow(From, Eye + Way * Aim.Distance, ThrowSpeed) + Hasan->GetVelocity() * 0.5;
	AExplosive::Launch(GetWorld(), Gun.Bomb, From, Speed, GetOwner());
	Play(EGunSound::Throw);
	SinceShot = 0.f;
}

void UHasanWeaponsComponent::FireRocket(const FVector& Muzzle, const FVector& Way)
{
	// Never start behind something: with the tube through a wall it goes off right there
	const FVector Shoulder = Muzzle - Way * 70.0;
	const FBulletHit Wall = Trace(GetWorld(), Shoulder, Muzzle, GetOwner());
	AExplosive::Launch(GetWorld(), EExplosiveKind::Rocket, Wall.bHit ? Wall.Point - Way * 15.0 : Muzzle, Way * 1800.0, GetOwner());
	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		const FVector Back = Muzzle - Way * 105.0;
		for (int32 Puff = 0; Puff < 6; ++Puff)
		{
			Effects->AddTrail(Back - Way * (18.0 * Puff), -Way * (3.0 + 0.6 * Puff));
		}
		Effects->AddMuzzleFlash(Back, -Way, 2.f);
	}
}

void UHasanWeaponsComponent::FireBullet(const FVector& Muzzle, const FVector& Way, float Range, bool bTracer)
{
	// The barrel can stick through a wall or a car door. The bullet cannot
	const FVector Shoulder = Muzzle - Way * (HasPart(Slot, EGunPart::Silencer) ? 60.0 + UGunPartsComponent::SilencerLength : 60.0);
	FVector From = Shoulder;
	FVector End = Muzzle + Way * Range;
	for (int32 Layer = 0; Layer < 3; ++Layer)
	{
		const FBulletHit Hit = Trace(GetWorld(), From, Muzzle + Way * Range, Ride.IsValid() ? static_cast<const AActor*>(Ride.Get()) : GetOwner());
		if (!Hit.bHit)
		{
			break;
		}
		if (!React(Hit, Way))
		{
			End = Hit.Point;
			break;
		}
		From = Hit.Point + Way * 1.0;
	}
	AStreetPeople::ReportBullet(GetWorld(), Muzzle, End, Hasan);
	if (bTracer)
	{
		if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
		{
			Effects->AddTracer(Muzzle, End);
		}
	}
}

FBulletHit UHasanWeaponsComponent::Trace(UWorld* World, const FVector& Start, const FVector& End, const AActor* Ignored)
{
	FBulletHit Best;
	Best.Distance = (End - Start).Size();

	// ---- Solid things: only their collision shapes. Cars and the demo street are looked at more closely below ----
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(Bullet), /*bTraceComplex*/ true, Ignored);
	for (TActorIterator<ADemoStreet> It(World); It; ++It)
	{
		TraceParams.AddIgnoredActor(*It);
	}
	for (TActorIterator<ACow> It(World); It; ++It)
	{
		TraceParams.AddIgnoredActor(*It);
	}
	for (TActorIterator<ACrate> It(World); It; ++It)
	{
		TraceParams.AddIgnoredActor(*It); // board by board, see below
	}
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	FHitResult Solid;
	if (World->LineTraceSingleByObjectType(Solid, Start, End, Objects, TraceParams))
	{
		Best.bHit = true;
		Best.Distance = Solid.Distance;
		Best.Point = Solid.ImpactPoint;
		Best.Normal = Solid.ImpactNormal;
		Best.Actor = Solid.GetActor();
		Best.Target = Solid.GetComponent();
		Best.Face = Solid.FaceIndex;
	}

	// ---- What you see is what you hit: the triangles of the models ----
	auto Look = [&](AActor* Actor, UProceduralMeshComponent* Mesh)
	{
		FModelHit Hit;
		if (Mesh && Mesh->IsVisible() && AutoModels::FindHit(Mesh, Start, End, Best.Distance, Hit))
		{
			Best.bHit = true;
			Best.Distance = Hit.Distance;
			Best.Point = Hit.Point;
			Best.Normal = Hit.Normal;
			Best.Actor = Actor;
			Best.Target = Mesh;
			Best.Section = Hit.Section;
			Best.Face = -1;
		}
	};
	for (TActorIterator<ADemoStreet> It(World); It; ++It)
	{
		for (UProceduralMeshComponent* Model : It->Models)
		{
			Look(*It, Model);
		}
	}
	const FVector Way = (End - Start).GetSafeNormal();
	for (TActorIterator<AHasanCar> It(World); It; ++It)
	{
		// Far away from the line? Then its triangles do not matter
		const FVector ToCar = It->GetActorLocation() - Start;
		const double Along = FMath::Clamp(FVector::DotProduct(ToCar, Way), 0.0, Best.Distance);
		if ((ToCar - Way * Along).Size() > 330.0)
		{
			continue;
		}
		TArray<UProceduralMeshComponent*> Meshes;
		It->GetVisibleMeshes(Meshes);
		for (UProceduralMeshComponent* Mesh : Meshes)
		{
			Look(*It, Mesh);
		}
	}
	for (TActorIterator<ACrate> It(World); It; ++It)
	{
		const FVector ToCrate = It->GetActorLocation() - Start;
		const double Along = FMath::Clamp(FVector::DotProduct(ToCrate, Way), 0.0, Best.Distance);
		if ((ToCrate - Way * Along).Size() < 90.0)
		{
			TArray<UProceduralMeshComponent*> Meshes;
			It->GetVisibleMeshes(Meshes);
			for (UProceduralMeshComponent* Mesh : Meshes)
			{
				Look(*It, Mesh);
			}
		}
	}
	for (TActorIterator<AHelicopter> It(World); It; ++It)
	{
		const FVector ToHeli = It->GetActorLocation() - Start;
		const double Along = FMath::Clamp(FVector::DotProduct(ToHeli, Way), 0.0, Best.Distance);
		if (*It != Ignored && (ToHeli - Way * Along).Size() < 720.0)
		{
			TArray<UProceduralMeshComponent*> Meshes;
			It->GetVisibleMeshes(Meshes);
			for (UProceduralMeshComponent* Mesh : Meshes)
			{
				Look(*It, Mesh);
			}
		}
	}
	// Somebody in his arm is not in the way of his own gun
	const bool bOverShoulder = Cast<AHasanCharacter>(Ignored) != nullptr;
	for (TActorIterator<ACitizen> It(World); It; ++It)
	{
		if (bOverShoulder && It->GetState() == ECitizenState::Held)
		{
			continue;
		}
		const FVector ToMiddle = It->GetMiddle() - Start;
		const double Along = FMath::Clamp(FVector::DotProduct(ToMiddle, Way), 0.0, Best.Distance);
		if (*It != Ignored && (ToMiddle - Way * Along).Size() < 125.0)
		{
			Look(*It, It->Body);
		}
	}
	for (TActorIterator<ACow> It(World); It; ++It)
	{
		const FVector ToMiddle = It->GetMiddle() - Start;
		const double Along = FMath::Clamp(FVector::DotProduct(ToMiddle, Way), 0.0, Best.Distance);
		if ((ToMiddle - Way * Along).Size() < 190.0)
		{
			Look(*It, It->Body);
		}
	}
	return Best;
}

namespace
{
	FSurfaceFinder& SurfaceFinder()
	{
		static FSurfaceFinder Finder;
		return Finder;
	}
}

void UHasanWeaponsComponent::SetSurfaceFinder(const FSurfaceFinder& Finder)
{
	SurfaceFinder() = Finder;
}

ESurfaceKind UHasanWeaponsComponent::FindSurface(const FBulletHit& Hit)
{
	ESurfaceKind Kind = ESurfaceKind::Stone;
	if (Hit.Actor && Hit.Actor->IsA<ACrate>())
	{
		return ESurfaceKind::Wood;
	}
	if (Hit.Actor && (Hit.Actor->IsA<ASpeedCamera>() || Hit.Actor->IsA<APetrolStation>() || Hit.Actor->IsA<AArmyTank>()))
	{
		return ESurfaceKind::Metal;
	}
	if (SurfaceFinder() && SurfaceFinder()(Hit, Kind))
	{
		return Kind;
	}
	if (const ADemoStreet* Street = Cast<ADemoStreet>(Hit.Actor))
	{
		return Street->FindSurface(Hit.Target, Hit.Section);
	}
	return Kind;
}

bool UHasanWeaponsComponent::React(const FBulletHit& Hit, const FVector& Way)
{
	const FGunData& Gun = DataOf(Slot);
	ACrashEffects* Effects = ACrashEffects::Get(GetWorld());
	const float Power = Gun.Power * (HasPart(Slot, EGunPart::Silencer) ? SilencedPower : 1.f);
	const FVector Bounce = (Way - Hit.Normal * (2.0 * FVector::DotProduct(Way, Hit.Normal))).GetSafeNormal();

	if (ACitizen* Somebody = Cast<ACitizen>(Hit.Actor))
	{
		FPersonHit Blow;
		Blow.Kind = Gun.Pellets > 1 ? EHitKind::Pellet : EHitKind::Bullet;
		Blow.Point = Hit.Point;
		Blow.Way = Way;
		Blow.Damage = Power * 100.f;
		Blow.Push = Gun.Pellets > 1 ? 130.f : Gun.Push * 0.09f;
		Blow.Range = static_cast<float>((Hit.Point - Hasan->GetActorLocation()).Size());
		Blow.By = Hasan;
		if (Somebody->IsUpright())
		{
			Hasan->Skills->Count(EHasanCount::Hits);
			Hasan->Skills->Practise(ESkill::Shooting, 0.012f / Gun.Pellets);
		}
		return Somebody->TakeHit(Blow);
	}
	if (ACow* Cow = Cast<ACow>(Hit.Actor))
	{
		Cow->TakeHit(Hit.Point, Way, Gun.Power * 100.f);
		return true;
	}
	if (AHasanCar* Car = Cast<AHasanCar>(Hit.Actor))
	{
		const ECarSurface Surface = Car->TakeBullet(Cast<UProceduralMeshComponent>(Hit.Target), Hit.Section, Hit.Point, Way, Gun.Push, Power);
		if (Surface == ECarSurface::Glass)
		{
			bHeardGlass = true;
			return true;
		}
		const bool bMetal = Surface == ECarSurface::Metal;
		if (AStreetFire* Fire = bMetal && FMath::FRand() < 0.3f ? AStreetFire::Find(GetWorld()) : nullptr)
		{
			Fire->Ignite(Hit.Point, 45.f, Hasan);
		}
		if (Effects && bMetal)
		{
			Effects->AddSparks(Hit.Point, (Bounce + Hit.Normal) * 0.5, FVector::ZeroVector, Gun.Pellets > 1 ? 2 : 7, 0.4f);
		}
		if (Surface != ECarSurface::Lamp)
		{
			UBulletMarksComponent::AddMark(Hit.Target, Hit.Point, Hit.Normal, bMetal, Gun.Pellets > 1 ? 0.55f : 0.8f);
		}
		bHeardMetal = true;
		return false;
	}

	if (AHelicopter* Heli = Cast<AHelicopter>(Hit.Actor))
	{
		Heli->TakeBullet(Hit.Point, Power);
		if (Effects)
		{
			Effects->AddSparks(Hit.Point, (Bounce + Hit.Normal) * 0.5, FVector::ZeroVector, Gun.Pellets > 1 ? 2 : 9, 0.9f);
		}
		UBulletMarksComponent::AddMark(Hit.Target, Hit.Point, Hit.Normal, /*bMetal*/ true, Gun.Pellets > 1 ? 0.55f : 0.8f);
		bHeardMetal = true;
		return false;
	}

	UPrimitiveComponent* Solid = Cast<UPrimitiveComponent>(Hit.Target);
	if (Solid && Solid->IsSimulatingPhysics())
	{
		Solid->AddImpulseAtLocation(Way * FMath::Min(Gun.Push, 1500.f), Hit.Point);
		if (Effects)
		{
			Effects->AddSparks(Hit.Point, Bounce, FVector::ZeroVector, 5, 0.4f);
		}
		return false;
	}

	// ---- What is it made of? ----
	const ESurfaceKind Kind = FindSurface(Hit);
	const bool bPellet = Gun.Pellets > 1;
	if (Effects)
	{
		const FVector Out = Bounce * 0.35 + Hit.Normal;
		switch (Kind)
		{
		case ESurfaceKind::Metal:
			Effects->AddSparks(Hit.Point, (Bounce + Hit.Normal) * 0.5, FVector::ZeroVector, bPellet ? 2 : 10, 0.6f);
			break;
		case ESurfaceKind::Wood:
			Effects->AddChips(Hit.Point, Out, FVector::ZeroVector, FLinearColor(0.42f, 0.27f, 0.13f), bPellet ? 2 : 7, 1.7f);
			Effects->AddDust(Hit.Point + Hit.Normal * 4.0, Hit.Normal, 5.f);
			break;
		case ESurfaceKind::Glass:
			Effects->AddChips(Hit.Point, Out, FVector::ZeroVector, FLinearColor(0.45f, 0.58f, 0.60f), bPellet ? 3 : 11, 1.1f);
			break;
		case ESurfaceKind::Soil:
			Effects->AddChips(Hit.Point, Hit.Normal + Bounce * 0.15, FVector::ZeroVector, FLinearColor(0.055f, 0.036f, 0.02f), bPellet ? 3 : 12, 1.5f);
			Effects->AddDust(Hit.Point + Hit.Normal * 6.0, Hit.Normal, bPellet ? 9.f : 17.f);
			break;
		case ESurfaceKind::Water:
			Effects->AddTrail(Hit.Point + Hit.Normal * 5.0, Hit.Normal);
			break;
		default:
			Effects->AddDust(Hit.Point + Hit.Normal * 4.0, Hit.Normal, bPellet ? 7.f : 11.f);
			Effects->AddSparks(Hit.Point, (Bounce + Hit.Normal) * 0.5, FVector::ZeroVector, bPellet ? 1 : 3, 0.4f);
			break;
		}
	}
	if (!bHeardGround)
	{
		// One sound for all the pellets of a shot, there where it hits
		bHeardGround = true;
		static const EGunSound Sounds[] = { EGunSound::HitStone, EGunSound::HitMetal, EGunSound::HitWood, EGunSound::HitGlass, EGunSound::HitSoil, EGunSound::HitSoil };
		PlayAt(GetWorld(), Sounds[static_cast<int32>(Kind)], Hit.Point, 0.8f);
		const bool bFlat = FVector::DotProduct(Way, Hit.Normal) > -0.6;
		if (!bPellet && (Kind == ESurfaceKind::Metal || Kind == ESurfaceKind::Stone) && FMath::FRand() < (bFlat ? 0.5f : 0.12f))
		{
			PlayAt(GetWorld(), EGunSound::Ricochet, Hit.Point, 0.6f);
		}
	}
	if (Kind == ESurfaceKind::Water)
	{
		return false;
	}
	if (AStreetFire* Fire = AStreetFire::Find(GetWorld()))
	{
		Fire->Ignite(Hit.Point, 12.f, Hasan);
	}
	if (Hit.Actor && Hit.Actor->IsA<AExplosive>())
	{
		return false;
	}
	// One set of holes for the whole street, not one for every wall
	USceneComponent* Wall = Hit.Section >= 0 || !Hit.Actor ? Hit.Target : Hit.Actor->GetRootComponent();
	const float MarkSize = Kind == ESurfaceKind::Soil ? 1.5f : Kind == ESurfaceKind::Glass ? 1.3f : Kind == ESurfaceKind::Stone ? 1.1f : 0.8f;
	UBulletMarksComponent::AddMark(Wall, Hit.Point, Hit.Normal, Kind == ESurfaceKind::Metal || Kind == ESurfaceKind::Glass, MarkSize * (bPellet ? 0.65f : 1.f));
	if (ACrate* Crate = Cast<ACrate>(Hit.Actor))
	{
		Crate->TakeBullet(Cast<UProceduralMeshComponent>(Hit.Target), Hit.Point, Way, Power);
	}
	if (ASpeedCamera* Camera = Cast<ASpeedCamera>(Hit.Actor))
	{
		Camera->TakeHit(Hit.Point, Power);
	}
	if (APetrolStation* Station = Cast<APetrolStation>(Hit.Actor))
	{
		Station->TakeHit(Hit.Point, Power, GetOwner());
	}
	return false;
}

// ---------------------------------------------------------------------------------------------
// Sound: a few voices that are always on, and silent when nobody shoots
// ---------------------------------------------------------------------------------------------

void UHasanWeaponsComponent::PrepareVoices()
{
	while (Voices.Num() < NumVoices)
	{
		USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
		Wave->SetSampleRate(GunSounds::SampleRate);
		Wave->NumChannels = 1;
		Wave->Duration = INDEFINITELY_LOOPING_DURATION;
		Wave->SoundGroup = SOUNDGROUP_Effects;
		Wave->bLooping = false;
		Wave->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;

		UAudioComponent* Voice = NewObject<UAudioComponent>(GetOwner());
		Voice->SetupAttachment(GetOwner()->GetRootComponent());
		Voice->bAutoActivate = false;
		Voice->bAllowSpatialization = false;
		Voice->SetSound(Wave);
		Voice->RegisterComponent();
		Voice->Play();
		Waves.Add(Wave);
		Voices.Add(Voice);
	}
}

void UHasanWeaponsComponent::PlayAt(UWorld* World, EGunSound Sound, const FVector& Location, float Volume)
{
	for (TActorIterator<AHasanCharacter> It(World); It; ++It)
	{
		const double Far = (It->GetActorLocation() - Location).Size();
		It->Weapons->PrepareVoices();
		It->Weapons->Play(Sound, static_cast<float>(FMath::Clamp(1.15 - Far / 9000.0, 0.12, 1.0)) * Volume);
		return;
	}
}

void UHasanWeaponsComponent::Play(EGunSound Sound, float Volume, bool bMuffled)
{
	if (Voices.Num() == 0)
	{
		return;
	}
	NextVoice = (NextVoice + 1) % Voices.Num();
	const TArray<uint8>& Bytes = bMuffled ? GunSounds::GetMuffled(Sound, ++SoundVersion) : GunSounds::Get(Sound, ++SoundVersion);
	Voices[NextVoice]->SetVolumeMultiplier(Volume);
	Waves[NextVoice]->ResetAudio();
	Waves[NextVoice]->QueueAudio(Bytes.GetData(), Bytes.Num());
	if (!Voices[NextVoice]->IsPlaying())
	{
		Voices[NextVoice]->Play();
	}
}
