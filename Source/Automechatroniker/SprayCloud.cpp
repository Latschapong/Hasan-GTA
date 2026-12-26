// Grand Theft Automechatroniker

#include "SprayCloud.h"
#include "AutoMaterials.h"
#include "Citizen.h"
#include "CitizenBodyComponent.h"
#include "CrashEffects.h"
#include "GunSounds.h"
#include "HasanCharacter.h"
#include "HasanWeapons.h"
#include "PaintMarks.h"
#include "Police.h"
#include "StreetFire.h"
#include "WaterSound.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
	const FSprayInk SprayInks[] = {
		{ TEXT("Red"), FLinearColor(0.55f, 0.012f, 0.01f), false },
		{ TEXT("Violet"), FLinearColor(0.16f, 0.015f, 0.3f), false },
		{ TEXT("White"), FLinearColor(0.8f, 0.8f, 0.78f), false },
		{ TEXT("Yellow"), FLinearColor(0.8f, 0.5f, 0.01f), false },
		{ TEXT("Blue"), FLinearColor(0.01f, 0.1f, 0.5f), false },
		{ TEXT("Green"), FLinearColor(0.02f, 0.32f, 0.04f), false },
		{ TEXT("With a lighter"), FLinearColor(1.f, 0.32f, 0.04f), true } };

	constexpr int32 NumMistDrops = 40;
	/** How far paint and flames reach (cm) */
	constexpr double PaintReach = 300.0;
	constexpr double FlameReach = 390.0;
}

int32 ASprayCloud::CountInks()
{
	return static_cast<int32>(UE_ARRAY_COUNT(SprayInks));
}

const FSprayInk& ASprayCloud::GetInk(int32 Ink)
{
	return SprayInks[FMath::Clamp(Ink, 0, CountInks() - 1)];
}

ASprayCloud::ASprayCloud()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // after the camera
	Mist = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mist"));
	Mist->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mist->SetGenerateOverlapEvents(false);
	Mist->SetCanEverAffectNavigation(false);
	Mist->SetCastShadow(false);
	RootComponent = Mist;
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetLightColor(FLinearColor(1.f, 0.5f, 0.16f));
	Glow->SetAttenuationRadius(750.f);
	Glow->SetIntensity(0.f);
	Glow->SetCastShadows(false);
	Hiss = CreateDefaultSubobject<UWaterSoundComponent>(TEXT("Hiss"));
	Hiss->Recording = EHissingSound::Spray;
}

ASprayCloud* ASprayCloud::Get(UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ASprayCloud> It(World); It; ++It)
	{
		return *It;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASprayCloud* Cloud = World->SpawnActor<ASprayCloud>(ASprayCloud::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (!Cloud)
	{
		return nullptr;
	}
	Cloud->Drops.SetNum(NumMistDrops);
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<int32> Triangles;
	Positions.Init(FVector::ZeroVector, NumMistDrops * 4);
	Normals.Init(FVector(0.0, 0.0, 1.0), NumMistDrops * 4);
	for (int32 Quad = 0; Quad < NumMistDrops; ++Quad)
	{
		UVs.Append({ FVector2D(0.0, 0.0), FVector2D(1.0, 0.0), FVector2D(1.0, 1.0), FVector2D(0.0, 1.0) });
		for (const int32 Step : { 0, 1, 2, 0, 2, 3 })
		{
			Triangles.Add(Quad * 4 + Step);
		}
	}
	Cloud->Mist->CreateMeshSection(0, Positions, Triangles, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
	if (UMaterialInterface* Soft = AutoMaterials::SoftPuff())
	{
		Cloud->Look = UMaterialInstanceDynamic::Create(Soft, Cloud);
		Cloud->Look->SetScalarParameterValue(TEXT("Soft"), 8.f);
		Cloud->Mist->SetMaterial(0, Cloud->Look);
	}
	return Cloud;
}

// ---------------------------------------------------------------------------------------------
// Spraying
// ---------------------------------------------------------------------------------------------

void ASprayCloud::Puff(AHasanCharacter& Hasan, const FVector& Nozzle, const FVector& Way, int32 Ink)
{
	const FSprayInk& Now = GetInk(Ink);
	if (Now.bBurns && (!bFlame || SincePuff > 0.4f))
	{
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Ignite, Nozzle, 0.6f);
	}
	bLineGoesOn &= SincePuff < 0.15f;
	bFlame = Now.bBurns;
	SincePuff = 0.f;
	SetActorLocation(Nozzle);
	Hiss->Pace = bFlame ? 0.62f : 1.f;
	if (bFlame)
	{
		Burn(Hasan, Nozzle, Way);
	}
	else
	{
		Paint(Hasan, Nozzle, Way, Now);
	}
}

void ASprayCloud::Paint(AHasanCharacter& Hasan, const FVector& Nozzle, const FVector& Way, const FSprayInk& Ink)
{
	// ---- The cloud ----
	FMistDrop& Drop = Drops[NextDrop];
	NextDrop = (NextDrop + 1) % NumMistDrops;
	Drop.Place = Nozzle;
	Drop.Speed = (Way + 0.05 * FMath::VRand()) * 850.0 + Hasan.GetVelocity();
	Drop.Age = 0.f;
	Drop.Life = FMath::FRandRange(0.4f, 0.65f);
	bAnyMist = true;
	if (Look)
	{
		// It glows by itself, so the dark hours get less of it
		const FLinearColor Pale = FMath::Lerp(Ink.Color, FLinearColor(0.35f, 0.35f, 0.35f), 0.2f) * 0.6f;
		Look->SetVectorParameterValue(TEXT("Color"), FLinearColor(Pale.R, Pale.G, Pale.B, 0.3f));
	}

	// ---- Whatever is behind it. One arm's length away it makes a line, further away only a haze ----
	const FVector Aside = (Way + 0.035 * FMath::VRand()).GetSafeNormal();
	const FBulletHit Hit = UHasanWeaponsComponent::Trace(GetWorld(), Nozzle - Way * 30.0, Nozzle + Aside * PaintReach, &Hasan);
	const double Far = Hit.bHit ? FMath::Max(0.0, Hit.Distance - 30.0) : PaintReach;
	Drop.Room = Far;
	if (Hit.bHit && Hit.Target && !Cast<ACitizen>(Hit.Actor))
	{
		const float Strength = static_cast<float>(FMath::Clamp(1.0 - Far / PaintReach, 0.12, 0.85));
		const double Radius = 3.2 + 0.085 * Far;
		// A quick hand makes a line, too, not a row of dots
		const FVector From = LineTarget == Hit.Target ? Hit.Target->GetComponentTransform().TransformPosition(LineEnd) : Hit.Point;
		const double Gap = (Hit.Point - From).Size();
		const bool bJoin = bLineGoesOn && Gap < 70.0 && FMath::Abs(FVector::DotProduct(Hit.Point - From, Hit.Normal)) < 1.0;
		const int32 Steps = bJoin ? FMath::Clamp(FMath::CeilToInt32(Gap / (0.6 * Radius)), 1, 9) : 1;
		for (int32 Step = 1; Step <= Steps; ++Step)
		{
			UPaintMarksComponent::AddSpot(Hit.Target, FMath::Lerp(From, Hit.Point, static_cast<double>(Step) / Steps), Hit.Normal, Ink.Color, static_cast<float>(Radius), Strength);
		}
		LineTarget = Hit.Target;
		LineEnd = Hit.Target->GetComponentTransform().InverseTransformPosition(Hit.Point);
		bLineGoesOn = true;
		if (Far < 90.0 && FMath::FRand() < 0.05f)
		{
			UPaintMarksComponent::AddDrip(Hit.Target, Hit.Point, Hit.Normal, Ink.Color, FMath::FRandRange(6.f, 24.f));
		}
	}

	// ---- Faces ----
	CrimePause -= 0.05f;
	for (TActorIterator<ACitizen> It(GetWorld()); It; ++It)
	{
		const FVector ToHead = It->Body->GetHeadPlace() - Nozzle;
		const double Along = FVector::DotProduct(ToHead, Way);
		// Somebody who stands so close that the can is beside the ear gets it, too
		if (It->IsDead() || Along < -45.0 || Along > FMath::Min(PaintReach, Far + 25.0) || (ToHead - Way * Along).Size() > (Along < 0.0 ? 26.0 : 13.0 + 0.1 * Along))
		{
			continue;
		}
		if (FVector::DotProduct(It->GetActorForwardVector(), Way) < 0.0)
		{
			It->SprayFace(Ink.Color, &Hasan);
			if (CrimePause <= 0.f)
			{
				CrimePause = 3.f;
				if (APolice* Police = APolice::Get(GetWorld()))
				{
					Police->NoteCrime(ECrime::Fight, It->GetActorLocation(), *It);
				}
			}
		}
	}
}

void ASprayCloud::Burn(AHasanCharacter& Hasan, const FVector& Nozzle, const FVector& Way)
{
	const FBulletHit Hit = UHasanWeaponsComponent::Trace(GetWorld(), Nozzle - Way * 30.0, Nozzle + Way * FlameReach, &Hasan);
	const double Far = Hit.bHit ? FMath::Max(0.0, Hit.Distance - 30.0) : FlameReach;
	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		for (const double Part : { 0.1, 0.45, 0.8 })
		{
			const double Out = Part * FMath::Min(Far, FlameReach * 0.9) + FMath::FRandRange(0.0, 60.0);
			Effects->AddFlame(Nozzle + Way * Out, Way * 900.0, static_cast<float>(7.0 + 0.09 * Out));
		}
	}
	AStreetFire* Fire = AStreetFire::Get(GetWorld());
	if (!Fire)
	{
		return;
	}

	// ---- People ----
	CrimePause -= 0.05f;
	for (TActorIterator<ACitizen> It(GetWorld()); It; ++It)
	{
		const FVector ToMiddle = It->GetMiddle() - Nozzle;
		const double Along = FVector::DotProduct(ToMiddle, Way);
		if (Along < 0.0 || Along > FMath::Min(FlameReach, Far + 40.0) || (ToMiddle - Way * Along).Size() > 42.0 + 0.12 * Along)
		{
			continue;
		}
		Fire->SetAlight(*It, 8.f);
		It->BurnOn(0.02f, &Hasan);
		if (CrimePause <= 0.f)
		{
			CrimePause = 2.f;
			if (APolice* Police = APolice::Get(GetWorld()))
			{
				Police->NoteCrime(ECrime::Blast, It->GetActorLocation(), *It);
			}
		}
	}

	// ---- Where it touches something: soot, petrol, and what is left of the paint goes on burning on the ground ----
	Fire->Ignite(Nozzle + Way * FMath::Min(Far, 0.8 * FlameReach), 45.f, &Hasan);
	if (Hit.bHit && Hit.Target && !Cast<ACitizen>(Hit.Actor))
	{
		UPaintMarksComponent::AddSpot(Hit.Target, Hit.Point, Hit.Normal, FLinearColor(0.006f, 0.005f, 0.005f), static_cast<float>(16.0 + 0.05 * Far), 0.12f);
		GroundPause -= 0.05f;
		if (Hit.Normal.Z > 0.7 && GroundPause <= 0.f)
		{
			GroundPause = 0.3f;
			Fire->Pour(Hit.Point, 15.f);
			Fire->Ignite(Hit.Point, 20.f, &Hasan);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Every picture
// ---------------------------------------------------------------------------------------------

void ASprayCloud::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SincePuff += DeltaSeconds;
	const bool bOn = SincePuff < 0.12f;
	Hiss->Wanted = bOn ? (bFlame ? 1.f : 0.75f) : 0.f;
	Glow->SetIntensity(bOn && bFlame ? FMath::FRandRange(9000.f, 15000.f) : 0.f);
	if (!bAnyMist)
	{
		return;
	}
	bAnyMist = false;
	for (FMistDrop& Drop : Drops)
	{
		Drop.Age += DeltaSeconds;
		Drop.Speed *= FMath::Exp(-4.5 * DeltaSeconds);
		Drop.Room -= Drop.Speed.Size() * DeltaSeconds;
		if (Drop.Room <= 0.0)
		{
			// Here is the wall
			Drop.Speed = FVector::ZeroVector;
		}
		Drop.Place += Drop.Speed * DeltaSeconds;
		bAnyMist |= Drop.Age < Drop.Life;
	}
	Draw();
}

void ASprayCloud::Draw()
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const FVector Eye = Player && Player->PlayerCameraManager ? Player->PlayerCameraManager->GetCameraLocation() : GetActorLocation() - FVector(300.0, 0.0, 0.0);
	TArray<FVector> Positions;
	Positions.Reserve(NumMistDrops * 4);
	for (const FMistDrop& Drop : Drops)
	{
		const double Part = FMath::Clamp(Drop.Age / Drop.Life, 0.f, 1.f);
		// Thinner and thinner: it grows, and then shrinks to nothing
		const double Size = Part >= 1.0 ? 0.0 : (3.0 + 30.0 * Part) * FMath::Min(1.0, 3.0 * (1.0 - Part));
		const FVector Middle = Drop.Place - GetActorLocation();
		const FVector ToEye = (Eye - Drop.Place).GetSafeNormal();
		const FVector Side = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), ToEye).GetSafeNormal() * Size;
		const FVector Above = FVector::CrossProduct(ToEye, Side);
		Positions.Append({ Middle - Side - Above, Middle + Side - Above, Middle + Side + Above, Middle - Side + Above });
	}
	TArray<FVector> Normals;
	Normals.Init(FVector(0.0, 0.0, 1.0), Positions.Num());
	Mist->UpdateMeshSection(0, Positions, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
}
