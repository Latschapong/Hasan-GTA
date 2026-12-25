// Grand Theft Automechatroniker

#include "CarNitrous.h"
#include "AutoMaterials.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanWeapons.h"
#include "WaterSound.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
	/** Seconds that a full bottle lasts, and that an empty one needs */
	constexpr float NitrousLasts = 4.f;
	constexpr float NitrousReturns = 48.f;
	/** An empty bottle first has to have this much again */
	constexpr float NitrousLeast = 0.2f;

	/** Where the pipe ends, in the car (see car.py). Down and to the right */
	const FVector NitrousPipe(-216.0, 48.0, 23.8 + HasanCarShape::GroundHeight);
	/** Quads of the flame: blue near the pipe, then yellow and red */
	constexpr int32 NumBlueQuads = 3;
	constexpr int32 NumRedQuads = 5;
}

void UCarNitrousComponent::Fit(bool bNewFitted)
{
	bFitted = bNewFitted;
	bPressed = false;
	bEmpty = false;
	Tank = 1.f;
}

void UCarNitrousComponent::MakeFlames()
{
	AHasanCar* Car = CastChecked<AHasanCar>(GetOwner());
	Flames = NewObject<UProceduralMeshComponent>(Car);
	Flames->SetupAttachment(Car->BodyMesh);
	Flames->SetRelativeLocation(NitrousPipe);
	Flames->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flames->SetCastShadow(false);
	Flames->RegisterComponent();
	for (int32 Section = 0; Section < 2; ++Section)
	{
		const int32 Quads = Section == 0 ? NumBlueQuads : NumRedQuads;
		TArray<FVector> Corners;
		TArray<FVector> Outs;
		TArray<FVector2D> UVs;
		TArray<int32> Triangles;
		Corners.Init(FVector::ZeroVector, Quads * 4);
		Outs.Init(FVector(0.0, 0.0, 1.0), Quads * 4);
		for (int32 Quad = 0; Quad < Quads; ++Quad)
		{
			UVs.Append({ FVector2D(0.0, 0.0), FVector2D(1.0, 0.0), FVector2D(1.0, 1.0), FVector2D(0.0, 1.0) });
			for (const int32 Step : { 0, 1, 2, 0, 2, 3 })
			{
				Triangles.Add(Quad * 4 + Step);
			}
		}
		Flames->CreateMeshSection(Section, Corners, Triangles, Outs, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
		if (UMaterialInterface* Soft = AutoMaterials::SoftPuff())
		{
			UMaterialInstanceDynamic* Look = UMaterialInstanceDynamic::Create(Soft, this);
			Look->SetVectorParameterValue(TEXT("Color"), Section == 0 ? FLinearColor(0.9f, 1.9f, 7.f, 0.9f) : FLinearColor(7.f, 2.2f, 0.4f, 0.75f));
			Flames->SetMaterial(Section, Look);
		}
	}

	Glow = NewObject<UPointLightComponent>(Car);
	Glow->SetupAttachment(Car->BodyMesh);
	Glow->SetRelativeLocation(NitrousPipe + FVector(-45.0, 0.0, 12.0));
	Glow->SetLightColor(FLinearColor(1.f, 0.52f, 0.3f));
	Glow->SetAttenuationRadius(620.f);
	Glow->SetIntensity(0.f);
	Glow->SetCastShadows(false);
	Glow->RegisterComponent();

	Hiss = NewObject<UWaterSoundComponent>(Car);
	Hiss->Recording = EHissingSound::Spray;
	Hiss->Pace = 0.5f;
	Hiss->RegisterComponent();
}

void UCarNitrousComponent::Update(float DeltaSeconds, bool bEngine)
{
	if (!bFitted && Push <= 0.f)
	{
		return;
	}
	const AHasanCar& Car = *CastChecked<AHasanCar>(GetOwner());

	// ---- The bottle ----
	const bool bWasBlowing = bBlows;
	bBlows = bFitted && bPressed && bEngine && !bEmpty && Tank > 0.f;
	if (bBlows)
	{
		Tank = FMath::Max(0.f, Tank - DeltaSeconds / NitrousLasts);
		bEmpty = Tank <= 0.f;
	}
	else
	{
		Tank = FMath::Min(1.f, Tank + DeltaSeconds / NitrousReturns);
		bEmpty = bEmpty && Tank < NitrousLeast;
	}
	Push = FMath::FInterpConstantTo(Push, bBlows ? 1.f : 0.f, DeltaSeconds, bBlows ? 5.f : 3.f);
	if (Push <= 0.f && !Flames)
	{
		return;
	}
	if (!Flames)
	{
		MakeFlames();
	}

	// ---- What comes out at the back ----
	const FVector Pipe = Car.GetActorTransform().TransformPosition(NitrousPipe);
	if (bBlows != bWasBlowing)
	{
		UHasanWeaponsComponent::PlayAt(GetWorld(), bBlows ? EGunSound::Ignite : EGunSound::EngineCough, Pipe, bBlows ? 0.9f : 0.5f);
		Bang = 1.f;
	}
	BangPause -= DeltaSeconds;
	if (bBlows && BangPause <= 0.f)
	{
		BangPause = FMath::FRandRange(0.05f, 0.16f);
		Bang = FMath::FRandRange(0.55f, 1.f);
	}
	Bang = FMath::Max(0.f, Bang - 4.f * DeltaSeconds);
	Hiss->Wanted = 0.9f * Push;
	Glow->SetIntensity(Push * (2500.f + 9000.f * Bang));
	Flames->SetVisibility(Push > 0.f);
	if (Push > 0.f)
	{
		DrawFlames(Car);
	}
}

void UCarNitrousComponent::DrawFlames(const AHasanCar& Car)
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const FTransform& Place = Flames->GetComponentTransform();
	const FVector Eye = Player && Player->PlayerCameraManager ? Place.InverseTransformPosition(Player->PlayerCameraManager->GetCameraLocation()) : FVector(-600.0, 0.0, 200.0);
	const double Long = (38.0 + 62.0 * Bang) * Push;
	// A row of soft spots, thick near the pipe and thin at the tip. Every picture a bit different
	for (int32 Section = 0; Section < 2; ++Section)
	{
		const int32 Quads = Section == 0 ? NumBlueQuads : NumRedQuads;
		TArray<FVector> Corners;
		TArray<FVector> Outs;
		Corners.Reserve(Quads * 4);
		for (int32 Quad = 0; Quad < Quads; ++Quad)
		{
			const double Part = (Quad + 0.5) / Quads;
			const double Out = Section == 0 ? 0.32 * Long * Part : Long * (0.2 + 0.8 * Part);
			const double Size = (Section == 0 ? 7.5 - 2.5 * Part : 15.0 * (1.0 - 0.72 * Part)) * FMath::FRandRange(0.85, 1.2) * (0.6 + 0.4 * Push);
			const FVector Middle(-Out, FMath::FRandRange(-2.0, 2.0) * Part, 7.0 * Part * Part + FMath::FRandRange(-2.0, 2.0) * Part);
			const FVector ToEye = (Eye - Middle).GetSafeNormal();
			const FVector Side = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), ToEye).GetSafeNormal() * Size;
			const FVector Above = FVector::CrossProduct(ToEye, Side);
			Corners.Append({ Middle - Side - Above, Middle + Side - Above, Middle + Side + Above, Middle - Side + Above });
		}
		Outs.Init(FVector(0.0, 0.0, 1.0), Corners.Num());
		Flames->UpdateMeshSection(Section, Corners, Outs, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
	}
}
