// Grand Theft Automechatroniker

#include "SpeedCamera.h"
#include "AutoMaterials.h"
#include "AutoModel.h"
#include "Automechatroniker.h"
#include "CrashEffects.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "LoosePart.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/RadarCabinet.inl"
#include "ModelData/RadarFoot.inl"

namespace
{
	/** Half of the cabinet, and the middle of it above the ground (cm) */
	const FVector RadarHalf(24.0, 26.0, 62.0);
	const FVector RadarMiddle(0.0, 0.0, 75.0);
	const FVector RadarLens(27.0, 10.0, 118.0);
	const FVector RadarFlash(26.0, 0.0, 98.0);
	constexpr uint32 RadarFlashColor = 0xd9dde2;
	constexpr uint32 RadarLensColor = 0x11161f;
	/** It measures where the car passes this line (cm in front of it), and so far to the sides */
	constexpr double RadarLine = 1000.0;
	constexpr double RadarSide = 1100.0;
	/** Three pistol bullets */
	constexpr float RadarHolds = 1.1f;
	constexpr float RadarPause = 12.f;
	/** Two flashes, each so long (seconds) */
	constexpr float RadarFlashLength = 0.09f;
	constexpr float RadarFlashAgain = 0.2f;
	constexpr int32 RadarPhotoWide = 512;
	constexpr int32 RadarPhotoHigh = 320;
}

ASpeedCamera::ASpeedCamera()
{
	PrimaryActorTick.bCanEverTick = true;

	Foot = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Foot"));
	RootComponent = Foot;
	Foot->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Cabinet = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Cabinet"));
	Cabinet->SetupAttachment(RootComponent);
	Cabinet->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetupAttachment(RootComponent);
	Box->SetRelativeLocation(RadarMiddle);
	Box->InitBoxExtent(RadarHalf);
	Box->SetCollisionProfileName(TEXT("BlockAll"));
	// Cars take it with them: see Tick
	Box->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
	Box->SetGenerateOverlapEvents(false);
	Box->SetCanEverAffectNavigation(false);

	Shine = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Shine"));
	Shine->SetupAttachment(RootComponent);
	Shine->SetRelativeLocation(RadarFlash);
	Shine->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shine->SetCastShadow(false);
	Shine->SetVisibility(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(RadarFlash + FVector(45.0, 0.0, 10.0));
	Light->SetLightColor(FLinearColor(0.9f, 0.95f, 1.f));
	Light->SetAttenuationRadius(2600.f);
	Light->SetCastShadows(false);
	Light->SetIntensity(0.f);

	Eye = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Eye"));
	Eye->SetupAttachment(RootComponent);
	Eye->SetRelativeLocation(RadarLens);
	// Only when it is told to: a picture costs as much as a frame
	Eye->bCaptureEveryFrame = false;
	Eye->bCaptureOnMovement = false;
	Eye->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Eye->PostProcessSettings.bOverride_ColorSaturation = true;
	Eye->PostProcessSettings.ColorSaturation = FVector4(0.0, 0.0, 0.0, 1.0);
	Eye->PostProcessSettings.bOverride_ColorContrast = true;
	Eye->PostProcessSettings.ColorContrast = FVector4(1.0, 1.0, 1.0, 1.2);
	Eye->PostProcessSettings.bOverride_MotionBlurAmount = true;
	Eye->PostProcessSettings.MotionBlurAmount = 0.f;
}

ASpeedCamera* ASpeedCamera::Put(UWorld* World, const FVector& Ground, float Yaw, float LimitKmh, const FString& Road)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASpeedCamera* Camera = World->SpawnActor<ASpeedCamera>(ASpeedCamera::StaticClass(), Ground, FRotator(0.0, Yaw, 0.0), Params);
	if (Camera)
	{
		Camera->Limit = LimitKmh;
		Camera->RoadName = Road;
	}
	return Camera;
}

void ASpeedCamera::BeginPlay()
{
	Super::BeginPlay();

	AutoModels::Build(Foot, AutoData_RadarFoot::Model);
	AutoModels::Build(Cabinet, AutoData_RadarCabinet::Model);

	const TArray<FVector> Corners = { FVector(0.0, -150.0, -150.0), FVector(0.0, 150.0, -150.0), FVector(0.0, 150.0, 150.0), FVector(0.0, -150.0, 150.0) };
	const TArray<FVector> Outs = { FVector(1.0, 0.0, 0.0), FVector(1.0, 0.0, 0.0), FVector(1.0, 0.0, 0.0), FVector(1.0, 0.0, 0.0) };
	const TArray<FVector2D> UVs = { FVector2D(0.0, 0.0), FVector2D(1.0, 0.0), FVector2D(1.0, 1.0), FVector2D(0.0, 1.0) };
	Shine->CreateMeshSection(0, Corners, { 0, 1, 2, 0, 2, 3 }, Outs, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
	if (UMaterialInterface* Puff = AutoMaterials::SoftPuff())
	{
		ShineMaterial = UMaterialInstanceDynamic::Create(Puff, this);
		ShineMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(16.f, 17.f, 19.f, 0.95f));
		ShineMaterial->SetScalarParameterValue(TEXT("Soft"), 4.f);
		Shine->SetMaterial(0, ShineMaterial);
	}
	Shine->SetVisibility(false);
}

void ASpeedCamera::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateFlash(DeltaSeconds);
	Pause = FMath::Max(0.f, Pause - DeltaSeconds);
	if (bGone)
	{
		return;
	}
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		AHasanCar* Car = *It;
		const FVector Way = Car->GetActorLocation() - GetActorLocation();
		if (Way.SizeSquared2D() > FMath::Square(3000.0) || FMath::Abs(Way.Z) > 400.0)
		{
			continue;
		}
		const FVector Speed = Car->GetVelocity();

		// ---- Right into it ----
		const FVector Local = Car->GetActorTransform().InverseTransformVectorNoScale(-Way - Speed * (0.5 * DeltaSeconds));
		if (Speed.Size() > 45.0 && FMath::Abs(Local.X) < HasanCarShape::BodyExtent.X + 20.0 && FMath::Abs(Local.Y) < HasanCarShape::BodyExtent.Y + 20.0)
		{
			const AHasanCharacter* Who = nullptr;
			for (TActorIterator<AHasanCharacter> Him(GetWorld()); Him; ++Him)
			{
				Who = Car->IsDrivenBy(*Him) ? *Him : Who;
			}
			if (Who && Car->IsOwnedByHasan() && !bBroken)
			{
				FOffence Offence;
				Offence.Kind = EOffence::CameraKilled;
				Offence.Road = RoadName;
				Offence.Photo = LastPhoto;
				Who->Wallet->Report(Offence);
			}
			Car->Chassis->SetPhysicsLinearVelocity(Speed * 0.9);
			KnockOver(Speed * 0.7);
			return;
		}

		// ---- Over the line, towards the lens. Between two frames a fast car jumps ----
		if (bBroken || Pause > 0.f || !Car->HasDriver())
		{
			continue;
		}
		const FVector Here = GetActorTransform().InverseTransformVectorNoScale(Way);
		const FVector Step = GetActorTransform().InverseTransformVectorNoScale(Speed) * DeltaSeconds;
		const float Kmh = FMath::Abs(Car->GetSpeedKmh());
		if (Here.X <= RadarLine && Here.X - Step.X > RadarLine && FMath::Abs(Here.Y) < RadarSide && -Step.X > 0.7 * Step.Size() && Kmh > Limit + Tolerance)
		{
			Shoot(*Car, Kmh);
		}
	}
}

void ASpeedCamera::Shoot(AHasanCar& Car, float Kmh)
{
	Pause = RadarPause;
	FlashAge = 0.f;
	Flashed = &Car;
	FlashedKmh = Kmh;
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, GetActorTransform().TransformPosition(RadarLens), 0.9f);
	UE_LOG(LogAuto, Log, TEXT("Speed camera: %.0f km/h where %.0f are allowed"), Kmh, Limit);
	// At once, so that the picture already has it
	Light->SetIntensity(90000.f);
	Shine->SetVisibility(true);
}

void ASpeedCamera::UpdateFlash(float DeltaSeconds)
{
	if (AHasanCar* Car = Flashed.Get())
	{
		// The own flash does not belong into the picture
		Shine->SetVisibility(false);
		TakePhoto(Car->GetActorLocation() + FVector(0.0, 0.0, 15.0));
		// A letter goes to whoever owns the car. If he has stolen it, somebody else will be surprised
		for (TActorIterator<AHasanCharacter> Him(GetWorld()); Him; ++Him)
		{
			if (Car->IsDrivenBy(*Him) && Car->IsOwnedByHasan())
			{
				FOffence Offence;
				Offence.Kmh = FlashedKmh;
				Offence.Limit = Limit;
				Offence.Road = RoadName;
				Offence.Photo = LastPhoto;
				Him->Wallet->Report(Offence);
			}
		}
		Flashed = nullptr;
	}
	FlashAge += DeltaSeconds;
	const bool bOn = !bGone && !bBroken && (FlashAge < RadarFlashLength || (FlashAge > RadarFlashAgain && FlashAge < RadarFlashAgain + RadarFlashLength));
	Light->SetIntensity(bOn ? 90000.f : 0.f);
	Shine->SetVisibility(bOn);
}

void ASpeedCamera::TakePhoto(const FVector& Target)
{
	UTextureRenderTarget2D* Photo = NewObject<UTextureRenderTarget2D>(this);
	Photo->ClearColor = FLinearColor::Black;
	Photo->InitCustomFormat(RadarPhotoWide, RadarPhotoHigh, PF_B8G8R8A8, /*bInForceLinearGamma*/ false);
	Photo->UpdateResourceImmediate(true);

	const FVector Way = Target - Eye->GetComponentLocation();
	Eye->SetWorldRotation(Way.Rotation());
	// The car fills the picture, however far away it is
	Eye->FOVAngle = static_cast<float>(FMath::Clamp(FMath::RadiansToDegrees(2.0 * FMath::Atan2(270.0, FMath::Max(200.0, Way.Size()))), 12.0, 70.0));
	Eye->TextureTarget = Photo;
	Eye->CaptureScene();
	Eye->TextureTarget = nullptr;
	LastPhoto = TStrongObjectPtr<UTextureRenderTarget2D>(Photo);
}

void ASpeedCamera::TakeHit(const FVector& Point, float Power)
{
	Hurt += Power;
	if (!bBroken && !bGone && Hurt >= RadarHolds)
	{
		Break(Point);
	}
}

void ASpeedCamera::Break(const FVector& Point)
{
	bBroken = true;
	Flashed = nullptr;
	const FAutoModel& Model = AutoData_RadarCabinet::Model;
	for (int32 Section = 0; Section < Model.NumSections; ++Section)
	{
		const uint32 Color = Model.Sections[Section].Color;
		if (Color == RadarFlashColor || Color == RadarLensColor)
		{
			AutoModels::Paint(Cabinet, Section, FLinearColor(0.004f, 0.004f, 0.005f));
		}
	}
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitGlass, Point, 0.9f);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Zap, Point, 0.8f);
	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		const FVector Out = GetActorForwardVector();
		const FVector Glass = GetActorTransform().TransformPosition(RadarFlash);
		Effects->AddSparks(Glass, Out, FVector::ZeroVector, 26);
		Effects->AddChips(Glass, Out, FVector::ZeroVector, FLinearColor(0.6f, 0.65f, 0.7f), 14, 1.8f);
		Effects->AddSmoke(Glass, FVector::ZeroVector, 0.6f);
	}
}

void ASpeedCamera::KnockOver(const FVector& Push)
{
	if (bGone)
	{
		return;
	}
	const FVector Middle = GetActorTransform().TransformPosition(RadarMiddle);
	if (!bBroken)
	{
		Break(Middle);
	}
	bGone = true;
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shine->SetVisibility(false);
	Light->SetIntensity(0.f);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitMetal, Middle, 1.f);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Thud, Middle, 0.8f);
	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		Effects->AddSparks(GetActorTransform().TransformPosition(FVector(0.0, 0.0, 14.0)), FVector(0.0, 0.0, 1.0), Push * 0.3, 20);
	}
	// It turns over the edge that the push comes to
	const FVector Axis = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), Push.GetSafeNormal2D());
	ALoosePart::BreakOff(Cabinet, Push + FVector(0.0, 0.0, 120.0 + 0.18 * Push.Size()), Axis * FMath::Clamp(Push.Size() / 140.0, 1.0, 9.0) + FVector(0.0, 0.0, 1.5), 12.0);
}
