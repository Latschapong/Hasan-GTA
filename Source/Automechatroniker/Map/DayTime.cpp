// Grand Theft Automechatroniker

#include "DayTime.h"
#include "Automechatroniker.h"
#include "Daylight.h"
#include "IslandMap.h"
#include "IslandMaterials.h"
#include "StreetLife.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
	/** The light of the moon and the lamps as a share of the sun. A film night: darker than the day, but you see where you drive. */
	constexpr float MoonShare = 0.02f;
	constexpr float NightExposure = 2.4f;     // stops darker than the camera would make it
	constexpr double StarDistance = 1500000.0; // cm
	constexpr float ShowEvery = 1.f;          // seconds; the sun moves an eighth of a degree in that time

	FAutoConsoleCommandWithWorldAndArgs TimeCommand(
		TEXT("auto.Time"),
		TEXT("Sets the clock of the game, for example: auto.Time 21.5"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			ADayTime* Clock = ADayTime::Find(World);
			if (Clock && Args.Num() > 0)
			{
				Clock->SetHour(FCString::Atod(*Args[0]));
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs DayLengthCommand(
		TEXT("auto.DayLength"),
		TEXT("Minutes for a whole day in the game, normally 48. 0 stops the clock."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			ADayTime* Clock = ADayTime::Find(World);
			if (Clock && Args.Num() > 0)
			{
				Clock->DayMinutes = FMath::Max(0.f, FCString::Atof(*Args[0]));
			}
		}));

	/** Map directions (x east, y north) to Unreal's, whose Y goes south. */
	FVector FromMap(const FVector& Direction)
	{
		return FVector(Direction.X, -Direction.Y, Direction.Z);
	}
}

ADayTime::ADayTime()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Exposure = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Exposure"));
	Exposure->SetupAttachment(RootComponent);
	Exposure->bUnbound = true;

	Stars = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Stars"));
	Stars->SetupAttachment(RootComponent);
	Stars->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Stars->SetCanEverAffectNavigation(false);
	Stars->SetCastShadow(false);
	Stars->SetVisibility(false);
}

ADayTime* ADayTime::Find(const UWorld* World)
{
	if (World)
	{
		for (TActorIterator<ADayTime> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void ADayTime::Setup(AIslandMap* InMap, AStreetLife* InStreets)
{
	Map = InMap;
	Streets = InStreets;
	Hour = StartHour;
	FindSun();
	MakeStars();
	Show();
}

void ADayTime::FindSun()
{
	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
	{
		UDirectionalLightComponent* Light = Cast<UDirectionalLightComponent>(It->GetLightComponent());
		if (Light && (!Sun.IsValid() || Light->Intensity > Sun->Intensity))
		{
			Sun = Light;
		}
	}
	if (UDirectionalLightComponent* Light = Sun.Get())
	{
		Light->SetMobility(EComponentMobility::Movable);
		SunIntensity = Light->Intensity;
		SunColor = Light->GetLightColor();
	}
	else
	{
		UE_LOG(LogAuto, Warning, TEXT("No sun in this level, so there is no night either"));
	}
	for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It)
	{
		USkyLightComponent* Sky = It->GetLightComponent();
		if (Sky && !Sky->bRealTimeCapture)
		{
			Sky->SetMobility(EComponentMobility::Movable);
			Sky->bRealTimeCapture = true;
			Sky->MarkRenderStateDirty();
		}
	}
	UE_LOG(LogAuto, Log, TEXT("Day and night: sun %.1f"), SunIntensity);
}

void ADayTime::MakeStars()
{
	UMaterialInterface* Material = IslandMaterials::GetStars(this);
	if (!Material)
	{
		return;
	}
	FRandomStream Dice(1291);
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FColor> Colors;
	constexpr int32 NumStars = 900;
	for (int32 Star = 0; Star < NumStars; ++Star)
	{
		FVector Way = Dice.GetUnitVector();
		Way.Z = FMath::Abs(Way.Z) + 0.03;
		Way.Normalize();
		const FVector Side = FVector::CrossProduct(Way, FVector::UpVector).GetSafeNormal(), Over = FVector::CrossProduct(Side, Way);
		// Most of them are faint
		const float Bright = FMath::Pow(Dice.FRand(), 4.f);
		const double Size = StarDistance * (0.0008 + 0.0009 * Bright);
		const uint8 Light = static_cast<uint8>(60.f + 195.f * Bright);
		const float Warm = Dice.FRand();
		const FColor Color(Light, static_cast<uint8>(Light * 0.94f), static_cast<uint8>(Light * (Warm < 0.3f ? 0.75f : 1.f)), 255);
		const int32 First = Vertices.Num();
		Vertices.Append({ Way * StarDistance - Side * Size, Way * StarDistance + Over * Size, Way * StarDistance + Side * Size, Way * StarDistance - Over * Size });
		Colors.Append({ Color, Color, Color, Color });
		Triangles.Append({ First, First + 1, First + 2, First, First + 2, First + 3 });
	}
	Stars->CreateMeshSection(0, Vertices, Triangles, TArray<FVector>(), TArray<FVector2D>(), Colors, TArray<FProcMeshTangent>(), false);
	Stars->SetMaterial(0, Material);
}

void ADayTime::SetHour(double NewHour)
{
	Hour = FMath::Fmod(FMath::Fmod(NewHour, 24.0) + 24.0, 24.0);
	Show();
}

FString ADayTime::GetClock() const
{
	const int32 Minutes = FMath::FloorToInt32(Hour * 60.0) % (24 * 60);
	return FString::Printf(TEXT("%02d:%02d"), Minutes / 60, Minutes % 60);
}

void ADayTime::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (DayMinutes > 0.f)
	{
		Hour += DeltaSeconds * 24.0 / (DayMinutes * 60.0);
		if (Hour >= 24.0)
		{
			Hour -= 24.0;
			++Day;
		}
	}
	if (Stars->IsVisible())
	{
		const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
		if (Controller && Controller->PlayerCameraManager)
		{
			Stars->SetWorldLocation(Controller->PlayerCameraManager->GetCameraLocation());
		}
	}
	NextShow -= DeltaSeconds;
	if (NextShow <= 0.f)
	{
		Show();
	}
}

void ADayTime::Show()
{
	NextShow = ShowEvery;
	Darkness = Daylight::Darkness(Hour);

	if (UDirectionalLightComponent* Light = Sun.Get())
	{
		// The sun lights the sky until it is 6 degrees below the horizon, then the moon takes over
		const FVector ToSun = Daylight::ToSun(Hour);
		const double Below = FMath::RadiansToDegrees(FMath::Asin(-ToSun.Z));
		const bool bMoon = Below > 7.0;
		const float Share = bMoon ? MoonShare * static_cast<float>(FMath::Clamp((Below - 7.0) / 3.0, 0.0, 1.0)) : static_cast<float>(FMath::Clamp((7.0 - Below) / 3.0, 0.0, 1.0));
		Light->SetWorldRotation((-FromMap(bMoon ? Daylight::ToMoon(Hour) : ToSun)).Rotation());
		Light->SetIntensity(SunIntensity * Share * (1.f - 0.88f * Clouds));
		Light->SetLightColor(bMoon ? FLinearColor(0.62f, 0.76f, 1.f) : SunColor);
	}

	// The camera would brighten the night until it looks like a grey day
	FPostProcessSettings& Settings = Exposure->Settings;
	Settings.bOverride_AutoExposureBias = Darkness > 0.f;
	Settings.AutoExposureBias = GetDefault<UPostProcessComponent>()->Settings.AutoExposureBias - NightExposure * Darkness;

	const bool bStars = Darkness > 0.7f && Clouds < 0.8f;
	Stars->SetVisibility(bStars);
	if (UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Stars->GetMaterial(0)))
	{
		Material->SetScalarParameterValue(TEXT("Shine"), SunIntensity * 0.05f * (1.f - Clouds) * FMath::Clamp((Darkness - 0.7f) / 0.3f, 0.f, 1.f));
	}

	if (Map)
	{
		Map->ShowNight(Darkness, Daylight::LitWindows(Hour), Daylight::LitShops(Hour), SunIntensity);
	}
	if (Streets)
	{
		Streets->SetNight(Darkness, SunIntensity);
	}
}
