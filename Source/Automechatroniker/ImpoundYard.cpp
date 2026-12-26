// Grand Theft Automechatroniker

#include "ImpoundYard.h"
#include "AutoModel.h"
#include "Automechatroniker.h"
#include "Citizen.h"
#include "CrashEffects.h"
#include "GameClock.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "LoosePart.h"
#include "PersonModels.h"
#include "Police.h"
#include "StreetPeople.h"
#include "UsePlace.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/ImpoundGate.inl"
#include "ModelData/ImpoundYard.inl"

namespace
{
	// The same numbers as in Tools/Blender/yard.py, with Y to the right
	constexpr double YardHalfX = 950.0;
	constexpr double YardHalfY = 1000.0;
	constexpr double YardFence = 220.0;
	constexpr double YardGateLow = -60.0;
	constexpr double YardGateHigh = 500.0;
	constexpr double YardGateWide = YardGateHigh - YardGateLow;
	const FVector YardGateMiddle(YardHalfX - 16.0, 0.5 * (YardGateLow + YardGateHigh), 0.0);
	const FVector YardLock(YardHalfX + 28.0, -94.0, 124.0);
	const FVector YardWindow(YardHalfX + 30.0, 650.0, 0.0);
	const FVector YardGuardPlace(YardHalfX + 75.0, 865.0, 0.0);
	const FVector YardHut(830.0, 680.0, 135.0);
	const FVector YardHutHalf(130.0, 160.0, 135.0);
	/** The five places along the back */
	constexpr double YardPlaceX = -680.0;
	constexpr double YardPlaces[] = { 650.0, 350.0, 50.0, -250.0, -550.0 };
	constexpr int32 HasansYardPlace = 2;

	constexpr double YardGuardComes = 7000.0;
	constexpr float YardAlarmLength = 22.f;
	/** Faster than this (cm/s) a car goes through the gate */
	constexpr double YardGateHolds = 520.0;
}

AImpoundYard::AImpoundYard()
{
	PrimaryActorTick.bCanEverTick = true;

	Yard = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Yard"));
	RootComponent = Yard;
	Yard->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Gate = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Gate"));
	Gate->SetupAttachment(RootComponent);
	Gate->SetRelativeLocation(YardGateMiddle);
	Gate->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	GateBox = CreateDefaultSubobject<UBoxComponent>(TEXT("GateBox"));
	GateBox->SetupAttachment(Gate);
	GateBox->SetRelativeLocation(FVector(0.0, 0.0, 106.0));
	GateBox->InitBoxExtent(FVector(5.0, 0.5 * YardGateWide, 106.0));
	GateBox->SetCollisionProfileName(TEXT("BlockAll"));
	GateBox->SetGenerateOverlapEvents(false);
	GateBox->SetCanEverAffectNavigation(false);

	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(RootComponent);
	Lamp->SetRelativeLocation(FVector(-700.0, -764.0, 560.0));
	Lamp->SetLightColor(FLinearColor(1.f, 0.82f, 0.55f));
	Lamp->SetAttenuationRadius(1900.f);
	Lamp->SetCastShadows(false);
	Lamp->SetIntensity(0.f);

	AlarmLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("AlarmLight"));
	AlarmLight->SetupAttachment(RootComponent);
	AlarmLight->SetRelativeLocation(FVector(YardHalfX + 60.0, 500.0, 300.0));
	AlarmLight->SetLightColor(FLinearColor(1.f, 0.05f, 0.02f));
	AlarmLight->SetAttenuationRadius(1500.f);
	AlarmLight->SetCastShadows(false);
	AlarmLight->SetIntensity(0.f);
}

AImpoundYard* AImpoundYard::Put(UWorld* World, const FVector& Ground, float Yaw)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<AImpoundYard>(AImpoundYard::StaticClass(), Ground, FRotator(0.0, Yaw, 0.0), Params);
}

AImpoundYard* AImpoundYard::Find(const UWorld* World, const FVector& Near)
{
	AImpoundYard* Best = nullptr;
	for (TActorIterator<AImpoundYard> It(World); It; ++It)
	{
		if (!Best || (It->GetActorLocation() - Near).SizeSquared() < (Best->GetActorLocation() - Near).SizeSquared())
		{
			Best = *It;
		}
	}
	return Best;
}

void AImpoundYard::AddWall(const FVector& Middle, const FVector& Half)
{
	UBoxComponent* Wall = NewObject<UBoxComponent>(this);
	Wall->SetupAttachment(RootComponent);
	Wall->SetRelativeLocation(Middle);
	Wall->InitBoxExtent(Half);
	Wall->SetCollisionProfileName(TEXT("BlockAll"));
	Wall->SetGenerateOverlapEvents(false);
	Wall->RegisterComponent();
}

void AImpoundYard::BeginPlay()
{
	Super::BeginPlay();

	AutoModels::Build(Yard, AutoData_ImpoundYard::Model);
	AutoModels::Build(Gate, AutoData_ImpoundGate::Model);

	const TWeakObjectPtr<AImpoundYard> Self(this);
	FUsePlace Button;
	Button.Owner = this;
	Button.GetHint = [Self](const AHasanCharacter& Hasan) { return Self.IsValid() ? Self->GetHint(Hasan) : FString(); };
	Button.Use = [Self](AHasanCharacter& Hasan) { return Self.IsValid() && Self->Use(Hasan); };
	Button.GetPart = [Self]() { return Self.IsValid() ? Self->GetPicking() : -1.f; };
	UsePlaces::Add(Button);

	const double High = 0.5 * YardFence;
	AddWall(FVector(-YardHalfX, 0.0, High), FVector(8.0, YardHalfY, High));
	AddWall(FVector(0.0, YardHalfY, High), FVector(YardHalfX, 8.0, High));
	AddWall(FVector(0.0, -YardHalfY, High), FVector(YardHalfX, 8.0, High));
	AddWall(FVector(YardHalfX, 0.5 * (YardGateLow - YardHalfY), High), FVector(8.0, 0.5 * (YardGateLow + YardHalfY), High));
	AddWall(FVector(YardHalfX, 0.5 * (YardHut.Y + YardHutHalf.Y + YardHalfY), High), FVector(8.0, 0.5 * (YardHalfY - YardHut.Y - YardHutHalf.Y), High));
	AddWall(YardHut, YardHutHalf);
	for (const double Side : { YardGateLow - 8.0, YardGateHigh + 8.0 })
	{
		AddWall(FVector(YardHalfX, Side, 125.0), FVector(9.0, 9.0, 125.0));
	}

	// Somebody else has parked wrong too
	const FLinearColor Colors[] = { FLinearColor(0.42f, 0.04f, 0.03f), FLinearColor(0.5f, 0.5f, 0.47f), FLinearColor(), FLinearColor(), FLinearColor(0.05f, 0.12f, 0.24f) };
	for (const int32 Place : { 0, 1, 4 })
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector Where = ToWorld(FVector(YardPlaceX, YardPlaces[Place], 2.0 - HasanCarShape::GroundHeight));
		if (AHasanCar* Car = GetWorld()->SpawnActor<AHasanCar>(AHasanCar::StaticClass(), Where, FRotator(0.0, GetActorRotation().Yaw + (Place == 1 ? 180.0 : 0.0), 0.0), Params))
		{
			Car->SetBodyColor(Colors[Place]);
		}
	}
}

void AImpoundYard::TakeIn(AHasanCar* Car)
{
	if (!Car)
	{
		return;
	}
	// Whatever stood there has been sold
	const FVector Place = ToWorld(FVector(YardPlaceX, YardPlaces[HasansYardPlace], 1.0 - HasanCarShape::GroundHeight));
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		if (*It != Car && FVector::Dist2D(It->GetActorLocation(), Place) < 250.0)
		{
			It->Destroy();
		}
	}
	Car->Park(FTransform(FRotator(0.0, GetActorRotation().Yaw, 0.0), Place));
	Held = Car;
	bPaid = false;
	bShallOpen = false;
	bGuardGone = false;
	AlarmTime = 0.f;
	CallPause = -1.f;
	Picking = nullptr;
	Open = 0.f;
	Gate->SetRelativeLocation(YardGateMiddle);
	if (!bGateBroken)
	{
		return;
	}
	// The police have money for a new one
	bGateBroken = false;
	Gate->SetVisibility(true, /*bPropagateToChildren*/ true);
	GateBox->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
}

bool AImpoundYard::IsGuarded() const
{
	return Guard.IsValid() && Guard->IsUpright() && Guard->IsCalm();
}

FString AImpoundYard::GetHint(const AHasanCharacter& Hasan) const
{
	const FVector Here = ToLocal(Hasan.GetActorLocation());
	if (FMath::Abs(Here.Z) > 300.0 || Hasan.GetDownTime() >= 0.f)
	{
		return FString();
	}
	if (Picking.IsValid())
	{
		return TEXT("Quiet now ...");
	}
	if ((Here - YardLock).Size2D() < 130.0 && Open < 0.05f && !bGateBroken && !bPaid)
	{
		return TEXT("E / D-pad right: open the lock without a key");
	}
	if ((Here - YardWindow).Size2D() < 170.0 && Held.IsValid() && !bPaid)
	{
		return IsGuarded() ? FString::Printf(TEXT("E / D-pad right: pay %s and get your car back"), *UHasanWalletComponent::ToText(Fee)) : FString(TEXT("Nobody is here. Of course not."));
	}
	return FString();
}

bool AImpoundYard::Use(AHasanCharacter& Hasan)
{
	const FVector Here = ToLocal(Hasan.GetActorLocation());
	if (FMath::Abs(Here.Z) > 300.0 || Picking.IsValid())
	{
		return false;
	}
	if ((Here - YardLock).Size2D() < 130.0 && Open < 0.05f && !bGateBroken && !bPaid)
	{
		Picking = &Hasan;
		PickPlace = Hasan.GetActorLocation();
		PickTime = 0.f;
		return true;
	}
	if ((Here - YardWindow).Size2D() < 170.0 && Held.IsValid() && !bPaid && IsGuarded())
	{
		if (!Hasan.Wallet->Pay(Fee))
		{
			Hasan.Weapons->Say(TEXT("\"No money, no car. Next, please.\""));
			return true;
		}
		bPaid = true;
		bShallOpen = true;
		Hasan.Weapons->Say(TEXT("\"Thank you. See you next week.\""));
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, ToWorld(YardLock), 0.8f);
		return true;
	}
	return false;
}

void AImpoundYard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const AHasanCharacter* Hasan = nullptr;
	for (TActorIterator<AHasanCharacter> It(GetWorld()); It; ++It)
	{
		Hasan = *It;
	}
	Lamp->SetIntensity(GameClock::IsNight(GetWorld()) ? 9000.f : 0.f);
	UpdateGuard(Hasan);
	UpdatePicking(DeltaSeconds);
	UpdateGate(DeltaSeconds);

	if (Hasan)
	{
		// Climbed over the fence in broad daylight?
		const FVector Here = ToLocal(Hasan->GetActorLocation());
		const bool bInside = FMath::Abs(Here.X) < YardHalfX - 60.0 && FMath::Abs(Here.Y) < YardHalfY && FMath::Abs(Here.Z) < 300.0;
		if (bInside && !bPaid && Hasan->GetDownTime() < 0.f && AlarmTime <= 0.f && Held.IsValid() && IsGuarded())
		{
			StartAlarm();
		}
	}
	UpdateAlarm(DeltaSeconds);

	// ---- The car is out ----
	if (const AHasanCar* Car = Held.Get())
	{
		const FVector Place = ToLocal(Car->GetActorLocation());
		if (Place.X > YardHalfX + 330.0 || Place.X < -YardHalfX - 300.0 || FMath::Abs(Place.Y) > YardHalfY + 300.0)
		{
			Held = nullptr;
			if (Hasan && !bPaid && AlarmTime > 0.f)
			{
				FOffence Offence;
				Offence.Kind = EOffence::YardBreakIn;
				Hasan->Wallet->Report(Offence);
			}
			if (Hasan)
			{
				Hasan->Weapons->Say(bPaid ? TEXT("Your car is yours again") : TEXT("Your car is yours again. Officially it never left."));
			}
		}
	}
}

void AImpoundYard::UpdateGuard(const AHasanCharacter* Hasan)
{
	AStreetPeople* People = Hasan ? AStreetPeople::Get(GetWorld()) : nullptr;
	if (!People)
	{
		return;
	}
	const double Far = (Hasan->GetActorLocation() - GetActorLocation()).Size2D();
	const bool bOpenNow = !GameClock::IsNight(GetWorld());
	const FVector Post = ToWorld(YardGuardPlace);
	if (Guard.IsValid())
	{
		if (!Guard->IsUpright() || (Guard->GetActorLocation() - Post).Size2D() > 1200.0)
		{
			Guard = nullptr; // this one does not come back
			bGuardGone = true;
		}
		else if (Far > YardGuardComes + 1500.0 || (!bOpenNow && !People->IsInView(Guard->GetActorLocation())))
		{
			Guard->Destroy();
			Guard = nullptr;
		}
		return;
	}
	bGuardGone = bGuardGone && Far < YardGuardComes + 1500.0;
	if (bOpenNow && !bGuardGone && Far < YardGuardComes && (Far > 2500.0 || !People->IsInView(Post + FVector(0.0, 0.0, 90.0))))
	{
		Guard = People->Make(Post, static_cast<float>(GetActorRotation().Yaw), PersonModels::Police, 1, 0, 0);
		if (Guard.IsValid())
		{
			Guard->WaitHere(100000.f);
		}
	}
}

void AImpoundYard::UpdatePicking(float DeltaSeconds)
{
	AHasanCharacter* Hasan = Picking.Get();
	if (!Hasan)
	{
		return;
	}
	if ((Hasan->GetActorLocation() - PickPlace).Size2D() > 45.0 || Hasan->GetDownTime() >= 0.f || Hasan->Weapons->IsAiming() || bGateBroken)
	{
		Picking = nullptr;
		return;
	}
	PickTime += DeltaSeconds;
	const FVector Lock = ToWorld(YardLock);
	Hasan->WorkOn(Lock);
	SparkPause -= DeltaSeconds;
	if (SparkPause <= 0.f)
	{
		SparkPause = FMath::FRandRange(0.35f, 0.9f);
		UHasanWeaponsComponent::PlayAt(GetWorld(), FMath::RandBool() ? EGunSound::Click : EGunSound::Zap, Lock, 0.25f);
		if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
		{
			Effects->AddSparks(Lock + GetActorForwardVector() * 9.0, GetActorForwardVector(), FVector::ZeroVector, 3, 0.3f);
		}
	}
	if (PickTime > 1.4f && IsGuarded())
	{
		StartAlarm();
	}
	if (PickTime >= PickLength)
	{
		Picking = nullptr;
		bShallOpen = true;
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, Lock, 0.9f);
	}
}

void AImpoundYard::UpdateGate(float DeltaSeconds)
{
	if (bGateBroken)
	{
		return;
	}
	bool bSomebodyNear = false;
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		const FVector Place = ToLocal(It->GetActorLocation());
		if (FMath::Abs(Place.X - YardHalfX) > 900.0 || Place.Y < YardGateLow - 150.0 || Place.Y > YardGateHigh + 150.0 || FMath::Abs(Place.Z) > 300.0)
		{
			continue;
		}
		bSomebodyNear = true;
		const FVector Speed = It->GetVelocity();
		const FVector Way = GetActorTransform().InverseTransformVectorNoScale(Speed);
		const double Gap = FMath::Abs(Place.X - YardGateMiddle.X) - HasanCarShape::BodyExtent.X - 12.0;
		const bool bTowards = (YardGateMiddle.X - Place.X) * Way.X > 0.0;
		if (Open < 0.75f && bTowards && FMath::Abs(Way.X) > YardGateHolds && Gap < FMath::Abs(Way.X) * 1.5 * DeltaSeconds)
		{
			It->Chassis->SetPhysicsLinearVelocity(Speed * 0.8);
			BreakGate(Speed * 0.75);
			return;
		}
	}
	for (TActorIterator<AHasanCharacter> It(GetWorld()); It; ++It)
	{
		bSomebodyNear = bSomebodyNear || (It->GetActorLocation() - ToWorld(YardGateMiddle)).Size2D() < 2200.0;
	}
	// Closes again when everybody has gone
	if (bShallOpen && !Held.IsValid() && Open >= 1.f && !bSomebodyNear)
	{
		bShallOpen = false;
	}
	const float Wanted = bShallOpen ? 1.f : 0.f;
	if (Open != Wanted)
	{
		Open = FMath::FInterpConstantTo(Open, Wanted, DeltaSeconds, 0.3f);
		const double Along = YardGateWide * FMath::SmoothStep(0.f, 1.f, Open);
		Gate->SetRelativeLocation(YardGateMiddle - FVector(0.0, Along, 0.0));
	}
}

void AImpoundYard::BreakGate(const FVector& Push)
{
	if (bGateBroken)
	{
		return;
	}
	bGateBroken = true;
	Picking = nullptr;
	const FVector Middle = Gate->GetComponentLocation() + FVector(0.0, 0.0, 100.0);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitMetal, Middle, 1.f);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Thud, Middle, 1.f);
	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		Effects->AddSparks(Middle, Push.GetSafeNormal(), Push * 0.4, 30);
	}
	GateBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const FVector Axis = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), Push.GetSafeNormal2D());
	ALoosePart::BreakOff(Gate, Push + FVector(0.0, 0.0, 180.0), Axis * 2.4 + FVector(0.0, 0.0, 0.8), 6.0);
	StartAlarm();
}

FVector AImpoundYard::GetGatePlace() const
{
	return ToWorld(YardGateMiddle + FVector(0.0, 0.0, 100.0));
}

void AImpoundYard::TakeBlast(const FVector& Away, double Push)
{
	if (Push > 0.35 && Open < 0.5f)
	{
		BreakGate(Away * (900.0 * Push) + FVector(0.0, 0.0, 150.0));
	}
}

void AImpoundYard::StartAlarm()
{
	if (AlarmTime <= 0.f)
	{
		CallPause = 3.f;
		BeepPause = 0.f;
		UE_LOG(LogAuto, Log, TEXT("Impound yard: alarm"));
	}
	AlarmTime = YardAlarmLength;
}

void AImpoundYard::UpdateAlarm(float DeltaSeconds)
{
	if (CallPause >= 0.f)
	{
		CallPause -= DeltaSeconds;
		if (CallPause < 0.f)
		{
			if (APolice* Police = APolice::Get(GetWorld()))
			{
				Police->TakeAlarm(GetActorLocation());
			}
		}
	}
	AlarmTime = FMath::Max(0.f, AlarmTime - DeltaSeconds);
	BeepPause -= DeltaSeconds;
	if (AlarmTime > 0.f && BeepPause <= 0.f)
	{
		BeepPause = 0.42f;
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Beep, ToWorld(FVector(YardHalfX, YardHut.Y, 300.0)), 1.f);
	}
	AlarmLight->SetIntensity(AlarmTime > 0.f && FMath::Fmod(AlarmTime, 0.8f) < 0.4f ? 22000.f : 0.f);
}
