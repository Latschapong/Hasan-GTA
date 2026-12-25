// Grand Theft Automechatroniker

#include "Throwable.h"
#include "AutoModel.h"
#include "Citizen.h"
#include "CrashEffects.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanWeapons.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"

namespace
{
	struct FThrowableData
	{
		float Damage;
		float Push;
		/** Half the thickness, and how high its middle is when it lies on its side or stands (cm) */
		double Radius;
		bool bBreaks;
		bool bHeavy;
	};
	const FThrowableData Throwables[] = {
		{ 20.f, 160.f, 3.3, true, false },
		{ 38.f, 330.f, 3.4, false, true },
		{ 12.f, 210.f, 15.0, false, false }
	};
	static_assert(UE_ARRAY_COUNT(Throwables) == static_cast<int32>(EThrowable::Num));
	constexpr double ThingGravity = 980.0;
	/** The cone stands: from its middle to the ground (cm) */
	constexpr double ConeHeight = 40.5;
}

AThrowable::AThrowable()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	RootComponent = Mesh;
}

AThrowable* AThrowable::Place(UWorld* World, EThrowable Kind, const FVector& Ground, float Yaw)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FThrowableData& Data = Throwables[static_cast<int32>(Kind)];
	const bool bStands = Kind == EThrowable::Cone;
	// Bottles and bricks lie on their side
	const FRotator Turn(bStands ? 0.f : 90.f, Yaw, 0.f);
	AThrowable* Thing = World->SpawnActor<AThrowable>(AThrowable::StaticClass(), Ground + FVector(0.0, 0.0, bStands ? ConeHeight : Data.Radius), Turn, Params);
	if (Thing)
	{
		Thing->Kind = Kind;
		AutoModels::Build(Thing->Mesh, AutoModels::Throwable(static_cast<int32>(Kind)));
	}
	return Thing;
}

AThrowable* AThrowable::FindNear(UWorld* World, const FVector& Location, double Distance)
{
	AThrowable* Best = nullptr;
	double Nearest = Distance;
	for (TActorIterator<AThrowable> It(World); It; ++It)
	{
		const double Far = (It->GetActorLocation() - Location).Size();
		if (It->IsLying() && !It->IsActorBeingDestroyed() && Far < Nearest)
		{
			Nearest = Far;
			Best = *It;
		}
	}
	return Best;
}

void AThrowable::PickUp(USceneComponent* Hand)
{
	State = EState::Held;
	SetActorTickEnabled(false);
	AttachToComponent(Hand, FAttachmentTransformRules::KeepWorldTransform);
}

void AThrowable::Throw(const FVector& Velocity, AActor* By)
{
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	State = EState::Flying;
	bDangerous = true;
	ThrownBy = By;
	Speed = Velocity;
	SpinAxis = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), Velocity).GetSafeNormal();
	Spin = Kind == EThrowable::Cone ? 7.f : 14.f;
	SetActorTickEnabled(true);
}

void AThrowable::Drop()
{
	Throw(FVector(0.0, 0.0, 20.0), nullptr);
	bDangerous = false;
	Spin = 2.f;
}

void AThrowable::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	float Left = DeltaSeconds;
	while (Left > 0.f && State == EState::Flying && !IsActorBeingDestroyed())
	{
		const float Step = FMath::Min(Left, 1.f / 60.f);
		Fly(Step);
		Left -= Step;
	}
}

void AThrowable::Fly(float DeltaSeconds)
{
	const FThrowableData& Data = Throwables[static_cast<int32>(Kind)];
	const FVector From = GetActorLocation();
	const FVector Before = Speed;
	Speed.Z -= ThingGravity * DeltaSeconds;
	const FVector Move = (Before + Speed) * (0.5 * DeltaSeconds);
	const FVector Way = Move.GetSafeNormal();
	const FVector To = From + Move + Way * Data.Radius;

	FPersonHit Blow;
	Blow.Kind = EHitKind::Thrown;
	Blow.Way = Way;
	Blow.Damage = Data.Damage * static_cast<float>(FMath::Clamp(Speed.Size() / 1100.0, 0.25, 1.3));
	Blow.Push = Data.Push;
	Blow.bHeavy = Data.bHeavy && Speed.Size() > 900.0;
	Blow.By = ThrownBy.Get();

	// ---- Hasan is no model that a line can hit: is he near this bit of the way? ----
	for (TActorIterator<AHasanCharacter> It(GetWorld()); It && bDangerous; ++It)
	{
		const FVector Miss = To - It->GetActorLocation();
		if (*It != ThrownBy.Get() && Miss.Size2D() < 30.0 + Data.Radius && FMath::Abs(Miss.Z) < 92.0)
		{
			bDangerous = false;
			Blow.Point = To;
			if (It->TakeHit(Blow))
			{
				if (Data.bBreaks)
				{
					Break(-Way);
					return;
				}
				Speed = -Speed * 0.15;
			}
			return;
		}
	}

	const FBulletHit Hit = UHasanWeaponsComponent::Trace(GetWorld(), From, To, ThrownBy.Get());
	if (!Hit.bHit)
	{
		SetActorLocationAndRotation(From + Move, FQuat(SpinAxis, Spin * DeltaSeconds) * GetActorQuat());
		if (From.Z < -20000.0)
		{
			Destroy();
		}
		return;
	}
	SetActorLocation(Hit.Point + Hit.Normal * (Data.Radius + 0.1));

	if (ACitizen* Somebody = Cast<ACitizen>(Hit.Actor))
	{
		if (bDangerous)
		{
			bDangerous = false;
			Blow.Point = Hit.Point;
			Somebody->TakeHit(Blow);
			UHasanWeaponsComponent::PlayAt(GetWorld(), Data.bHeavy ? EGunSound::PunchHeavy : EGunSound::Punch, Hit.Point);
			AStreetPeople::Report(GetWorld(), EStreetNoise::Fight, Hit.Point, ThrownBy.Get());
		}
	}
	else if (AHasanCar* Car = Cast<AHasanCar>(Hit.Actor))
	{
		// A brick through the window
		if (Data.bHeavy && bDangerous)
		{
			Car->TakeBullet(Cast<UProceduralMeshComponent>(Hit.Target), Hit.Section, Hit.Point, Way, 5000.f, 1.f);
		}
		bDangerous = false;
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitMetal, Hit.Point);
	}
	if (Data.bBreaks && Speed.Size() > 330.0)
	{
		Break(Hit.Normal);
		return;
	}

	// ---- Bounces, and comes to rest ----
	const double Into = FVector::DotProduct(Speed, Hit.Normal);
	const FVector Along = Speed - Hit.Normal * Into;
	const bool bRolling = Into > -90.0;
	Speed = Along * (bRolling ? FMath::Exp(-5.0 * DeltaSeconds) : 0.5) - Hit.Normal * (Into * 0.28);
	Spin *= bRolling ? 0.9f : 0.6f;
	if (Into < -110.0)
	{
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Bounce, Hit.Point);
	}
	if (Speed.Size() < 60.0 && Hit.Normal.Z > 0.6)
	{
		// Flat on the ground, whichever way it was turning
		const FThrowableData& Lying = Throwables[static_cast<int32>(Kind)];
		const bool bStands = Kind == EThrowable::Cone && GetActorQuat().RotateVector(FVector(0.0, 0.0, 1.0)).Z > 0.6;
		SetActorLocationAndRotation(Hit.Point + Hit.Normal * (bStands ? ConeHeight : Lying.Radius), FRotator(bStands ? 0.0 : 90.0, GetActorRotation().Yaw, 0.0).Quaternion());
		State = EState::Lying;
		bDangerous = false;
		SetActorTickEnabled(false);
	}
}

void AThrowable::Break(const FVector& Way)
{
	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		Effects->AddChips(GetActorLocation(), Way, Speed * 0.12, FLinearColor(0.09f, 0.035f, 0.012f), 16, 1.1f);
		Effects->AddChips(GetActorLocation(), Way, FVector::ZeroVector, FLinearColor(0.6f, 0.55f, 0.42f), 4, 0.8f);
	}
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitGlass, GetActorLocation());
	Destroy();
}
