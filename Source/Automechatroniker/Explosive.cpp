// Grand Theft Automechatroniker

#include "Explosive.h"
#include "ArmyTank.h"
#include "Bank.h"
#include "AutoHud.h"
#include "AutoModel.h"
#include "CrashEffects.h"
#include "Crate.h"
#include "ImpoundYard.h"
#include "Laedeli.h"
#include "PetrolStation.h"
#include "SpeedCamera.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanEars.h"
#include "HasanWeapons.h"
#include "Helicopter.h"
#include "LoosePart.h"
#include "StreetFire.h"
#include "StreetBin.h"
#include "StreetPeople.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"

namespace
{
	constexpr double FallSpeed = 980.0;
	constexpr double RocketSpeed = 4200.0;
	/** Cars, people and loose parts closer than this feel the blast (cm) */
	constexpr double BlastRadius = 620.0;
	constexpr float GrenadeFuse = 2.4f;
	constexpr float FlashbangFuse = 1.5f;
	constexpr float RocketLife = 6.f;
	/** One step of the flight is never longer than this (s) */
	constexpr float FlightStep = 1.f / 60.f;

	/** Half the thickness, so that it lies on the ground and not in it (cm) */
	double RadiusOf(EExplosiveKind Kind)
	{
		return Kind == EExplosiveKind::Grenade ? 3.2 : 2.4;
	}
}

AExplosive::AExplosive()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	RootComponent = Mesh;
}

AExplosive* AExplosive::Launch(UWorld* World, EExplosiveKind Kind, const FVector& Location, const FVector& Velocity, AActor* Thrower)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AExplosive* Bomb = World->SpawnActor<AExplosive>(AExplosive::StaticClass(), Location, Velocity.Rotation(), Params);
	if (!Bomb)
	{
		return nullptr;
	}
	const int32 Models[] = { 4, 5, 6, 11 };
	AutoModels::Build(Bomb->Mesh, AutoModels::Weapon(Models[static_cast<int32>(Kind)]));
	Bomb->Kind = Kind;
	Bomb->Speed = Velocity;
	Bomb->ThrownBy = Thrower;
	Bomb->SpinAxis = FMath::VRand();
	Bomb->Spin = Kind == EExplosiveKind::Rocket ? 0.f : FMath::FRandRange(7.f, 13.f);
	Bomb->Fuse = Kind == EExplosiveKind::Grenade ? GrenadeFuse : Kind == EExplosiveKind::Flashbang ? FlashbangFuse : Kind == EExplosiveKind::Rocket ? RocketLife : -1.f;
	return Bomb;
}

FVector AExplosive::FindThrow(const FVector& From, const FVector& To, double MaxSpeed)
{
	const FVector Way = To - From;
	const double Far = FMath::Max(1.0, Way.Size2D());
	const double Throw = FMath::Clamp(1.25 * FMath::Sqrt(FallSpeed * (Far + FMath::Max(0.0, Way.Z) * 2.0)), 600.0, MaxSpeed);
	const double Square = Throw * Throw;
	const double Root = Square * Square - FallSpeed * (FallSpeed * Far * Far + 2.0 * Way.Z * Square);
	// Too far for him: then as far as he can
	const double Slope = Root > 0.0 ? (Square - FMath::Sqrt(Root)) / (FallSpeed * Far) : 0.9;
	const FVector Flat = Way.GetSafeNormal2D();
	return (Flat + FVector(0.0, 0.0, Slope)).GetSafeNormal() * Throw;
}

void AExplosive::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bGone)
	{
		return;
	}
	Age += DeltaSeconds;

	float Left = DeltaSeconds;
	while (Left > 0.f && !bResting && !bStuck && !bGone)
	{
		const float Step = FMath::Min(Left, FlightStep);
		Fly(Step);
		Left -= Step;
	}
	if (bGone)
	{
		return;
	}
	if (Fuse >= 0.f)
	{
		Fuse -= DeltaSeconds;
		if (Fuse < 0.f)
		{
			GoOff();
			return;
		}
	}
	if (GetActorLocation().Z < -20000.0)
	{
		bGone = true;
		Destroy();
	}
}

void AExplosive::Fly(float DeltaSeconds)
{
	const FVector From = GetActorLocation();
	const bool bRocket = Kind == EExplosiveKind::Rocket;
	if (bRocket)
	{
		Speed += Speed.GetSafeNormal() * (FMath::Max(0.0, RocketSpeed - Speed.Size()) * FMath::Min(1.0, 5.0 * DeltaSeconds));
	}
	const FVector Before = Speed;
	if (!bRocket)
	{
		Speed.Z -= FallSpeed * DeltaSeconds;
	}
	const FVector Move = (Before + Speed) * (0.5 * DeltaSeconds);
	const FVector Way = Move.GetSafeNormal();
	const double Radius = RadiusOf(Kind);
	const FBulletHit Hit = UHasanWeaponsComponent::Trace(GetWorld(), From, From + Move + Way * Radius, ThrownBy);

	if (!Hit.bHit)
	{
		FQuat Turn = GetActorQuat();
		if (Spin != 0.f)
		{
			Turn = FQuat(SpinAxis, Spin * DeltaSeconds) * Turn;
		}
		SetActorLocationAndRotation(From + Move, Turn);
		if (bRocket && Age > NextTrail)
		{
			NextTrail = Age + 0.018f;
			if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
			{
				Effects->AddTrail(GetActorLocation() - Way * 38.0, -Way);
				Effects->AddFlame(GetActorLocation() - Way * 40.0, FVector::ZeroVector, 7.f);
			}
		}
		return;
	}

	if (bRocket)
	{
		SetActorLocation(Hit.Point - Way * 12.0);
		GoOff();
		return;
	}

	if (Kind == EExplosiveKind::Sticky)
	{
		// Flat on the surface, and it goes where that goes: a door, a moving car
		const FVector Side = FMath::Abs(Hit.Normal.Z) > 0.8 ? FVector(1.0, 0.0, 0.0) : FVector(0.0, 0.0, 1.0);
		const FQuat Flat = FRotationMatrix::MakeFromZX(Hit.Normal, FVector::CrossProduct(Hit.Normal, Side)).ToQuat();
		SetActorLocationAndRotation(Hit.Point + Hit.Normal * Radius, Flat);
		if (Hit.Target)
		{
			AttachToComponent(Hit.Target, FAttachmentTransformRules::KeepWorldTransform);
		}
		bStuck = true;
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Beep, Hit.Point);
		return;
	}

	// ---- Bounces, and rolls to a stop ----
	const double Into = FVector::DotProduct(Speed, Hit.Normal);
	const FVector Along = Speed - Hit.Normal * Into;
	SetActorLocation(Hit.Point + Hit.Normal * (Radius + 0.1));
	// It is no ball: every bounce and every bit of rolling costs a lot of speed
	const bool bRolling = Into > -90.0;
	Speed = Along * (bRolling ? FMath::Exp(-3.2 * DeltaSeconds) : 0.5) - Hit.Normal * (Into * 0.32);
	SpinAxis = FVector::CrossProduct(Hit.Normal, Along).GetSafeNormal();
	Spin = static_cast<float>(FMath::Min(25.0, Along.Size() / 14.0));
	if (Into < -90.0)
	{
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Bounce, Hit.Point);
	}
	if (Speed.Size() < 55.0 && Hit.Normal.Z > 0.6)
	{
		bResting = true;
	}
}

void AExplosive::GoOff()
{
	if (bGone)
	{
		return;
	}
	bGone = true;
	if (Kind == EExplosiveKind::Flashbang)
	{
		Dazzle();
	}
	else
	{
		Explode(GetWorld(), GetActorLocation(), Kind == EExplosiveKind::Grenade ? 1.f : 1.15f, this);
	}
	Destroy();
}

void AExplosive::Dazzle()
{
	const FVector Here = GetActorLocation() + FVector(0.0, 0.0, 6.0);
	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		Effects->AddFlashbang(Here);
	}
	for (TActorIterator<AHasanCharacter> It(GetWorld()); It; ++It)
	{
		It->Ears->Stun(static_cast<float>(FMath::Clamp(1.3 - (It->GetActorLocation() - Here).Size() / 1000.0, 0.0, 1.0)));
	}
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Flashbang, Here);

	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	AAutoHud* Hud = Player ? Player->GetHUD<AAutoHud>() : nullptr;
	if (!Hud || !Player->PlayerCameraManager)
	{
		return;
	}
	// How much of it reaches the player's eyes: near, in sight, and in front of the camera
	const FVector Eye = Player->PlayerCameraManager->GetCameraLocation();
	const FVector ToBang = Here - Eye;
	const double Far = ToBang.Size();
	const bool bBehindSomething = UHasanWeaponsComponent::Trace(GetWorld(), Eye, Here - ToBang.GetSafeNormal() * 15.0, Player->GetPawn()).bHit;
	const double Facing = FVector::DotProduct(ToBang.GetSafeNormal(), Player->GetControlRotation().Vector());
	const double Near = FMath::Clamp(1.35 - Far / 2200.0, 0.0, 1.0);
	const float Blinded = static_cast<float>(Near * (bBehindSomething ? 0.12 : FMath::Clamp(0.65 + 0.6 * Facing, 0.25, 1.0)));
	Hud->Blind(Blinded);
	if (Blinded > 0.35f)
	{
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Ringing, Eye);
	}
}

int32 AExplosive::CountStickies(UWorld* World)
{
	int32 Count = 0;
	for (TActorIterator<AExplosive> It(World); It; ++It)
	{
		Count += It->Kind == EExplosiveKind::Sticky && !It->bGone && It->Fuse < 0.f ? 1 : 0;
	}
	return Count;
}

int32 AExplosive::SetOffStickies(UWorld* World)
{
	int32 Count = 0;
	for (TActorIterator<AExplosive> It(World); It; ++It)
	{
		if (It->Kind == EExplosiveKind::Sticky && It->bStuck && !It->bGone && It->Fuse < 0.f)
		{
			It->Fuse = 0.12f + 0.14f * Count; // one after the other sounds better, and is easier for the computer
			++Count;
		}
	}
	return Count;
}

void AExplosive::Explode(UWorld* World, const FVector& Location, float Power, AActor* Source)
{
	if (!World)
	{
		return;
	}
	if (ACrashEffects* Effects = ACrashEffects::Get(World))
	{
		Effects->AddExplosion(Location, Power);
	}
	UHasanWeaponsComponent::PlayAt(World, EGunSound::Explosion, Location);

	for (TActorIterator<AHasanCar> It(World); It; ++It)
	{
		if (*It != Source)
		{
			It->TakeBlast(Location, Power, BlastRadius);
		}
	}

	for (TActorIterator<AHelicopter> It(World); It; ++It)
	{
		if (*It != Source)
		{
			It->TakeBlast(Location, Power, BlastRadius);
		}
	}

	for (TActorIterator<AArmyTank> It(World); It; ++It)
	{
		if (*It != Source)
		{
			It->TakeBlast(Location, Power, BlastRadius);
		}
	}

	for (TActorIterator<AStreetBin> It(World); It; ++It)
	{
		It->TakeBlast(Location, Power, BlastRadius);
	}

	auto PushOf = [&Location, Power](const FVector& Place, FVector& OutAway)
	{
		OutAway = (Place - Location).GetSafeNormal();
		return Power * FMath::Clamp(1.0 - (Place - Location).Size() / BlastRadius, 0.0, 1.0);
	};
	TArray<ACrate*> Crates;
	for (TActorIterator<ACrate> It(World); It; ++It)
	{
		Crates.Add(*It);
	}
	for (ACrate* Crate : Crates)
	{
		FVector Away;
		const double Push = PushOf(Crate->GetActorLocation(), Away);
		if (Push > 0.3)
		{
			Crate->FallApart(Away * (900.0 * Push) + FVector(0.0, 0.0, 250.0 * Push));
		}
	}
	for (TActorIterator<AImpoundYard> It(World); It; ++It)
	{
		FVector Away;
		const double Push = PushOf(It->GetGatePlace(), Away);
		It->TakeBlast(Away, Push);
	}
	for (TActorIterator<ALaedeli> It(World); It; ++It)
	{
		It->TakeBlast(Location, Power);
	}
	for (TActorIterator<APetrolStation> It(World); It; ++It)
	{
		It->TakeBlast(Location, Power);
	}
	for (TActorIterator<ABank> It(World); It; ++It)
	{
		It->TakeBlast(Location, Power);
	}
	for (TActorIterator<ASpeedCamera> It(World); It; ++It)
	{
		FVector Away;
		const double Push = PushOf(It->GetActorLocation() + FVector(0.0, 0.0, 70.0), Away);
		if (Push > 0.35)
		{
			It->KnockOver(Away * (900.0 * Push) + FVector(0.0, 0.0, 200.0 * Push));
		}
	}
	for (TActorIterator<ALoosePart> It(World); It; ++It)
	{
		FVector Away;
		const double Push = PushOf(It->GetActorLocation(), Away);
		UPrimitiveComponent* Box = Cast<UPrimitiveComponent>(It->GetRootComponent());
		if (Push > 0.0 && Box && Box->IsSimulatingPhysics())
		{
			Box->AddImpulse(Away * (900.0 * Push) + FVector(0.0, 0.0, 500.0 * Push), NAME_None, /*bVelChange*/ true);
		}
	}
	for (TActorIterator<AHasanCharacter> It(World); It; ++It)
	{
		FVector Away;
		const double Push = PushOf(It->GetActorLocation(), Away);
		It->TakeBlast(Away, static_cast<float>(Push));
		It->ShakeCamera(static_cast<float>(FMath::Clamp(1.2 - (It->GetActorLocation() - Location).Size() / 3500.0, 0.0, 1.0)) * Power);
		It->Ears->Stun(Power * static_cast<float>(FMath::Clamp(1.25 - (It->GetActorLocation() - Location).Size() / 1100.0, 0.0, 1.0)));
	}
	AStreetPeople::ReportBlast(World, Location, Power, BlastRadius, Source && Source->IsA<AArmyTank>());
	if (AStreetFire* Fire = AStreetFire::Find(World))
	{
		Fire->Ignite(Location, 330.f * Power, Source);
	}
	// Other bombs nearby go off too, a moment later
	for (TActorIterator<AExplosive> It(World); It; ++It)
	{
		if (*It != Source && !It->bGone && It->Kind != EExplosiveKind::Rocket && (It->GetActorLocation() - Location).Size() < 320.0 && (It->Fuse < 0.f || It->Fuse > 0.25f))
		{
			It->Fuse = FMath::FRandRange(0.08f, 0.25f);
		}
	}
}
