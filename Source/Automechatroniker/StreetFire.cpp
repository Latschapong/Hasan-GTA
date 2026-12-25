// Grand Theft Automechatroniker

#include "StreetFire.h"
#include "AutoMaterials.h"
#include "Automechatroniker.h"
#include "Citizen.h"
#include "CitizenBodyComponent.h"
#include "CrashEffects.h"
#include "FireSound.h"
#include "GunSounds.h"
#include "HasanBodyComponent.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanHealth.h"
#include "HasanWeapons.h"

#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Components/PointLightComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
	constexpr int32 MaxFireSpots = 320;
	constexpr int32 MaxFlames = 130;
	/** Tongues per flame in the outer section; the inside has one */
	constexpr int32 TonguesOutside = 2;
	/** A trail: distance between two spots, and their radius (cm) */
	constexpr double TrailStep = 26.0;
	constexpr float TrailRadius = 17.f;
	constexpr float WidestPuddle = 85.f;
	/** Seconds until petrol that nobody lights is gone */
	constexpr float DriesAfter = 100.f;
	/** Seconds until one spot lights the next one: the fire runs about four metres in a second */
	constexpr float SpreadsAfter = 0.055f;

	void MakeFireQuads(UProceduralMeshComponent* Mesh, int32 Section, int32 Count)
	{
		TArray<FVector> Positions;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<int32> Triangles;
		Positions.Init(FVector::ZeroVector, Count * 4);
		Normals.Init(FVector(0.0, 0.0, 1.0), Count * 4);
		for (int32 Quad = 0; Quad < Count; ++Quad)
		{
			UVs.Add(FVector2D(0.0, 0.0));
			UVs.Add(FVector2D(1.0, 0.0));
			UVs.Add(FVector2D(1.0, 1.0));
			UVs.Add(FVector2D(0.0, 1.0));
			for (const int32 Corner : { 0, 1, 2, 0, 2, 3 })
			{
				Triangles.Add(Quad * 4 + Corner);
			}
		}
		Mesh->CreateMeshSection(Section, Positions, Triangles, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
	}

	/** Always the same number from 0 to 1 for the same seed */
	float FixedDice(int32 Seed)
	{
		const float Wild = FMath::Sin(Seed * 12.9898f) * 4375.8547f;
		return Wild - FMath::FloorToFloat(Wild);
	}
}

// ---------------------------------------------------------------------------------------------
// The one of this world
// ---------------------------------------------------------------------------------------------

AStreetFire::AStreetFire()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // after the camera and everybody who burns

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SpotMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("SpotMesh"));
	FlameMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("FlameMesh"));
	for (UProceduralMeshComponent* Mesh : { SpotMesh.Get(), FlameMesh.Get() })
	{
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCastShadow(false);
	}
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetMobility(EComponentMobility::Movable);
	Glow->SetLightColor(FLinearColor(1.f, 0.5f, 0.16f));
	Glow->SetAttenuationRadius(900.f);
	Glow->SetCastShadows(false);
	Glow->SetIntensity(0.f);
	Sound = CreateDefaultSubobject<UFireSoundComponent>(TEXT("Sound"));
}

AStreetFire* AStreetFire::Find(const UWorld* World)
{
	if (World)
	{
		for (TActorIterator<AStreetFire> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

AStreetFire* AStreetFire::Get(UWorld* World)
{
	if (AStreetFire* Fire = Find(World))
	{
		return Fire;
	}
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<AStreetFire>(AStreetFire::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
}

void AStreetFire::BeginPlay()
{
	Super::BeginPlay();

	Spots.SetNum(MaxFireSpots);
	MakeFireQuads(SpotMesh, 0, MaxFireSpots);
	MakeFireQuads(FlameMesh, 0, MaxFlames * TonguesOutside);
	MakeFireQuads(FlameMesh, 1, MaxFlames);
	SpotPositions.Init(FVector::ZeroVector, MaxFireSpots * 4);
	SpotNormals.Init(FVector(0.0, 0.0, 1.0), MaxFireSpots * 4);
	for (int32 Section = 0; Section < 2; ++Section)
	{
		const int32 Count = MaxFlames * (Section == 0 ? TonguesOutside : 1) * 4;
		FlamePositions[Section].Init(FVector::ZeroVector, Count);
		FlameNormals[Section].Init(FVector(0.0, 0.0, 1.0), Count);
	}
	if (UMaterialInterface* Puff = AutoMaterials::SoftPuff())
	{
		UMaterialInstanceDynamic* Wet = UMaterialInstanceDynamic::Create(Puff, this);
		Wet->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.004f, 0.004f, 0.006f, 0.72f));
		Wet->SetScalarParameterValue(TEXT("Soft"), 0.4f); // lies right on the ground
		SpotMesh->SetMaterial(0, Wet);
		const FLinearColor Colors[2] = { FLinearColor(7.f, 1.75f, 0.12f, 0.62f), FLinearColor(15.f, 7.f, 1.3f, 0.85f) };
		for (int32 Section = 0; Section < 2; ++Section)
		{
			UMaterialInstanceDynamic* Flame = UMaterialInstanceDynamic::Create(Puff, this);
			Flame->SetVectorParameterValue(TEXT("Color"), Colors[Section]);
			Flame->SetScalarParameterValue(TEXT("Soft"), 6.f);
			FlameMesh->SetMaterial(Section, Flame);
		}
	}
	FlameMesh->SetVisibility(false);
}

// ---------------------------------------------------------------------------------------------
// Petrol
// ---------------------------------------------------------------------------------------------

void AStreetFire::AddLeak(AActor* Car, const FVector& Place)
{
	for (const FLeak& Leak : Leaks)
	{
		if (Leak.Car == Car)
		{
			return;
		}
	}
	FLeak Leak;
	Leak.Car = Car;
	Leak.Place = Place;
	Leaks.Add(Leak);
	UE_LOG(LogAuto, Log, TEXT("%s loses petrol"), *Car->GetName());
}

int32 AStreetFire::PourSpot(const FVector& Place, float Radius)
{
	FHitResult Hit;
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(Petrol), false, this);
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, Place + FVector(0.0, 0.0, 30.0), Place - FVector(0.0, 0.0, 130.0), FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams))
	{
		return -1;
	}
	const int32 Index = NextSpot;
	NextSpot = (NextSpot + 1) % MaxFireSpots;
	FSpot& Spot = Spots[Index];
	Spot = FSpot();
	Spot.Place = Hit.ImpactPoint;
	Spot.Normal = Hit.ImpactNormal;
	Spot.Radius = Radius;
	bSpotsChanged = true;
	return Index;
}

void AStreetFire::Pour(const FVector& Place, float Radius)
{
	PourSpot(Place, Radius);
}

void AStreetFire::UpdateLeaks(float DeltaSeconds)
{
	for (int32 Index = Leaks.Num() - 1; Index >= 0; --Index)
	{
		FLeak& Leak = Leaks[Index];
		AHasanCar* Car = Cast<AHasanCar>(Leak.Car.Get());
		Leak.Left -= DeltaSeconds;
		if (!Car || Car->IsWrecked() || Leak.Left <= 0.f)
		{
			Leaks.RemoveAt(Index);
			continue;
		}
		const FVector Hole = Car->GetActorTransform().TransformPosition(Leak.Place);
		const bool bHasPuddle = Leak.Puddle >= 0 && Spots[Leak.Puddle].Radius > 0.f;
		const double Far = bHasPuddle ? (Spots[Leak.Puddle].Place - Hole).Size2D() : 1000.0;
		if (!bHasPuddle || Far > FMath::Max(TrailStep, 0.55 * Spots[Leak.Puddle].Radius))
		{
			Leak.Puddle = PourSpot(Hole, TrailRadius * FMath::FRandRange(0.85f, 1.2f));
			// The fire is right behind him
			if (Leak.Puddle >= 0 && bHasPuddle)
			{
				for (FSpot& Spot : Spots)
				{
					if (Spot.Burnt >= SpreadsAfter && Spot.bSpread && !Spot.bSoot && (Spot.Place - Hole).Size() < Spot.Radius + 45.0)
					{
						Light(Spots[Leak.Puddle]);
						break;
					}
				}
			}
		}
		else if (Spots[Leak.Puddle].Burnt < 0.f)
		{
			// He stands: the puddle grows
			FSpot& Puddle = Spots[Leak.Puddle];
			Puddle.Radius = FMath::Min(WidestPuddle, Puddle.Radius + 9.f * DeltaSeconds * (TrailRadius / FMath::Max(TrailRadius, Puddle.Radius) + 0.25f));
			Puddle.Age = 0.f;
			bSpotsChanged = true;
		}

		// ---- Fire under the tank ----
		bool bHot = false;
		for (const FSpot& Spot : Spots)
		{
			bHot |= Spot.Burnt >= 0.f && !Spot.bSoot && (Spot.Place - Hole).Size() < Spot.Radius + 75.0;
		}
		Leak.Heat = FMath::Max(0.f, Leak.Heat + (bHot ? DeltaSeconds : -0.5f * DeltaSeconds));
		if (Leak.Heat > 1.1f)
		{
			const FVector Tank = Car->GetActorLocation() - Car->GetActorForwardVector() * 110.0;
			Leaks.RemoveAt(Index);
			Car->TakeBlast(Tank, 1.f, 500.0);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Fire
// ---------------------------------------------------------------------------------------------

void AStreetFire::Light(FSpot& Spot)
{
	if (Spot.Radius > 0.f && Spot.Burnt < 0.f && !Spot.bSoot)
	{
		Spot.Burnt = 0.f;
		Spot.bSpread = false;
		Spot.BurnsFor = FMath::FRandRange(4.5f, 6.5f) + (Spot.Radius > 30.f ? 0.07f * Spot.Radius : 0.f);
	}
}

bool AStreetFire::Ignite(const FVector& Place, float Radius, AActor* By)
{
	bool bNew = false;
	for (FSpot& Spot : Spots)
	{
		if (Spot.Radius > 0.f && Spot.Burnt < 0.f && !Spot.bSoot && (Spot.Place - Place).Size() < Spot.Radius + Radius)
		{
			Light(Spot);
			bNew = true;
		}
	}
	if (bNew)
	{
		Culprit = By;
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Ignite, Place, 0.8f);
	}
	return bNew;
}

int32 AStreetFire::CountBurning() const
{
	int32 Count = 0;
	for (const FSpot& Spot : Spots)
	{
		Count += Spot.Burnt >= 0.f && !Spot.bSoot ? 1 : 0;
	}
	return Count;
}

int32 AStreetFire::CountSpots() const
{
	int32 Count = 0;
	for (const FSpot& Spot : Spots)
	{
		Count += Spot.Radius > 0.f ? 1 : 0;
	}
	return Count;
}

void AStreetFire::UpdateSpots(float DeltaSeconds)
{
	for (int32 Index = 0; Index < Spots.Num(); ++Index)
	{
		FSpot& Spot = Spots[Index];
		if (Spot.Radius <= 0.f)
		{
			continue;
		}
		Spot.Age += DeltaSeconds;
		if (Spot.Burnt < 0.f)
		{
			if (Spot.Age > DriesAfter)
			{
				Spot.Radius = 0.f;
				bSpotsChanged = true;
			}
			continue;
		}
		if (Spot.bSoot)
		{
			continue;
		}
		Spot.Burnt += DeltaSeconds;
		if (!Spot.bSpread && Spot.Burnt > SpreadsAfter)
		{
			Spot.bSpread = true;
			for (FSpot& Other : Spots)
			{
				if (Other.Radius > 0.f && Other.Burnt < 0.f && !Other.bSoot && (Other.Place - Spot.Place).Size() < 0.9 * (Spot.Radius + Other.Radius) + 14.0)
				{
					Light(Other);
				}
			}
		}
		if (Spot.Burnt > Spot.BurnsFor)
		{
			Spot.bSoot = true;
			Spot.Radius *= 0.8f;
			bSpotsChanged = true;
		}
	}
}

void AStreetFire::SetAlight(ACharacter* Who, float Seconds)
{
	for (FBurning& Person : People)
	{
		if (Person.Who == Who)
		{
			Person.Left = FMath::Max(Person.Left, Seconds);
			return;
		}
	}
	FBurning Person;
	Person.Who = Who;
	Person.Left = Seconds;
	People.Add(Person);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Ignite, Who->GetActorLocation(), 0.45f);
}

bool AStreetFire::IsBurning(const ACharacter* Who) const
{
	return People.ContainsByPredicate([Who](const FBurning& Person) { return Person.Who == Who; });
}

bool AStreetFire::IsBurningAt(const FVector& Place, double Radius) const
{
	for (const FSpot& Spot : Spots)
	{
		if (Spot.Radius > 0.f && Spot.Burnt >= 0.f && !Spot.bSoot && (Spot.Place - Place).Size() < Radius + Spot.Radius)
		{
			return true;
		}
	}
	return false;
}

void AStreetFire::UpdatePeople(float DeltaSeconds)
{
	// ---- Who stands in it? ----
	CheckPause -= DeltaSeconds;
	if (CheckPause <= 0.f)
	{
		CheckPause = 0.12f;
		auto InFire = [this](const FVector& Feet)
		{
			return Spots.ContainsByPredicate([&Feet](const FSpot& Spot)
			{
				return Spot.Burnt > 0.15f && !Spot.bSoot && FMath::Abs(Spot.Place.Z - Feet.Z) < 60.0 && (Spot.Place - Feet).Size2D() < Spot.Radius + 14.0;
			});
		};
		if (CountBurning() > 0)
		{
			for (TActorIterator<ACitizen> It(GetWorld()); It; ++It)
			{
				if (InFire(It->Body->IsLimp() ? It->GetMiddle() - FVector(0.0, 0.0, 15.0) : It->GetMiddle() - FVector(0.0, 0.0, 88.0)))
				{
					SetAlight(*It, FMath::FRandRange(7.f, 10.f));
				}
			}
			for (TActorIterator<AHasanCharacter> It(GetWorld()); It; ++It)
			{
				if (!It->Body->IsSitting() && It->GetDownTime() < 0.f && !It->IsRolling() && InFire(It->GetActorLocation() - FVector(0.0, 0.0, 92.0)))
				{
					SetAlight(*It, 3.2f);
				}
			}
		}
	}

	for (int32 Index = People.Num() - 1; Index >= 0; --Index)
	{
		FBurning& Person = People[Index];
		Person.Left -= DeltaSeconds;
		if (AHasanCharacter* Hasan = Cast<AHasanCharacter>(Person.Who.Get()))
		{
			// A roll over the road puts it out
			if (Hasan->IsRolling() || Hasan->Body->IsTumbling() || Hasan->GetDownTime() > 1.5f)
			{
				Person.Left = FMath::Min(Person.Left, 0.25f);
			}
			Hasan->Health->Hurt(11.f * DeltaSeconds);
		}
		else if (ACitizen* Citizen = Cast<ACitizen>(Person.Who.Get()))
		{
			Citizen->BurnOn(DeltaSeconds, Culprit.Get());
		}
		else
		{
			Person.Left = 0.f;
		}
		if (Person.Left <= 0.f)
		{
			People.RemoveAt(Index);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------------------------

void AStreetFire::DrawSpots()
{
	bSpotsChanged = false;
	for (int32 Index = 0; Index < Spots.Num(); ++Index)
	{
		const FSpot& Spot = Spots[Index];
		const double Angle = 6.28 * FixedDice(Index);
		const FVector Across = FVector::CrossProduct(Spot.Normal, FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0)).GetSafeNormal();
		// The picture fades out towards its edge, so it is drawn larger. Puddles are not round
		const double Size = 1.45 * Spot.Radius;
		const FVector A = Across * (Size * (0.9 + 0.3 * FixedDice(Index + 7)));
		const FVector B = FVector::CrossProduct(Spot.Normal, Across) * Size;
		const FVector Middle = Spot.Place + Spot.Normal * (0.7 + 0.002 * Index);
		const FVector Corners[4] = { Middle - A - B, Middle + A - B, Middle + A + B, Middle - A + B };
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			SpotPositions[Index * 4 + Corner] = Spot.Radius > 0.f ? Corners[Corner] : FVector::ZeroVector;
			SpotNormals[Index * 4 + Corner] = Spot.Normal;
		}
	}
	SpotMesh->UpdateMeshSection(0, SpotPositions, SpotNormals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
}

void AStreetFire::AddFlame(const FVector& Place, float Size, int32 Seed)
{
	if (NumFlames >= MaxFlames || Size < 1.f)
	{
		return;
	}
	const FVector ToEye = (Eye - Place).GetSafeNormal2D();
	const FVector Right(-ToEye.Y, ToEye.X, 0.0);
	auto Tongue = [&](int32 Section, int32 Quad, double Bottom, double Height, double Width, double Sway)
	{
		// Behind each other, so that they do not flicker
		const FVector Foot = Place + ToEye * (Section == 1 ? 3.0 : 0.0) + Right * (Sway * 0.25);
		const FVector Low = Foot + FVector(0.0, 0.0, Bottom);
		const FVector High = Low + FVector(0.0, 0.0, Height) + Right * Sway;
		TArray<FVector>& Out = FlamePositions[Section];
		Out[Quad * 4] = Low - Right * Width;
		Out[Quad * 4 + 1] = Low + Right * Width;
		Out[Quad * 4 + 2] = High + Right * (Width * 0.55);
		Out[Quad * 4 + 3] = High - Right * (Width * 0.55);
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			FlameNormals[Section][Quad * 4 + Corner] = ToEye;
		}
	};
	for (int32 Index = 0; Index < TonguesOutside; ++Index)
	{
		// Every tongue licks upwards, gets thin and starts again
		const float Pace = 1.5f + 0.8f * FixedDice(Seed * 3 + Index);
		const float Raw = Clock * Pace + FixedDice(Seed * 5 + Index) + 0.5f * Index;
		const float Part = Raw - FMath::FloorToFloat(Raw);
		const float Round = FMath::Sin(UE_PI * FMath::Pow(Part, 0.7f));
		Tongue(0, NumFlames * TonguesOutside + Index, Size * (0.95 * Part - 0.25), Size * (0.7 + 1.1 * Round), Size * 0.62 * Round,
			Size * 0.3 * FMath::Sin(Clock * 7.f + Seed * 1.7f + 2.f * Index));
	}
	const float Flicker = 0.8f + 0.2f * FMath::Sin(Clock * 19.f + Seed * 2.3f) + 0.15f * FMath::Sin(Clock * 31.f + Seed);
	Tongue(1, NumFlames, -0.2 * Size, Size * 0.95 * Flicker, Size * 0.36, Size * 0.16 * FMath::Sin(Clock * 9.f + Seed * 1.7f));
	++NumFlames;
}

void AStreetFire::DrawFlames(float DeltaSeconds)
{
	const int32 Before = NumFlames;
	NumFlames = 0;
	double Nearest = 1.0e9;
	FVector NearestPlace = FVector::ZeroVector;
	FVector Sum = FVector::ZeroVector;
	float Weight = 0.f;
	auto Burns = [&](const FVector& Place, float Size, int32 Seed)
	{
		AddFlame(Place, Size, Seed);
		const double Far = (Place - Eye).Size();
		if (Far < Nearest)
		{
			Nearest = Far;
			NearestPlace = Place;
		}
		const float Near = 1.f / (1.f + static_cast<float>(Far * Far) * 1.0e-6f);
		Sum += Place * Near;
		Weight += Near;
	};

	for (const FBurning& Person : People)
	{
		const ACharacter* Who = Person.Who.Get();
		const float Size = FMath::Clamp(Person.Left * 1.5f, 0.f, 1.f);
		if (const ACitizen* Citizen = Cast<ACitizen>(Who))
		{
			int32 Seed = 900;
			for (const EHasanBone Bone : { EHasanBone::Chest, EHasanBone::Head, EHasanBone::ForearmL, EHasanBone::ForearmR, EHasanBone::ShinL, EHasanBone::ShinR, EHasanBone::Pelvis })
			{
				Burns(Citizen->Body->GetBonePlace(Bone) - FVector(0.0, 0.0, 6.0), Size * (Bone == EHasanBone::Chest || Bone == EHasanBone::Pelvis ? 30.f : 19.f), ++Seed);
			}
		}
		else if (Who)
		{
			const FTransform Body = Who->GetActorTransform();
			int32 Seed = 950;
			for (const FVector& Place : { FVector(8.0, 0.0, 18.0), FVector(-6.0, 22.0, -5.0), FVector(-6.0, -22.0, -8.0), FVector(4.0, 10.0, -55.0), FVector(4.0, -10.0, -62.0) })
			{
				Burns(Body.TransformPosition(Place), Size * 21.f, ++Seed);
			}
		}
	}
	for (int32 Index = 0; Index < Spots.Num(); ++Index)
	{
		const FSpot& Spot = Spots[Index];
		if (Spot.Burnt < 0.f || Spot.bSoot)
		{
			continue;
		}
		const float Strength = FMath::Min(1.f, Spot.Burnt * 5.f) * FMath::Clamp((Spot.BurnsFor - Spot.Burnt) / 1.6f, 0.f, 1.f);
		const int32 Count = Spot.Radius > 26.f ? FMath::Clamp(FMath::RoundToInt32(Spot.Radius / 11.f), 3, 7) : 1;
		for (int32 Flame = 0; Flame < Count; ++Flame)
		{
			const int32 Seed = Index * 7 + Flame;
			const double Angle = 6.28 * FixedDice(Seed);
			const double Out = Count == 1 ? 0.35 * Spot.Radius : 0.8 * Spot.Radius * FMath::Sqrt(FixedDice(Seed + 3));
			Burns(Spot.Place + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * Out, Strength * (Count == 1 ? 24.f : 34.f) * (0.75f + 0.5f * FixedDice(Seed + 1)), Seed);
		}
	}

	// ---- What is left over from the last picture disappears ----
	for (int32 Section = 0; Section < 2 && (NumFlames > 0 || Before > 0); ++Section)
	{
		const int32 PerFlame = 4 * (Section == 0 ? TonguesOutside : 1);
		for (int32 Index = NumFlames * PerFlame; Index < Before * PerFlame; ++Index)
		{
			FlamePositions[Section][Index] = FVector::ZeroVector;
		}
		FlameMesh->UpdateMeshSection(Section, FlamePositions[Section], FlameNormals[Section], TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
	}
	FlameMesh->SetVisibility(NumFlames > 0);

	const float Much = FMath::Clamp(NumFlames / 12.f, 0.f, 1.f);
	Sound->Wanted = NumFlames > 0 ? (0.35f + 0.65f * Much) * static_cast<float>(FMath::Clamp(1.1 - Nearest / 3000.0, 0.0, 1.0)) : 0.f;
	if (Weight > 0.f)
	{
		const FVector Wanted = Sum / Weight + FVector(0.0, 0.0, 70.0);
		GlowPlace = Before == 0 ? Wanted : FMath::VInterpTo(GlowPlace, Wanted, DeltaSeconds, 6.f);
		Glow->SetWorldLocation(GlowPlace);
	}
	Glow->SetIntensity(NumFlames > 0 ? (3000.f + 9000.f * Much) * (0.85f + 0.1f * FMath::Sin(Clock * 17.f) + 0.08f * FMath::Sin(Clock * 29.f)) : 0.f);

	SmokePause -= DeltaSeconds;
	if (NumFlames > 0 && SmokePause <= 0.f)
	{
		SmokePause = 0.16f;
		if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
		{
			const int32 Quad = FMath::RandRange(0, NumFlames - 1) * 4;
			Effects->AddSmoke(FlamePositions[1][Quad] + FVector(0.0, 0.0, 45.0), FVector::ZeroVector, 0.9f);
		}
	}
}

void AStreetFire::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Clock += DeltaSeconds;
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		if (Player->PlayerCameraManager)
		{
			Eye = Player->PlayerCameraManager->GetCameraLocation();
		}
	}
	UpdateLeaks(DeltaSeconds);
	UpdateSpots(DeltaSeconds);
	UpdatePeople(DeltaSeconds);
	if (bSpotsChanged)
	{
		DrawSpots();
	}
	DrawFlames(DeltaSeconds);
}
