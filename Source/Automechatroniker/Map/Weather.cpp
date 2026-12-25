// Grand Theft Automechatroniker

#include "Weather.h"
#include "Automechatroniker.h"
#include "DayTime.h"
#include "GunSounds.h"
#include "IslandMap.h"
#include "IslandMaterials.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
	constexpr uint32 WeatherSeed = 2006;
	constexpr int32 NumDrops = 2600;
	constexpr float FogOfFog = 0.9f, FogOfRain = 0.12f, FogOfClouds = 0.03f;   // density; so high because the fog of the level lies 80 m below the streets
	constexpr float WetSeconds = 25.f, DrySeconds = 150.f;

	FAutoConsoleCommandWithWorldAndArgs WeatherCommand(
		TEXT("auto.Weather"),
		TEXT("Changes the weather: auto.Weather rain, storm, clouds, fog, sun, or auto"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			AWeather* Weather = AWeather::Find(World);
			if (!Weather || Args.Num() == 0)
			{
				return;
			}
			const FString Name = Args[0].ToLower();
			FWeatherAt New;
			if (Name == TEXT("rain") || Name == TEXT("storm"))
			{
				New.Rain = Name == TEXT("storm") ? 1.f : 0.5f;
				New.Clouds = 0.9f;
			}
			else if (Name == TEXT("clouds"))
			{
				New.Clouds = 0.85f;
			}
			else if (Name == TEXT("fog"))
			{
				New.Fog = 1.f;
			}
			else if (Name != TEXT("sun"))
			{
				Weather->Force(TOptional<FWeatherAt>());
				return;
			}
			Weather->Force(New);
		}));
}

// ---- Sound ----

void URainSoundComponent::MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume)
{
	Bytes.Reserve(Bytes.Num() + NumSamples * 2);
	for (int32 Index = 0; Index < NumSamples; ++Index)
	{
		// It comes and goes within a second or so
		Loud += (Rain - Loud) * 0.00003f;
		Muffle += (Roof - Muffle) * 0.0001f;
		const float Noise = Dice.FRandRange(-1.f, 1.f);
		Soft += (Noise - Soft) * FMath::Lerp(0.45f, 0.07f, Muffle);
		Deep += (Noise - Deep) * 0.015f;
		// Single drops close by
		if (Dice.FRand() < 0.0009f * Loud)
		{
			Drop = Dice.FRandRange(0.1f, 0.5f) * (1.f - 0.7f * Muffle);
		}
		Drop *= 0.985f;
		const float Level = ((Soft - Deep) * 0.16f + Deep * 0.5f + Drop * Noise * 0.3f) * FMath::Sqrt(Loud) * (1.f - 0.45f * Muffle) * Volume;
		const int16 Sample = static_cast<int16>(FMath::Clamp(Level, -1.f, 1.f) * 32000.f);
		Bytes.Add(static_cast<uint8>(Sample & 0xff));
		Bytes.Add(static_cast<uint8>((Sample >> 8) & 0xff));
	}
}

// ---- Weather ----

AWeather::AWeather()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;   // the camera has moved
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Drops = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Drops"));
	Drops->SetupAttachment(RootComponent);
	Drops->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Drops->SetCanEverAffectNavigation(false);
	Drops->SetCastShadow(false);
	Drops->SetVisibility(false);
	Drops->SetBoundsScale(3.f);

	Sound = CreateDefaultSubobject<URainSoundComponent>(TEXT("Sound"));
}

AWeather* AWeather::Find(const UWorld* World)
{
	if (World)
	{
		for (TActorIterator<AWeather> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void AWeather::Setup(AIslandMap* InMap, ADayTime* InClock)
{
	Map = InMap;
	Clock = InClock;
	FindFog();
	MakeRain();
}

void AWeather::FindFog()
{
	for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It; ++It)
	{
		Fog = It->GetComponent();
	}
	if (UExponentialHeightFogComponent* Component = Fog.Get())
	{
		Component->SetMobility(EComponentMobility::Movable);
		FogDensity = Component->FogDensity;
		FogTint = Component->SkyAtmosphereAmbientContributionColorScale;
	}
	else if (AExponentialHeightFog* Own = GetWorld()->SpawnActor<AExponentialHeightFog>())
	{
		Fog = Own->GetComponent();
		FogDensity = 0.f;
	}
	UE_LOG(LogAuto, Log, TEXT("Weather: fog of the level %.3f"), FogDensity);
}

void AWeather::MakeRain()
{
	DropMaterial = Cast<UMaterialInstanceDynamic>(IslandMaterials::GetRain(this));
	if (!DropMaterial)
	{
		return;
	}
	// Each drop is a thin upright strip at the middle. The material lets it fall through a box around the camera
	FRandomStream Dice(3);
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector2D> Across, Up;
	TArray<FVector> Normals;
	const TArray<FVector2D> None;
	for (int32 Drop = 0; Drop < NumDrops; ++Drop)
	{
		const double Angle = Dice.FRandRange(0.f, UE_PI), Long = Dice.FRandRange(14.f, 30.f), Thick = Dice.FRandRange(0.22f, 0.45f);
		const FVector Side(FMath::Cos(Angle) * Thick, FMath::Sin(Angle) * Thick, 0.0), High(0.0, 0.0, Long);
		const FVector2D Start(Dice.FRand(), Dice.FRand()), Rest(Dice.FRand(), static_cast<double>(Drop) / NumDrops);
		const int32 First = Vertices.Num();
		Vertices.Append({ -Side - High, Side - High, Side + High, -Side + High });
		Triangles.Append({ First, First + 1, First + 2, First, First + 2, First + 3 });
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			Across.Add(Start);
			Up.Add(Rest);
			Normals.Add(FVector::UpVector);
		}
	}
	Drops->CreateMeshSection(0, Vertices, Triangles, Normals, Across, Up, None, None, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
	Drops->SetMaterial(0, DropMaterial);
}

bool AWeather::IsUnderRoof(const FVector& Place) const
{
	FCollisionQueryParams Query;
	if (const APlayerController* Controller = GetWorld()->GetFirstPlayerController())
	{
		if (const APawn* Pawn = Controller->GetPawn())
		{
			Query.AddIgnoredActor(Pawn);
		}
	}
	return GetWorld()->LineTraceTestByChannel(Place, Place + FVector(0.0, 0.0, 3000.0), ECC_Visibility, Query);
}

void AWeather::LookForRoofs(const FVector& Eye)
{
	// The box of the drops has 8 x 8 squares that stay where they are in the world. One bit for each, 16 in every part of a colour
	constexpr int32 Squares = 8;
	constexpr double Size = IslandMaterials::RainBox / Squares;
	int32 Bits[4] = {};
	const FInt32Point First(FMath::RoundToInt32(Eye.X / Size) - Squares / 2, FMath::RoundToInt32(Eye.Y / Size) - Squares / 2);
	for (int32 Y = First.Y; Y < First.Y + Squares; ++Y)
	{
		for (int32 X = First.X; X < First.X + Squares; ++X)
		{
			if (IsUnderRoof(FVector((X + 0.5) * Size, (Y + 0.5) * Size, Eye.Z)))
			{
				const int32 Bit = (Y & (Squares - 1)) * Squares + (X & (Squares - 1));
				Bits[Bit / 16] |= 1 << (Bit % 16);
			}
		}
	}
	DropMaterial->SetVectorParameterValue(TEXT("Roofs"), FLinearColor(static_cast<float>(Bits[0]), static_cast<float>(Bits[1]), static_cast<float>(Bits[2]), static_cast<float>(Bits[3])));
}

void AWeather::Restore(float NewWetness)
{
	Wetness = FMath::Clamp(NewWetness, 0.f, 1.f);
	bFirst = true;
}

void AWeather::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	if (!Map || !Clock || !Controller || !Controller->PlayerCameraManager)
	{
		return;
	}
	const FVector Eye = Controller->PlayerCameraManager->GetCameraLocation();
	SetActorLocation(Eye);

	// ---- What it should be, and softly there ----
	const FWeatherAt Wanted = Forced.IsSet() ? Forced.GetValue() : WeatherPlan::Find(Clock->GetHoursSinceStart(), Map->MapPosition(Eye), WeatherSeed);
	const float Step = bFirst ? 1.f : FMath::Clamp(DeltaSeconds * 0.25f, 0.f, 1.f);
	Now.Clouds += (Wanted.Clouds - Now.Clouds) * Step;
	Now.Rain += (Wanted.Rain - Now.Rain) * Step;
	Now.Fog += (Wanted.Fog - Now.Fog) * Step;
	if (bFirst)
	{
		Wetness = FMath::Max(Wetness, FMath::Min(1.f, Now.Rain * 2.f));
		bFirst = false;
	}
	const float WetGoal = FMath::Clamp(Now.Rain * 3.f, 0.f, 1.f);
	Wetness = WetGoal > Wetness ? FMath::Min(WetGoal, Wetness + DeltaSeconds / WetSeconds) : FMath::Max(WetGoal, Wetness - DeltaSeconds / DrySeconds);

	// ---- Under a roof or in a tunnel it sounds duller, and nothing falls there ----
	NextLook -= DeltaSeconds;
	if (NextLook <= 0.f)
	{
		NextLook = 0.15f;
		bUnderRoof = Now.Rain > 0.01f && IsUnderRoof(Eye);
		if (Now.Rain > 0.01f && DropMaterial)
		{
			LookForRoofs(Eye);
		}
		Map->ShowWet(Wetness);
		Clock->SetClouds(Now.Clouds);
		if (UExponentialHeightFogComponent* Component = Fog.Get())
		{
			const float Density = FogDensity + Now.Fog * FogOfFog + Now.Rain * FogOfRain + Now.Clouds * FogOfClouds;
			if (!FMath::IsNearlyEqual(Density, Component->FogDensity, 0.0002f))
			{
				Component->SetFogDensity(Density);
				// The sky alone makes thick fog as blue as deep water
				Component->SetSkyAtmosphereAmbientContributionColorScale(FMath::Lerp(FogTint, FogTint * FLinearColor(2.4f, 1.6f, 1.f), Now.Fog));
			}
		}
	}
	Roof = FMath::FInterpConstantTo(Roof, bUnderRoof ? 1.f : 0.f, DeltaSeconds, 3.f);
	Sound->SetRain(Now.Rain, Roof);

	const bool bFalls = Now.Rain > 0.02f;
	Drops->SetVisibility(bFalls);
	if (bFalls && DropMaterial)
	{
		DropMaterial->SetVectorParameterValue(TEXT("Eye"), FLinearColor(static_cast<float>(Eye.X), static_cast<float>(Eye.Y), static_cast<float>(Eye.Z), 0.f));
		DropMaterial->SetScalarParameterValue(TEXT("Rain"), Now.Rain);
	}
}
