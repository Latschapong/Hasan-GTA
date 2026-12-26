// Grand Theft Automechatroniker

#include "PetrolStation.h"
#include "AutoModel.h"
#include "CrashEffects.h"
#include "Explosive.h"
#include "GameClock.h"
#include "GunSounds.h"
#include "HasanBodyComponent.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanWeapons.h"
#include "Laedeli.h"
#include "Mission.h"
#include "Police.h"
#include "StreetFire.h"
#include "UsePlace.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/Forecourt.inl"
#include "ModelData/Nozzle.inl"
#include "ModelData/Pump.inl"
#include "ModelData/PumpWreck.inl"

namespace
{
	// ---- The same numbers as in Tools/Blender/station.py, with Y to the right ----
	const FVector PumpPlaces[] = { FVector(-215.0, -230.0, 16.0), FVector(-215.0, 230.0, 16.0), FVector(215.0, -230.0, 16.0), FVector(215.0, 230.0, 16.0) };
	const FVector PumpHalf(27.0, 52.0, 86.0);
	constexpr double StationShopX = -890.0;

	constexpr float PumpBlast = 1.7f;
	constexpr float WreckBurns = 38.f;
	constexpr float NewPumpsAfter = 400.f;
	/** He may walk so far with the nozzle (cm) */
	constexpr double HoseLong = 330.0;
	constexpr int32 HoseRings = 13;
	constexpr int32 HoseSides = 6;
	/** After so many litres he has had enough, and so has the shop */
	constexpr float MostPoured = 9.f;

	const TCHAR* const LoudspeakerLines[] = {
		TEXT("Loudspeaker: \"Pump three. This is not a shower.\""),
		TEXT("Loudspeaker: \"The petrol belongs INTO the car, young man.\""),
		TEXT("Loudspeaker: \"I can see you. I have four cameras and one of them works.\"") };
}

APetrolStation::APetrolStation()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // the hose needs his hand

	Place = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Place"));
	RootComponent = Place;
	Place->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static const TCHAR* const PumpNames[NumPumps] = { TEXT("Pump0"), TEXT("Pump1"), TEXT("Pump2"), TEXT("Pump3") };
	static const TCHAR* const BoxNames[NumPumps] = { TEXT("PumpBox0"), TEXT("PumpBox1"), TEXT("PumpBox2"), TEXT("PumpBox3") };
	for (int32 Index = 0; Index < NumPumps; ++Index)
	{
		PumpMeshes[Index] = CreateDefaultSubobject<UProceduralMeshComponent>(PumpNames[Index]);
		PumpMeshes[Index]->SetupAttachment(RootComponent);
		PumpMeshes[Index]->SetRelativeLocation(PumpPlaces[Index]);
		PumpBoxes[Index] = CreateDefaultSubobject<UBoxComponent>(BoxNames[Index]);
		PumpBoxes[Index]->SetupAttachment(RootComponent);
		PumpBoxes[Index]->SetRelativeLocation(PumpPlaces[Index] + FVector(0.0, 0.0, PumpHalf.Z));
		PumpBoxes[Index]->InitBoxExtent(PumpHalf);
		PumpBoxes[Index]->SetCollisionProfileName(TEXT("BlockAll"));
		PumpBoxes[Index]->SetGenerateOverlapEvents(false);
	}
	NozzleMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("NozzleMesh"));
	HoseMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("HoseMesh"));
	for (UProceduralMeshComponent* Mesh : { NozzleMesh.Get(), HoseMesh.Get() })
	{
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetVisibility(false);
	}
	static const TCHAR* const LampNames[2] = { TEXT("RoofLamp0"), TEXT("RoofLamp1") };
	for (int32 Index = 0; Index < 2; ++Index)
	{
		RoofLamps[Index] = CreateDefaultSubobject<UPointLightComponent>(LampNames[Index]);
		RoofLamps[Index]->SetupAttachment(RootComponent);
		RoofLamps[Index]->SetRelativeLocation(FVector(0.0, Index == 0 ? -300.0 : 300.0, 425.0));
		RoofLamps[Index]->SetLightColor(FLinearColor(1.f, 0.97f, 0.88f));
		RoofLamps[Index]->SetAttenuationRadius(1300.f);
		RoofLamps[Index]->SetIntensity(0.f);
		RoofLamps[Index]->SetCastShadows(false);
	}
}

APetrolStation* APetrolStation::Put(UWorld* World, const FVector& Ground, float Yaw)
{
	if (!World)
	{
		return nullptr;
	}
	const FRotator Turn(0.0, Yaw, 0.0);
	ALaedeli::Put(World, Ground + Turn.RotateVector(FVector(StationShopX, 0.0, 0.0)), Yaw, ELaedeliStyle::Station);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<APetrolStation>(APetrolStation::StaticClass(), Ground, Turn, Params);
}

void APetrolStation::AddWall(const FVector& Middle, const FVector& Half)
{
	UBoxComponent* Wall = NewObject<UBoxComponent>(this);
	Wall->SetupAttachment(RootComponent);
	Wall->SetRelativeLocation(Middle);
	Wall->InitBoxExtent(Half);
	Wall->SetCollisionProfileName(TEXT("BlockAll"));
	Wall->SetGenerateOverlapEvents(false);
	Wall->RegisterComponent();
}

void APetrolStation::BeginPlay()
{
	Super::BeginPlay();
	AutoModels::Build(Place, AutoData_Forecourt::Model);
	AutoModels::Build(NozzleMesh, AutoData_Nozzle::Model);

	for (const double X : { -215.0, 215.0 })
	{
		AddWall(FVector(X, 0.0, 8.0), FVector(56.0, 320.0, 8.0));
		AddWall(FVector(X, 0.0, 235.0), FVector(23.0, 31.0, 235.0));
		AddWall(FVector(X, 67.0, 48.0), FVector(13.0, 25.0, 48.0));
		AddWall(FVector(X + 10.0, -66.0, 48.0), FVector(17.0, 15.0, 42.0));
		for (const double Y : { -318.0, 318.0 })
		{
			AddWall(FVector(X, Y, 46.0), FVector(9.0, 9.0, 46.0));
		}
	}
	AddWall(FVector(0.0, 0.0, 507.0), FVector(436.0, 626.0, 37.0));
	AddWall(FVector(520.0, -640.0, 285.0), FVector(20.0, 82.0, 285.0));
	AddWall(FVector(-470.0, -640.0, 70.0), FVector(20.0, 25.0, 70.0));

	// ---- The hose: only its shape changes later ----
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<int32> Triangles;
	Positions.Init(FVector::ZeroVector, HoseRings * HoseSides);
	Normals.Init(FVector(0.0, 0.0, 1.0), HoseRings * HoseSides);
	for (int32 Ring = 0; Ring + 1 < HoseRings; ++Ring)
	{
		for (int32 Side = 0; Side < HoseSides; ++Side)
		{
			const int32 A = Ring * HoseSides + Side;
			const int32 B = Ring * HoseSides + (Side + 1) % HoseSides;
			Triangles.Append({ A, B, A + HoseSides, B, B + HoseSides, A + HoseSides });
		}
	}
	HoseMesh->CreateMeshSection(0, Positions, Triangles, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
	AutoModels::Paint(HoseMesh, 0, FLinearColor(0.012f, 0.012f, 0.014f));

	const TWeakObjectPtr<APetrolStation> Self(this);
	FUsePlace Hose;
	Hose.Owner = this;
	Hose.GetHint = [Self](const AHasanCharacter& Hasan) { return Self.IsValid() ? Self->FindHint(Hasan) : FString(); };
	Hose.Use = [Self](AHasanCharacter& Hasan) { return Self.IsValid() && Self->Use(Hasan); };
	UsePlaces::Add(Hose);
	Renew();
}

void APetrolStation::Renew()
{
	for (int32 Index = 0; Index < NumPumps; ++Index)
	{
		Pumps[Index] = FPump();
		PumpMeshes[Index]->ClearAllMeshSections();
		AutoModels::Build(PumpMeshes[Index], AutoData_Pump::Model);
		PumpBoxes[Index]->SetBoxExtent(PumpHalf);
		PumpBoxes[Index]->SetRelativeLocation(PumpPlaces[Index] + FVector(0.0, 0.0, PumpHalf.Z));
	}
	RenewTime = NewPumpsAfter;
	bHisFault = true;
	bAlarm = false;
}

int32 APetrolStation::CountPumps() const
{
	int32 Count = 0;
	for (const FPump& Pump : Pumps)
	{
		Count += Pump.bGone ? 0 : 1;
	}
	return Count;
}

const UProceduralMeshComponent* APetrolStation::GetPump(int32 Index) const
{
	return Index >= 0 && Index < NumPumps && !Pumps[Index].bGone ? PumpMeshes[Index].Get() : nullptr;
}

FVector APetrolStation::GetPumpPlace(int32 Index) const
{
	return GetActorTransform().TransformPosition(PumpPlaces[Index]);
}

// ---------------------------------------------------------------------------------------------
// Until it goes up
// ---------------------------------------------------------------------------------------------

void APetrolStation::TakeHit(const FVector& Point, float Power, AActor* By)
{
	const FVector Local = GetActorTransform().InverseTransformPosition(Point);
	for (int32 Index = 0; Index < NumPumps; ++Index)
	{
		const FVector Off = Local - PumpPlaces[Index] - FVector(0.0, 0.0, PumpHalf.Z);
		if (FMath::Abs(Off.X) < PumpHalf.X + 12.0 && FMath::Abs(Off.Y) < PumpHalf.Y + 12.0 && FMath::Abs(Off.Z) < PumpHalf.Z + 12.0 && !Pumps[Index].bGone)
		{
			LastHitBy = By;
			Pumps[Index].Strength -= 0.55f * Power;
			if (AStreetFire* Fire = Pumps[Index].Strength < 0.6f ? AStreetFire::Get(GetWorld()) : nullptr)
			{
				Fire->Pour(GetPumpPlace(Index) + (Point - GetPumpPlace(Index)).GetSafeNormal2D() * 75.0, 34.f);
			}
			if (Pumps[Index].Strength <= 0.f)
			{
				Light(Index, FMath::FRandRange(1.8f, 2.8f));
			}
			return;
		}
	}
}

void APetrolStation::TakeBlast(const FVector& Location, float Power)
{
	for (int32 Index = 0; Index < NumPumps; ++Index)
	{
		const double Far = (GetPumpPlace(Index) + FVector(0.0, 0.0, 70.0) - Location).Size();
		if (!Pumps[Index].bGone && Far < 520.0 * Power)
		{
			Light(Index, FMath::FRandRange(0.35f, 0.6f) + static_cast<float>(Far) / 700.f);
		}
	}
}

void APetrolStation::Light(int32 Index, float Fuse)
{
	FPump& Pump = Pumps[Index];
	if (Pump.bGone)
	{
		return;
	}
	if (Pump.Fuse < 0.f)
	{
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Ignite, GetPumpPlace(Index), 1.f);
	}
	Pump.Fuse = Pump.Fuse < 0.f ? Fuse : FMath::Min(Pump.Fuse, Fuse);
}

void APetrolStation::GoUp(int32 Index)
{
	FPump& Pump = Pumps[Index];
	Pump.bGone = true;
	Pump.Fuse = -1.f;
	Pump.Burns = WreckBurns;
	RenewTime = NewPumpsAfter;
	if (UsedPump == Index)
	{
		PutBack();
	}
	PumpMeshes[Index]->ClearAllMeshSections();
	AutoModels::Build(PumpMeshes[Index], AutoData_PumpWreck::Model);
	const FVector Low(PumpHalf.X, PumpHalf.Y, 22.0);
	PumpBoxes[Index]->SetBoxExtent(Low);
	PumpBoxes[Index]->SetRelativeLocation(PumpPlaces[Index] + FVector(0.0, 0.0, Low.Z));

	const FVector Middle = GetPumpPlace(Index) + FVector(0.0, 0.0, 70.0);
	// First what lies around, so that the blast lights it
	if (AStreetFire* Fire = AStreetFire::Get(GetWorld()))
	{
		for (int32 Spot = 0; Spot < 7; ++Spot)
		{
			const FVector Aside = FRotator(0.0, 51.4 * Spot + FMath::FRandRange(-15.0, 15.0), 0.0).Vector() * FMath::FRandRange(90.0, 210.0);
			Fire->Pour(GetPumpPlace(Index) + Aside + FVector(0.0, 0.0, 20.0), FMath::FRandRange(38.f, 62.f));
		}
		Fire->Ignite(GetPumpPlace(Index), 320.f, LastHitBy.Get());
	}
	AExplosive::Explode(GetWorld(), Middle, PumpBlast, this);
	// The shop has cameras, and an alarm that nobody can overhear
	APolice* Police = bHisFault && !bAlarm ? APolice::Get(GetWorld()) : nullptr;
	if (Police)
	{
		bAlarm = true;
		Police->TakeAlarm(GetActorLocation());
	}
}

void APetrolStation::UpdatePumps(float DeltaSeconds, const AHasanCharacter* Hasan)
{
	ACrashEffects* Effects = ACrashEffects::Get(GetWorld());
	const AStreetFire* Fire = AStreetFire::Find(GetWorld());
	FlamePause -= DeltaSeconds;
	const bool bFlame = FlamePause <= 0.f;
	FlamePause = bFlame ? 0.07f : FlamePause;
	for (int32 Index = 0; Index < NumPumps; ++Index)
	{
		FPump& Pump = Pumps[Index];
		const FVector Foot = GetPumpPlace(Index);
		if (Pump.bGone)
		{
			Pump.Burns = FMath::Max(0.f, Pump.Burns - DeltaSeconds);
			if (Pump.Burns > 0.f && bFlame && Effects)
			{
				const float Part = FMath::Min(1.f, Pump.Burns / 12.f);
				Effects->AddFlame(Foot + FVector(FMath::FRandRange(-20.0, 20.0), FMath::FRandRange(-34.0, 34.0), 24.0), FVector(0.0, 0.0, 210.0 + 120.0 * Part), 18.f + 26.f * Part);
				if (FMath::FRand() < 0.35f)
				{
					Effects->AddSmoke(Foot + FVector(0.0, 0.0, 130.0), FVector(0.0, 0.0, 1.0), 0.9f);
				}
			}
			continue;
		}
		if (Fire && Pump.Fuse < 0.f && Fire->IsBurningAt(Foot, 95.0))
		{
			Light(Index, FMath::FRandRange(3.f, 4.5f));
		}
		if (Pump.Fuse >= 0.f)
		{
			Pump.Fuse -= DeltaSeconds;
			if (bFlame && Effects)
			{
				Effects->AddFlame(Foot + FVector(FMath::FRandRange(-16.0, 16.0), FMath::FRandRange(-30.0, 30.0), 120.0), FVector(0.0, 0.0, 260.0), 24.f);
			}
			if (Pump.Fuse < 0.f)
			{
				GoUp(Index);
			}
		}
	}

	// ---- Cars that do not stop in front of it ----
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		const FVector Speed = It->GetVelocity();
		if ((It->GetActorLocation() - GetActorLocation()).SizeSquared2D() > FMath::Square(1100.0) || Speed.Size() < 320.0)
		{
			continue;
		}
		for (int32 Index = 0; Index < NumPumps; ++Index)
		{
			const FVector Off = It->GetActorTransform().InverseTransformPosition(GetPumpPlace(Index) - Speed * DeltaSeconds);
			if (!Pumps[Index].bGone && Pumps[Index].Fuse < 0.f && FMath::Abs(Off.X) < HasanCarShape::BodyExtent.X + 34.0 && FMath::Abs(Off.Y) < HasanCarShape::BodyExtent.Y + 34.0)
			{
				LastHitBy = *It;
				bHisFault = It->IsDrivenBy(Hasan) || It->HasKey();
				UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitMetal, GetPumpPlace(Index), 1.f);
				// Just enough time to say a word that Mama must not hear
				Light(Index, FMath::FRandRange(1.f, 1.7f));
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------
// The nozzle
// ---------------------------------------------------------------------------------------------

int32 APetrolStation::FindPump(const AHasanCharacter& Hasan) const
{
	const FVector Local = GetActorTransform().InverseTransformPosition(Hasan.GetActorLocation());
	for (int32 Index = 0; Index < NumPumps; ++Index)
	{
		const FVector Off = Local - PumpPlaces[Index];
		if (!Pumps[Index].bGone && Pumps[Index].Fuse < 0.f && FMath::Abs(Off.X) < 120.0 && FMath::Abs(Off.Y) < 85.0 && Off.Z > 0.0 && Off.Z < 200.0)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

FString APetrolStation::FindHint(const AHasanCharacter& Hasan) const
{
	if (Customer.Get() == &Hasan)
	{
		return FString(TEXT("Petrol runs out where he walks.   E / D-pad right: put it back"));
	}
	const bool bFree = Hasan.GetDownTime() < 0.f && !Hasan.IsFrozen() && !Customer.IsValid();
	return bFree && FindPump(Hasan) >= 0 ? FString(TEXT("E / D-pad right: take the nozzle")) : FString();
}

bool APetrolStation::Use(AHasanCharacter& Hasan)
{
	if (Customer.Get() == &Hasan)
	{
		PutBack();
		return true;
	}
	const int32 Pump = FindPump(Hasan);
	if (Pump < 0 || Customer.IsValid() || Hasan.GetDownTime() >= 0.f || Hasan.IsFrozen())
	{
		return false;
	}
	// Both hands free
	Hasan.Weapons->Select(0);
	Customer = &Hasan;
	UsedPump = Pump;
	Poured = 0.f;
	PourPause = 0.6f;
	NozzleMesh->SetVisibility(true);
	HoseMesh->SetVisibility(true);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, Hasan.GetActorLocation(), 0.6f);
	return true;
}

void APetrolStation::PutBack()
{
	Customer = nullptr;
	UsedPump = INDEX_NONE;
	NozzleMesh->SetVisibility(false);
	HoseMesh->SetVisibility(false);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, GetActorLocation() + FVector(0.0, 0.0, 100.0), 0.4f);
}

void APetrolStation::UpdateHose(float DeltaSeconds)
{
	AHasanCharacter* Hasan = Customer.Get();
	if (!Hasan)
	{
		if (UsedPump >= 0)
		{
			PutBack();
		}
		return;
	}
	const FVector Foot = GetPumpPlace(UsedPump);
	if (Hasan->GetDownTime() >= 0.f || Hasan->Weapons->HasGun() || !Hasan->Body->IsVisible() || (Hasan->GetActorLocation() - Foot).Size2D() > HoseLong)
	{
		PutBack();
		return;
	}
	// ---- In his fist, the pipe looks down ----
	const FVector Palm = Hasan->Body->GetRightPalm();
	const FQuat Hold = FRotator(-38.0, Hasan->GetActorRotation().Yaw, 0.0).Quaternion();
	NozzleMesh->SetWorldLocationAndRotation(Palm, Hold);

	// ---- The hose hangs between the pump and his hand ----
	const double Side = GetActorTransform().InverseTransformPosition(Hasan->GetActorLocation()).X > PumpPlaces[UsedPump].X ? 1.0 : -1.0;
	const FVector From = Foot + GetActorForwardVector() * (28.0 * Side) + FVector(0.0, 0.0, 62.0);
	const FVector To = Palm - Hold.RotateVector(FVector(10.0, 0.0, 1.0));
	const double Span = (To - From).Size();
	const double Sag = FMath::Clamp(0.5 * (HoseLong + 60.0 - Span), 12.0, 0.5 * (From.Z + To.Z) - GetActorLocation().Z - 5.0);
	const FTransform& Here = HoseMesh->GetComponentTransform();
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	const auto Along = [&From, &To, Sag](double Part) { return FMath::Lerp(From, To, Part) - FVector(0.0, 0.0, 4.0 * Sag * Part * (1.0 - Part)); };
	for (int32 Ring = 0; Ring < HoseRings; ++Ring)
	{
		const double Part = static_cast<double>(Ring) / (HoseRings - 1);
		const FVector Middle = Along(Part);
		const FVector Way = (Along(FMath::Min(1.0, Part + 0.02)) - Along(FMath::Max(0.0, Part - 0.02))).GetSafeNormal();
		const FVector Right = FVector::CrossProduct(Way, FMath::Abs(Way.Z) > 0.95 ? FVector(1.0, 0.0, 0.0) : FVector(0.0, 0.0, 1.0)).GetSafeNormal();
		const FVector Above = FVector::CrossProduct(Right, Way);
		for (int32 Corner = 0; Corner < HoseSides; ++Corner)
		{
			const double Angle = UE_TWO_PI * Corner / HoseSides;
			const FVector Out = Right * FMath::Cos(Angle) + Above * FMath::Sin(Angle);
			Positions.Add(Here.InverseTransformPosition(Middle + Out * 1.7));
			Normals.Add(Here.InverseTransformVectorNoScale(Out));
		}
	}
	HoseMesh->UpdateMeshSection(0, Positions, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());

	// ---- And it runs ----
	PourPause -= DeltaSeconds;
	if (PourPause > 0.f)
	{
		return;
	}
	PourPause = 0.16f;
	const FVector Tip = Palm + Hold.RotateVector(FVector(32.0, 0.0, -8.0));
	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		Effects->AddDust(Tip, FVector(0.0, 0.0, -1.0), 2.f);
	}
	if (AStreetFire* Fire = AStreetFire::Get(GetWorld()))
	{
		Fire->Pour(FVector(Tip.X, Tip.Y, GetActorLocation().Z + 25.0), FMath::FRandRange(20.f, 30.f));
	}
	const float Before = Poured;
	Poured += 0.16f;
	if (Before < 1.6f && Poured >= 1.6f)
	{
		Hasan->Weapons->Say(LoudspeakerLines[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(LoudspeakerLines)) - 1)]);
	}
	if (Poured > MostPoured)
	{
		Hasan->Weapons->Say(TEXT("Somebody has switched the pump off"));
		PutBack();
	}
}

void APetrolStation::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const bool bNight = GameClock::IsNight(GetWorld());
	for (const TObjectPtr<UPointLightComponent>& Lamp : RoofLamps)
	{
		Lamp->SetIntensity(bNight ? 14000.f : 0.f);
	}
	const AMissions* Missions = AMissions::Find(GetWorld());
	const AHasanCharacter* Hasan = Missions ? Missions->GetHasan() : nullptr;
	UpdatePumps(DeltaSeconds, Hasan);
	UpdateHose(DeltaSeconds);
	if (Hasan && CountPumps() < NumPumps && (Hasan->GetActorLocation() - GetActorLocation()).Size2D() > 9000.0)
	{
		RenewTime -= DeltaSeconds;
		if (RenewTime <= 0.f)
		{
			Renew();
		}
	}
}
