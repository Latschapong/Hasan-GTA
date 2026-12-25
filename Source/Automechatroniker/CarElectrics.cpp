// Grand Theft Automechatroniker

#include "CarElectrics.h"
#include "AutoMaterials.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "StreetPeople.h"

#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
	constexpr float HornLoudness = 0.5f;
	constexpr float AlarmLength = 22.f;
	/** Horn and lamps of the alarm go on and off this often per second */
	constexpr float AlarmPace = 1.25f;

	/** Seen from the middle of the car (cm) */
	struct FLampPlace
	{
		int32 Group;
		double X, Y, Z;
		double Size;
	};
	const FLampPlace LampPlaces[] = {
		{ 0, 208.0, -60.0, -5.0, 11.0 }, { 0, 208.0, 60.0, -5.0, 11.0 },
		{ 1, -205.0, -60.0, 2.5, 11.0 }, { 1, -205.0, 60.0, 2.5, 11.0 },
		{ 2, 203.0, -73.0, -5.0, 8.0 }, { 3, 203.0, 73.0, -5.0, 8.0 },
		{ 2, -205.5, -69.0, 7.0, 7.0 }, { 3, -205.5, 69.0, 7.0, 7.0 }
	};
	const FLinearColor LampColors[] = { FLinearColor(9.f, 8.2f, 6.4f), FLinearColor(9.f, 0.25f, 0.12f), FLinearColor(9.f, 3.6f, 0.15f), FLinearColor(9.f, 3.6f, 0.15f) };
	/** Seconds from one blink to the next */
	constexpr float IndicatorPace = 0.72f;
}

void UCarElectricsComponent::SetHorn(bool bPressed)
{
	bHorn = bPressed && !bDead;
	NextWarning = 0.f;
}

EHeadlights UCarElectricsComponent::NextHeadlights()
{
	Headlights = bDead ? EHeadlights::Off : static_cast<EHeadlights>((static_cast<int32>(Headlights) + 1) % 3);
	return Headlights;
}

bool UCarElectricsComponent::HasAlarm() const
{
	const AActor* Car = GetOwner();
	return !bDead && Car && Car->GetUniqueID() % 5 < 3;
}

void UCarElectricsComponent::StartAlarm()
{
	if (HasAlarm())
	{
		if (AlarmTime <= 0.f)
		{
			HornTime = 0.f;
			NextComplaint = 3.f;
		}
		AlarmTime = AlarmLength;
	}
}

void UCarElectricsComponent::Kill()
{
	bDead = true;
	bHorn = false;
	Indicator = 0;
	AlarmTime = 0.f;
	Headlights = EHeadlights::Off;
}

bool UCarElectricsComponent::HasSound() const
{
	return bHorn || AlarmTime > 0.f || HornLoop.Loud > 0.001f;
}

void UCarElectricsComponent::MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume)
{
	static const TArray<uint8> Samples = GunSounds::ReadRecording(TEXT("Horn"));
	Bytes.Reserve(Bytes.Num() + NumSamples * 2);
	for (int32 Index = 0; Index < NumSamples; ++Index)
	{
		HornTime += 1.f / GunSounds::SampleRate;
		const bool bHonks = bHorn || (AlarmTime > 0.f && FMath::Fmod(HornTime * AlarmPace, 1.f) < 0.5f);
		// It is there at once, and gone at once
		const float Level = HornLoop.Next(Samples, Pitch, bHonks ? 1.f : 0.f, Dice) * HornLoudness * Volume;
		HornLoop.Loud *= bHonks ? 1.f : 0.9992f;
		const int16 Sample = static_cast<int16>(FMath::Clamp(Level, -1.f, 1.f) * 32000.f);
		Bytes.Add(static_cast<uint8>(Sample & 0xff));
		Bytes.Add(static_cast<uint8>((Sample >> 8) & 0xff));
	}
}

void UCarElectricsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	if (Pitch == 1.f)
	{
		Dice.Initialize(static_cast<int32>(GetOwner()->GetUniqueID()));
		Pitch = Dice.FRandRange(0.82f, 1.16f);
	}
	if (AlarmTime > 0.f)
	{
		AlarmTime = FMath::Max(0.f, AlarmTime - DeltaTime);
		NextComplaint -= DeltaTime;
		if (NextComplaint <= 0.f)
		{
			NextComplaint = 7.f;
			AStreetPeople::ReportAlarm(GetWorld(), GetOwner()->GetActorLocation());
		}
	}
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// It always starts with the light on
	IndicatorTime = Indicator != 0 ? IndicatorTime + DeltaTime : 0.f;
	NextWarning -= DeltaTime;
	if (bHorn && NextWarning <= 0.f)
	{
		NextWarning = 0.45f;
		AStreetPeople::Report(GetWorld(), EStreetNoise::Horn, GetOwner()->GetActorLocation(), GetOwner());
	}
	GreetTime = FMath::Max(0.f, GreetTime - DeltaTime);
	ShowLamps();
}

void UCarElectricsComponent::MakeLamps()
{
	AActor* Car = GetOwner();
	Shine = NewObject<UProceduralMeshComponent>(Car);
	Shine->SetupAttachment(Car->GetRootComponent());
	Shine->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shine->SetCastShadow(false);
	Shine->RegisterComponent();
	UMaterialInterface* Puff = AutoMaterials::SoftPuff();
	for (int32 Group = 0; Group < NumGroups; ++Group)
	{
		TArray<FVector> Points;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<int32> Triangles;
		for (const FLampPlace& Lamp : LampPlaces)
		{
			if (Lamp.Group != Group)
			{
				continue;
			}
			const int32 First = Points.Num();
			for (const FVector2D& Corner : { FVector2D(-1.0, -1.0), FVector2D(1.0, -1.0), FVector2D(1.0, 1.0), FVector2D(-1.0, 1.0) })
			{
				Points.Add(FVector(Lamp.X, Lamp.Y + Corner.X * Lamp.Size, Lamp.Z + Corner.Y * Lamp.Size));
				Normals.Add(FVector(Lamp.X > 0.0 ? 1.0 : -1.0, 0.0, 0.0));
				UVs.Add((Corner + FVector2D(1.0, 1.0)) * 0.5);
			}
			for (const int32 Corner : { 0, 1, 2, 0, 2, 3 })
			{
				Triangles.Add(First + Corner);
			}
		}
		Shine->CreateMeshSection(Group, Points, Triangles, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
		UMaterialInstanceDynamic* Material = Puff ? UMaterialInstanceDynamic::Create(Puff, this) : nullptr;
		ShineMaterials.Add(Material);
		if (Material)
		{
			Shine->SetMaterial(Group, Material);
			Material->SetScalarParameterValue(TEXT("Soft"), 0.1f); // lies right on the glass
		}
	}
}

void UCarElectricsComponent::ShowLamps()
{
	const bool bFlash = AlarmTime > 0.f && FMath::Fmod(AlarmTime * AlarmPace, 1.f) < 0.5f;
	const bool bGreets = GreetTime > 0.f && FMath::Fmod(GreetTime, 0.55f) > 0.22f;
	const bool bBlink = Indicator != 0 && FMath::Fmod(IndicatorTime, IndicatorPace) < 0.55f * IndicatorPace;
	const float Beam = Headlights == EHeadlights::Full || bFlash ? 1.f : Headlights == EHeadlights::Dipped ? 0.6f : 0.f;
	const float Wanted[NumGroups] = { Beam, bDead ? 0.f : bBraking ? 1.f : Headlights != EHeadlights::Off ? 0.35f : 0.f,
		bFlash || bGreets || (bBlink && Indicator < 0) ? 1.f : 0.f, bFlash || bGreets || (bBlink && Indicator > 0) ? 1.f : 0.f };
	bool bChanged = false;
	bool bAnything = false;
	for (int32 Group = 0; Group < NumGroups; ++Group)
	{
		bChanged = bChanged || Wanted[Group] != Shown[Group];
		bAnything = bAnything || Wanted[Group] > 0.f;
	}
	if (!bChanged || (!Shine && !bAnything))
	{
		return;
	}
	if (!Shine)
	{
		MakeLamps();
	}
	for (int32 Group = 0; Group < NumGroups; ++Group)
	{
		Shown[Group] = Wanted[Group];
		Shine->SetMeshSectionVisible(Group, Wanted[Group] > 0.f);
		if (UMaterialInstanceDynamic* Material = ShineMaterials[Group])
		{
			const FLinearColor& Color = LampColors[Group];
			Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(Color.R, Color.G, Color.B, 0.9f * Wanted[Group]));
		}
	}

	// ---- The road in front of it. Only cars that somebody has driven get real lights ----
	const bool bRoad = Headlights != EHeadlights::Off;
	if (bRoad && Beams.Num() == 0)
	{
		for (const double Side : { -60.0, 60.0 })
		{
			USpotLightComponent* Light = NewObject<USpotLightComponent>(GetOwner());
			Light->SetupAttachment(GetOwner()->GetRootComponent());
			Light->SetRelativeLocation(FVector(212.0, Side, -4.0));
			Light->SetLightColor(FLinearColor(1.f, 0.93f, 0.8f));
			// Two shadows next to each other cost twice and look the same. The many cars in the traffic have none
			const AHasanCar* Car = Cast<AHasanCar>(GetOwner());
			Light->SetCastShadows(Side < 0.0 && !(Car && Car->HasTrafficDriver()));
			Light->RegisterComponent();
			Beams.Add(Light);
		}
	}
	for (USpotLightComponent* Light : Beams)
	{
		const bool bFull = Headlights == EHeadlights::Full;
		Light->SetVisibility(bRoad);
		Light->SetRelativeRotation(FRotator(bFull ? -2.f : -6.5f, 0.f, 0.f));
		Light->SetIntensity(bFull ? 90000.f : 45000.f);
		Light->SetAttenuationRadius(bFull ? 9000.f : 4500.f);
		Light->SetInnerConeAngle(bFull ? 9.f : 14.f);
		Light->SetOuterConeAngle(bFull ? 24.f : 34.f);
	}
}
