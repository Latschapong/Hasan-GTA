// Grand Theft Automechatroniker

#include "Helicopter.h"
#include "Automechatroniker.h"
#include "AutoMaterials.h"
#include "AutoModel.h"
#include "CrashEffects.h"
#include "Explosive.h"
#include "HelicopterSound.h"
#include "StreetPeople.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	// The places from Tools/Blender/helicopter.py. The origin of the actor is in the middle of the cabin
	const FVector HeliModelPlace(0.0, 0.0, -70.0);
	const FVector HeliRotorPlace(0.0, 0.0, 212.0);
	const FVector HeliTailPlace(-598.0, 0.0, 168.0);
	const FVector HeliLampPlace(226.0, 0.0, -28.0);
	/** From the origin down to the skids */
	constexpr double HeliBelly = 138.0;

	/** How high above him, and how far beside him (cm) */
	constexpr double HeliHeight = 3300.0;
	constexpr double HeliRound = 2600.0;
	constexpr double HeliTopSpeed = 6200.0;
	constexpr double HeliPush = 1500.0;
	/** Half the opening angle of the light (degrees) */
	constexpr double HeliBeamAngle = 5.6;
	constexpr double HeliBeamLength = 11000.0;
	constexpr float HeliWreckStays = 90.f;
	const FLinearColor HeliLightColor(1.f, 0.95f, 0.82f);
}

AHelicopter::AHelicopter()
{
	PrimaryActorTick.bCanEverTick = true;

	Hull = CreateDefaultSubobject<UBoxComponent>(TEXT("Hull"));
	Hull->InitBoxExtent(FVector(210.0, 80.0, 90.0));
	Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hull->SetCollisionProfileName(TEXT("BlockAll"));
	Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision); // only the wreck is in the way
	SetRootComponent(Hull);

	Body = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Hull);
	Body->SetRelativeLocation(HeliModelPlace);
	Rotor = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Rotor"));
	Rotor->SetupAttachment(Body);
	Rotor->SetRelativeLocation(HeliRotorPlace);
	TailRotor = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("TailRotor"));
	TailRotor->SetupAttachment(Body);
	TailRotor->SetRelativeLocation(HeliTailPlace);
	Lamp = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(Body);
	Lamp->SetRelativeLocation(HeliLampPlace);

	Light = CreateDefaultSubobject<USpotLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Lamp);
	Light->SetRelativeLocation(FVector(22.0, 0.0, 0.0));
	Light->SetLightColor(HeliLightColor);
	Light->SetInnerConeAngle(static_cast<float>(HeliBeamAngle) - 1.4f);
	Light->SetOuterConeAngle(static_cast<float>(HeliBeamAngle));
	Light->SetAttenuationRadius(static_cast<float>(HeliBeamLength));
	Light->SetIntensity(1600000.f);
	Light->SetCastShadows(true);

	Beam = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Beam"));
	Beam->SetupAttachment(Hull);
	Glare = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Glare"));
	Glare->SetupAttachment(Hull);
	for (UProceduralMeshComponent* Part : { Body.Get(), Rotor.Get(), TailRotor.Get(), Lamp.Get(), Beam.Get(), Glare.Get() })
	{
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
	}
	// The lamp must not stand in its own light
	Lamp->SetCastShadow(false);
	Beam->SetCastShadow(false);
	Glare->SetCastShadow(false);

	Sound = CreateDefaultSubobject<UHelicopterSoundComponent>(TEXT("Sound"));
}

AHelicopter* AHelicopter::Send(UWorld* World, const FVector& Place)
{
	if (!World)
	{
		return nullptr;
	}
	const double From = FMath::FRandRange(0.f, 360.f);
	const FVector Away = FRotator(0.0, From, 0.0).Vector();
	AHelicopter* Heli = World->SpawnActor<AHelicopter>(AHelicopter::StaticClass(), Place + Away * 30000.0 + FVector(0.0, 0.0, 9000.0), FRotator(0.0, From + 180.0, 0.0), FActorSpawnParameters());
	if (Heli)
	{
		AutoModels::Build(Heli->Body, AutoModels::Helicopter(0));
		AutoModels::Build(Heli->Rotor, AutoModels::Helicopter(1));
		AutoModels::Build(Heli->TailRotor, AutoModels::Helicopter(2));
		AutoModels::Build(Heli->Lamp, AutoModels::Helicopter(3));
		Heli->BuildLight();
		Heli->Focus = Place;
		Heli->Spot = Place + Away * 2500.0;
		Heli->RoundAngle = From;
		Heli->Speed = Away * -4500.0;
		Heli->WantedHeight = Place.Z + HeliHeight;
	}
	return Heli;
}

void AHelicopter::BuildLight()
{
	UMaterialInterface* Puff = AutoMaterials::SoftPuff();

	// ---- The beam: 1 long and 1 wide at the far end, stretched when it shines ----
	{
		TArray<FVector> Corners;
		TArray<FVector> Outs;
		TArray<FVector2D> UVs;
		TArray<int32> Triangles;
		constexpr int32 Steps = 14;
		for (int32 Step = 0; Step <= Steps; ++Step)
		{
			const double Along = static_cast<double>(Step) / Steps;
			const double Half = FMath::Lerp(0.04, 1.0, Along);
			for (const double Side : { -1.0, 0.0, 1.0 })
			{
				Corners.Add(FVector(Along, Side * Half, 0.0));
				Outs.Add(FVector(0.0, 0.0, 1.0));
				UVs.Add(FVector2D(FMath::Lerp(0.02, 0.98, Along), 0.5 + 0.48 * Side));
			}
			for (int32 Strip = 0; Step < Steps && Strip < 2; ++Strip)
			{
				const int32 First = Step * 3 + Strip;
				Triangles.Append({ First, First + 1, First + 4, First, First + 4, First + 3 });
			}
		}
		Beam->CreateMeshSection(0, Corners, Triangles, Outs, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);

		static TStrongObjectPtr<UTexture2D> Haze;
		if (!Haze.IsValid())
		{
			// Bright at the lamp, gone at the ground, soft on both sides
			constexpr int32 Size = 64;
			TArray<FColor> Pixels;
			Pixels.SetNumUninitialized(Size * Size);
			for (int32 Y = 0; Y < Size; ++Y)
			{
				for (int32 X = 0; X < Size; ++X)
				{
					const float Along = (X + 0.5f) / Size;
					const float Side = FMath::Abs((Y + 0.5f) / Size * 2.f - 1.f);
					const float Across = FMath::Square(1.f - FMath::Square(Side));
					const float Value = Across * FMath::Pow(1.f - Along, 1.3f) * FMath::Min(1.f, Along * 25.f);
					const uint8 Grey = static_cast<uint8>(255.f * FMath::Clamp(Value, 0.f, 1.f));
					Pixels[Y * Size + X] = FColor(Grey, Grey, Grey, 255);
				}
			}
			Haze.Reset(AutoMaterials::MakePicture(MoveTemp(Pixels), Size));
		}
		if (UMaterialInstanceDynamic* Material = Puff ? UMaterialInstanceDynamic::Create(Puff, this) : nullptr)
		{
			Material->SetTextureParameterValue(TEXT("Picture"), Haze.Get());
			Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(HeliLightColor.R * 1.6f, HeliLightColor.G * 1.6f, HeliLightColor.B * 1.6f, 0.34f));
			Material->SetScalarParameterValue(TEXT("Soft"), 120.f);
			Beam->SetMaterial(0, Material);
		}
	}

	// ---- The glare ----
	TArray<FVector> Corners;
	TArray<FVector> Outs;
	TArray<FVector2D> UVs;
	for (const FVector2D& Corner : { FVector2D(-1.0, -1.0), FVector2D(1.0, -1.0), FVector2D(1.0, 1.0), FVector2D(-1.0, 1.0) })
	{
		Corners.Add(FVector(0.0, Corner.X, Corner.Y));
		Outs.Add(FVector(1.0, 0.0, 0.0));
		UVs.Add((Corner + FVector2D(1.0, 1.0)) * 0.5);
	}
	Glare->CreateMeshSection(0, Corners, { 0, 1, 2, 0, 2, 3 }, Outs, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
	GlareMaterial = Puff ? UMaterialInstanceDynamic::Create(Puff, this) : nullptr;
	if (GlareMaterial)
	{
		GlareMaterial->SetScalarParameterValue(TEXT("Soft"), 4.f);
		Glare->SetMaterial(0, GlareMaterial);
	}
}

void AHelicopter::GetVisibleMeshes(TArray<UProceduralMeshComponent*>& OutMeshes) const
{
	OutMeshes.Append({ Body.Get(), TailRotor.Get(), Lamp.Get() });
}

FVector AHelicopter::GetEye() const
{
	return Lamp->GetComponentLocation();
}

void AHelicopter::Watch(const FVector& Place, const FVector& PlaceSpeed, double NewSearchRadius)
{
	if (NewSearchRadius <= 0.0 || SearchRadius <= 0.0 || (Place - Focus).SizeSquared2D() > 1.0e6)
	{
		SearchTime = 0.f;
	}
	Focus = Place;
	FocusSpeed = PlaceSpeed;
	SearchRadius = NewSearchRadius;
}

bool AHelicopter::IsLit(const FVector& Place) const
{
	const FVector Eye = GetEye();
	const FVector Way = Place - Eye;
	const double Far = Way.Size();
	// The edge is soft: they need a bit more than the last ray
	return Health > 0.f && Far < HeliBeamLength * 0.85 && FVector::DotProduct(Way / FMath::Max(Far, 1.0), (Spot - Eye).GetSafeNormal()) > FMath::Cos(FMath::DegreesToRadians(HeliBeamAngle * 0.9));
}

double AHelicopter::FindGround(const FVector& Place, double From) const
{
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(HeliGround), /*bTraceComplex*/ false, this);
	FHitResult Hit;
	const FVector Top(Place.X, Place.Y, From);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Top, Top - FVector(0.0, 0.0, 30000.0), FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams))
	{
		return Hit.ImpactPoint.Z;
	}
	return Focus.Z - 100.0;
}

void AHelicopter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (WreckTime >= 0.f)
	{
		WreckTime += DeltaSeconds;
		SmokePause -= DeltaSeconds;
		ACrashEffects* Effects = ACrashEffects::Get(GetWorld());
		if (Effects && SmokePause <= 0.f && WreckTime < 45.f)
		{
			SmokePause = 0.09f;
			const FVector Place = GetActorTransform().TransformPosition(FVector(FMath::FRandRange(-150.f, 120.f), FMath::FRandRange(-60.f, 60.f), 40.0));
			Effects->AddFlame(Place, FVector(0.0, 0.0, 90.0), 60.f * (1.f - WreckTime / 60.f));
			Effects->AddSmoke(Place + FVector(0.0, 0.0, 110.0), FVector::ZeroVector, 1.f);
		}
		const AStreetPeople* People = AStreetPeople::Find(GetWorld());
		if (WreckTime > HeliWreckStays && (!People || !People->IsInView(GetActorLocation())))
		{
			Destroy();
		}
		return;
	}

	// ---- The rotors ----
	RotorAngle = FMath::Fmod(RotorAngle + 1630.f * RotorPace * DeltaSeconds, 360.f);
	Rotor->SetRelativeRotation(FRotator(0.0, RotorAngle, 0.0));
	TailRotor->SetRelativeRotation(FRotator(FMath::Fmod(-RotorAngle * 3.0, 360.0), 0.0, 0.0));

	if (Health > 0.f)
	{
		Fly(DeltaSeconds);
	}
	else
	{
		Fall(DeltaSeconds);
	}
	if (WreckTime < 0.f)
	{
		UpdateLight(DeltaSeconds);
	}

	// ---- What one hears: higher while it comes closer ----
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->PlayerCameraManager)
	{
		const FVector ToEar = (Player->PlayerCameraManager->GetCameraLocation() - GetActorLocation()).GetSafeNormal();
		Sound->Pace = static_cast<float>(FMath::Clamp(1.0 + FVector::DotProduct(ToEar, Speed) / 34000.0, 0.8, 1.2)) * (0.6f + 0.4f * RotorPace);
	}
}

void AHelicopter::Fly(float DeltaSeconds)
{
	const FVector Here = GetActorLocation();

	// ---- Where to? In circles around him. If he drives: behind him, a little ahead of where he is now ----
	const double Pace = FocusSpeed.Size2D();
	RoundAngle += DeltaSeconds * 13.0;
	FVector Side = FRotator(0.0, RoundAngle, 0.0).Vector();
	if (Pace > 700.0)
	{
		const FVector Behind = -FocusSpeed.GetSafeNormal2D();
		Side = (Behind + FVector(-Behind.Y, Behind.X, 0.0) * 0.45).GetSafeNormal();
		RoundAngle = Side.Rotation().Yaw;
	}
	FVector Goal = Focus + FocusSpeed * 0.9 + Side * HeliRound;
	if (bGoesHome)
	{
		Goal = Here + Speed.GetSafeNormal2D() * 9000.0;
	}

	// ---- Over the roofs and the hills ----
	GroundPause -= DeltaSeconds;
	if (GroundPause <= 0.f)
	{
		GroundPause = 0.2f;
		const double Top = Here.Z + 5000.0;
		const FVector Soon = Here + Speed * FVector(1.6, 1.6, 0.0);
		const double Below = FMath::Max3(FindGround(Here, Top), FindGround((Here + Soon) * 0.5, Top), FindGround(Soon, Top));
		WantedHeight = FMath::Max(Below + 1700.0, bGoesHome ? Below + 7000.0 : Focus.Z + HeliHeight);
	}

	FVector Wanted = (Goal - Here) * 0.7 + (bGoesHome ? FVector::ZeroVector : FocusSpeed * 0.8);
	Wanted.Z = 0.0;
	Wanted = Wanted.GetClampedToMaxSize(HeliTopSpeed);
	const FVector Push = ((Wanted - FVector(Speed.X, Speed.Y, 0.0)) * 1.1).GetClampedToMaxSize(HeliPush);
	Speed += Push * DeltaSeconds;
	const double Climb = FMath::Clamp((WantedHeight - Here.Z) * 0.8, -900.0, 1900.0);
	Speed.Z += FMath::Clamp(Climb - Speed.Z, -1100.0 * DeltaSeconds, 1500.0 * DeltaSeconds);
	SetActorLocation(Here + Speed * DeltaSeconds);

	// Fast: the nose points where it flies. Slow: towards him
	const FVector ToFocus = Focus - Here;
	const FVector Look = Speed.Size2D() > 2400.0 || bGoesHome || ToFocus.Size2D() < 600.0 ? Speed : ToFocus;
	Lean(Push, Look.Rotation().Yaw, DeltaSeconds);

	// ---- Hit, but still in the air ----
	SmokePause -= DeltaSeconds;
	if (Health < 0.6f && SmokePause <= 0.f)
	{
		SmokePause = 0.05f + 0.2f * Health;
		if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
		{
			Effects->AddSmoke(Body->GetComponentTransform().TransformPosition(FVector(-120.0, 0.0, 195.0)), Speed * 0.4, 1.f - Health);
		}
	}

	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (bGoesHome && Player && Player->PlayerCameraManager && (Player->PlayerCameraManager->GetCameraLocation() - Here).Size2D() > 27000.0)
	{
		Destroy();
	}
}

void AHelicopter::Lean(const FVector& Push, double WantedYaw, float DeltaSeconds)
{
	const FRotator Now = GetActorRotation();
	const FVector Local = FRotator(0.0, Now.Yaw, 0.0).UnrotateVector(Push + FVector(Speed.X, Speed.Y, 0.0) * 0.12);
	const double Pitch = FMath::Clamp(-Local.X / HeliPush * 17.0, -20.0, 17.0);
	const double Roll = FMath::Clamp(Local.Y / HeliPush * 20.0, -24.0, 24.0);
	const double Turn = FMath::Clamp(FRotator::NormalizeAxis(WantedYaw - Now.Yaw) * 1.4, -70.0, 70.0);
	const double Soft = 1.0 - FMath::Exp(-2.4 * DeltaSeconds);
	SetActorRotation(FRotator(FMath::Lerp(Now.Pitch, Pitch, Soft), Now.Yaw + Turn * DeltaSeconds, FMath::Lerp(Now.Roll, Roll, Soft)));
}

void AHelicopter::UpdateLight(float DeltaSeconds)
{
	// ---- Who holds the lamp needs a moment to follow him ----
	FVector Wanted = Focus + FocusSpeed * 0.15;
	if (SearchRadius > 0.0)
	{
		// From the last place outwards in a spiral, and then again
		// Every round lies next to the one before, at an even pace. It starts when the helicopter is there
		SearchTime = (GetActorLocation() - Focus).Size2D() < 5000.0 ? SearchTime + DeltaSeconds : 0.f;
		constexpr double RoundGap = 700.0;
		constexpr double SearchPace = 1250.0;
		const double Longest = FMath::Square(SearchRadius * 0.85) * UE_DOUBLE_PI / (RoundGap * SearchPace);
		const double Turned = FMath::Sqrt(4.0 * UE_DOUBLE_PI * SearchPace / RoundGap * FMath::Fmod(static_cast<double>(SearchTime), Longest));
		Wanted = Focus + FRotator(0.0, FMath::RadiansToDegrees(Turned), 0.0).Vector() * (RoundGap * Turned / (2.0 * UE_DOUBLE_PI));
	}
	const FVector ToWanted = Wanted - Spot;
	const double HandPace = FMath::Min(ToWanted.Size() * 2.6, SearchRadius > 0.0 ? 1900.0 : FMath::Max(1900.0, FocusSpeed.Size() * 1.25 + 700.0));
	Spot += ToWanted.GetSafeNormal() * FMath::Min(HandPace * DeltaSeconds, ToWanted.Size());

	const bool bShines = Health > 0.f && !bGoesHome;
	Light->SetVisibility(bShines);
	Beam->SetVisibility(bShines);
	const FVector Eye = GetEye();
	const FVector Way = (Spot - Eye).GetSafeNormal();
	const double Far = (Spot - Eye).Size();
	Lamp->SetWorldRotation(FRotationMatrix::MakeFromXZ(Way, GetActorUpVector()).ToQuat());

	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!bShines || !Player || !Player->PlayerCameraManager)
	{
		Glare->SetVisibility(false);
		return;
	}
	const FVector ToCamera = Player->PlayerCameraManager->GetCameraLocation() - Eye;
	const double HalfWidth = Far * FMath::Tan(FMath::DegreesToRadians(HeliBeamAngle));
	Beam->SetWorldTransform(FTransform(FRotationMatrix::MakeFromXZ(Way, ToCamera).ToQuat(), Eye + Way * 18.0, FVector(Far * 0.97, HalfWidth, 1.0)));

	// ---- The glare: only for somebody who stands in the light or close to it ----
	const double Facing = FVector::DotProduct(ToCamera.GetSafeNormal(), Way);
	const float Shine = static_cast<float>(FMath::Square(FMath::Clamp((Facing - 0.90) / 0.10, 0.0, 1.0)));
	Glare->SetVisibility(Shine > 0.01f);
	if (Shine > 0.01f && GlareMaterial)
	{
		const double Size = (26.0 + 0.02 * ToCamera.Size()) * (0.4 + 0.6 * Shine);
		Glare->SetWorldTransform(FTransform(ToCamera.Rotation().Quaternion(), Eye + ToCamera.GetSafeNormal() * 45.0, FVector(1.0, Size, Size)));
		GlareMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(2.1f, 1.95f, 1.65f, 0.7f * Shine));
	}
}

void AHelicopter::TakeBullet(const FVector& Point, float Power)
{
	// The engine is under the rotor. Everything else only gets holes
	const FVector Local = Body->GetComponentTransform().InverseTransformPosition(Point);
	const bool bEngine = Local.Z > 145.0 && Local.X > -190.0 && Local.X < 110.0;
	const bool bTail = Local.X < -520.0;
	Hurt(Power * (bEngine ? 0.10f : bTail ? 0.08f : 0.032f));
}

void AHelicopter::TakeBlast(const FVector& Place, float Power, double Radius)
{
	const FVector Local = Body->GetComponentTransform().InverseTransformPosition(Place);
	const FVector Nearest(FMath::Clamp(Local.X, -620.0, 250.0), FMath::Clamp(Local.Y, -80.0, 80.0), FMath::Clamp(Local.Z, -60.0, 200.0));
	const double Strength = Power * FMath::Clamp(1.0 - (Local - Nearest).Size() / Radius, 0.0, 1.0);
	Hurt(static_cast<float>(1.6 * Strength));
}

void AHelicopter::Hurt(float Amount)
{
	if (Health <= 0.f || Amount <= 0.f)
	{
		return;
	}
	Health -= Amount;
	if (Health <= 0.f)
	{
		Health = 0.f;
		SpinSpeed = FMath::FRand() < 0.5f ? -60.0 : 60.0;
		UE_LOG(LogAuto, Log, TEXT("Police: the helicopter is going down"));
	}
}

void AHelicopter::Fall(float DeltaSeconds)
{
	// The tail rotor is gone: it spins faster and faster, and the engine burns
	SpinSpeed = FMath::Clamp(SpinSpeed * (1.0 + 0.9 * DeltaSeconds), -330.0, 330.0);
	RotorPace = FMath::Max(0.25f, RotorPace - 0.2f * DeltaSeconds);
	Speed.X *= FMath::Exp(-0.35 * DeltaSeconds);
	Speed.Y *= FMath::Exp(-0.35 * DeltaSeconds);
	Speed.Z = FMath::Max(-2600.0, Speed.Z - 620.0 * DeltaSeconds);
	const FRotator Now = GetActorRotation();
	const double Soft = 1.0 - FMath::Exp(-0.9 * DeltaSeconds);
	SetActorRotation(FRotator(FMath::Lerp(Now.Pitch, -24.0, Soft), Now.Yaw + SpinSpeed * DeltaSeconds, FMath::Lerp(Now.Roll, SpinSpeed > 0.0 ? 28.0 : -28.0, Soft)));

	SmokePause -= DeltaSeconds;
	if (SmokePause <= 0.f)
	{
		SmokePause = 0.03f;
		if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
		{
			const FVector Engine = Body->GetComponentTransform().TransformPosition(FVector(-90.0, 0.0, 190.0));
			Effects->AddFlame(Engine, Speed * 0.5, 55.f);
			Effects->AddSmoke(Engine + FVector(0.0, 0.0, 60.0), Speed * 0.25, 1.f);
		}
	}

	const FVector From = GetActorLocation();
	const FVector To = From + Speed * DeltaSeconds;
	const FVector Down = (To - From).GetSafeNormal();
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(HeliFall), /*bTraceComplex*/ false, this);
	FHitResult Ground;
	if (GetWorld()->LineTraceSingleByObjectType(Ground, From, To + Down * HeliBelly, FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams))
	{
		if (Ground.ImpactNormal.Z > 0.5)
		{
			SetActorLocation(Ground.ImpactPoint + FVector(0.0, 0.0, 75.0));
			HitGround();
			return;
		}
		// A wall: it slides down along it
		Speed -= Ground.ImpactNormal * FVector::DotProduct(Speed, Ground.ImpactNormal);
		SetActorLocation(From + Speed * DeltaSeconds);
		return;
	}
	SetActorLocation(To);
	if (To.Z < Focus.Z - 20000.0)
	{
		Destroy(); // fell out of the world
	}
}

void AHelicopter::HitGround()
{
	WreckTime = 0.f;
	Speed = FVector::ZeroVector;
	Sound->Wanted = 0.f;
	Light->SetVisibility(false);
	Beam->SetVisibility(false);
	Glare->SetVisibility(false);
	AutoModels::Burn(Body, AutoModels::Helicopter(0));
	AutoModels::Burn(Rotor, AutoModels::Helicopter(1));
	AutoModels::Burn(TailRotor, AutoModels::Helicopter(2));
	AutoModels::Burn(Lamp, AutoModels::Helicopter(3));
	// Lies on its side, the rotor broke against the ground
	const FRotator Now = GetActorRotation();
	SetActorRotation(FRotator(-6.0, Now.Yaw, Now.Roll > 0.0 ? 38.0 : -38.0));
	Rotor->SetRelativeRotation(FRotator(0.0, RotorAngle, 9.0));
	Hull->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

	const FVector Place = GetActorLocation();
	AExplosive::Explode(GetWorld(), Place, 1.7f, this);
	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const FVector Out = FRotator(0.0, 90.0 * Index + FMath::FRandRange(0.f, 60.f), 0.0).Vector();
			Effects->AddChips(Place + Out * 90.0, Out + FVector(0.0, 0.0, 0.9), FVector::ZeroVector, Index % 2 == 0 ? FLinearColor(0.55f, 0.56f, 0.54f) : FLinearColor(0.02f, 0.02f, 0.022f), 14, 7.f);
			Effects->AddSparks(Place + Out * 60.0, Out + FVector(0.0, 0.0, 0.6), FVector::ZeroVector, 25, 1.6f);
		}
	}
	UE_LOG(LogAuto, Log, TEXT("Police: the helicopter has crashed"));
}
