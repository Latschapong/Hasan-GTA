// Grand Theft Automechatroniker

#include "WaterSplash.h"
#include "AutoMaterials.h"
#include "GameClock.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
	enum ESplashPart : int32 { SplashDrops, SplashSpray, SplashRings, SplashFoam, SplashBubbles, SplashPrints, NumSplashParts };
	constexpr int32 SplashCounts[NumSplashParts] = { 260, 40, 24, 60, 90, 90 };
	/** A ring is a strip of this many quads */
	constexpr int32 RingSteps = 20;
	const FLinearColor SplashColors[NumSplashParts] = {
		FLinearColor(0.62f, 0.72f, 0.77f, 0.7f), FLinearColor(0.60f, 0.68f, 0.72f, 0.3f), FLinearColor(0.70f, 0.80f, 0.84f, 0.42f),
		FLinearColor(0.56f, 0.64f, 0.67f, 0.34f), FLinearColor(0.62f, 0.78f, 0.82f, 0.55f), FLinearColor(0.012f, 0.014f, 0.017f, 0.5f) };
	constexpr double SplashGravity = 980.0;
}

AWaterSplash::AWaterSplash()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);
	RootComponent = Mesh;
}

AWaterSplash* AWaterSplash::Get(UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AWaterSplash> It(World); It; ++It)
	{
		return *It;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AWaterSplash* Splash = World->SpawnActor<AWaterSplash>(AWaterSplash::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (!Splash)
	{
		return nullptr;
	}
	Splash->Drops.SetNum(SplashCounts[SplashDrops]);
	Splash->Sprays.SetNum(SplashCounts[SplashSpray]);
	Splash->Rings.SetNum(SplashCounts[SplashRings]);
	Splash->Foams.SetNum(SplashCounts[SplashFoam]);
	Splash->Bubbles.SetNum(SplashCounts[SplashBubbles]);
	Splash->Prints.SetNum(SplashCounts[SplashPrints]);
	for (int32 Part = 0; Part < NumSplashParts; ++Part)
	{
		Splash->MakeSection(Part, SplashCounts[Part] * (Part == SplashRings ? RingSteps : 1));
	}
	return Splash;
}

void AWaterSplash::MakeSection(int32 Section, int32 NumQuads)
{
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<int32> Triangles;
	Positions.Init(FVector::ZeroVector, NumQuads * 4);
	Normals.Init(FVector(0.0, 0.0, 1.0), NumQuads * 4);
	for (int32 Quad = 0; Quad < NumQuads; ++Quad)
	{
		// Of a ring one sees the middle of the soft picture, stretched along it
		const double Low = Section == SplashRings ? 0.46 : 0.0;
		for (const FVector2D& Corner : { FVector2D(Low, 0.0), FVector2D(1.0 - Low, 0.0), FVector2D(1.0 - Low, 1.0), FVector2D(Low, 1.0) })
		{
			UVs.Add(Corner);
		}
		for (const int32 Step : { 0, 1, 2, 0, 2, 3 })
		{
			Triangles.Add(Quad * 4 + Step);
		}
	}
	Mesh->CreateMeshSection(Section, Positions, Triangles, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
	UMaterialInterface* Puff = AutoMaterials::SoftPuff();
	UMaterialInstanceDynamic* Look = Puff ? UMaterialInstanceDynamic::Create(Puff, this) : nullptr;
	if (Look)
	{
		Look->SetVectorParameterValue(TEXT("Color"), SplashColors[Section]);
		Look->SetScalarParameterValue(TEXT("Soft"), Section == SplashSpray ? 40.f : 1.f);
		Mesh->SetMaterial(Section, Look);
	}
	Looks.Add(Look);
}

void AWaterSplash::SetColors()
{
	for (int32 Part = 0; Part < Looks.Num(); ++Part)
	{
		if (Looks[Part])
		{
			const FLinearColor& Color = SplashColors[Part];
			const float Light = bDark ? 0.16f : 1.f;
			Looks[Part]->SetVectorParameterValue(TEXT("Color"), FLinearColor(Color.R * Light, Color.G * Light, Color.B * Light, Color.A));
		}
	}
}

void AWaterSplash::AddDrops(const FVector& Place, const FVector& Way, int32 Count, float Spread, float Size, double Floor)
{
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FDrop& Drop = Drops[NextDrop];
		NextDrop = (NextDrop + 1) % Drops.Num();
		Drop = FDrop();
		Drop.At = Place;
		Drop.Speed = Way * FMath::FRandRange(0.6, 1.15) + FMath::VRand() * (Spread * FMath::FRand());
		Drop.Size = Size * FMath::FRandRange(0.5f, 1.3f);
		Drop.Life = 2.5f;
		Drop.End = Floor;
	}
	Busy = 6.f;
}

void AWaterSplash::AddRing(const FVector& Place, float Size, float Seconds)
{
	FRing& Ring = Rings[NextRing];
	NextRing = (NextRing + 1) % Rings.Num();
	Ring = FRing();
	Ring.At = Place + FVector(0.0, 0.0, 1.5);
	Ring.Size = Size;
	Ring.Life = Seconds;
	Busy = FMath::Max(Busy, Seconds + 1.f);
}

void AWaterSplash::AddFoam(const FVector& Place, const FVector& Drift, float Size, float Seconds)
{
	FRing& Foam = Foams[NextFoam];
	NextFoam = (NextFoam + 1) % Foams.Num();
	Foam = FRing();
	Foam.At = Place + FVector(0.0, 0.0, 1.0 + 0.02 * NextFoam);
	Foam.Drift = Drift;
	Foam.Size = Size;
	Foam.Life = Seconds;
	Busy = FMath::Max(Busy, Seconds + 1.f);
}

void AWaterSplash::AddPrint(const FVector& Ground, float Size)
{
	FRing& Print = Prints[NextPrint];
	NextPrint = (NextPrint + 1) % Prints.Num();
	Print = FRing();
	Print.At = Ground + FVector(0.0, 0.0, 0.8 + 0.01 * NextPrint);
	Print.Size = Size;
	Print.Life = 16.f;
	Busy = FMath::Max(Busy, Print.Life + 1.f);
}

void AWaterSplash::AddBubbles(const FVector& Place, double Surface, int32 Count, float Size)
{
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FDrop& Bubble = Bubbles[NextBubble];
		NextBubble = (NextBubble + 1) % Bubbles.Num();
		Bubble = FDrop();
		Bubble.At = Place + FMath::VRand() * (3.0 * Size * FMath::FRand());
		Bubble.Speed = FVector(0.0, 0.0, FMath::FRandRange(70.0, 130.0));
		Bubble.Size = Size * FMath::FRandRange(0.3f, 1.1f);
		Bubble.Life = 12.f;
		Bubble.End = Surface;
	}
	Busy = 13.f;
}

void AWaterSplash::AddSplash(const FVector& Place, const FVector& Along, float Power)
{
	const FVector Flat(Along.X, Along.Y, 0.0);
	const int32 Count = FMath::RoundToInt32(10.f + 70.f * FMath::Min(Power, 1.6f));
	const double Wide = 14.0 + 55.0 * Power;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		// A crown: up and out, most of it where he was going
		const double Angle = UE_TWO_PI * FMath::FRand();
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
		AddDrops(Place + Out * (Wide * 0.6), Out * (60.0 + 170.0 * Power) + Flat * 0.25 + FVector(0.0, 0.0, (150.0 + 330.0 * Power) * FMath::FRandRange(0.4, 1.0)), 1, 60.f, 2.f + 2.4f * Power, Place.Z);
	}
	for (int32 Index = 0; Index < FMath::CeilToInt32(5.f * Power); ++Index)
	{
		FDrop& Spray = Sprays[NextSpray];
		NextSpray = (NextSpray + 1) % Sprays.Num();
		Spray = FDrop();
		Spray.At = Place + FVector(FMath::FRandRange(-Wide, Wide), FMath::FRandRange(-Wide, Wide), 10.0);
		Spray.Speed = Flat * 0.15 + FVector(FMath::FRandRange(-50.0, 50.0), FMath::FRandRange(-50.0, 50.0), 100.0 + 190.0 * Power);
		Spray.Size = (26.f + 42.f * Power) * FMath::FRandRange(0.7f, 1.2f);
		Spray.Life = FMath::FRandRange(0.7f, 1.2f);
	}
	for (int32 Index = 0; Index < FMath::CeilToInt32(4.f * Power); ++Index)
	{
		AddFoam(Place + FVector(FMath::FRandRange(-Wide, Wide), FMath::FRandRange(-Wide, Wide), 0.0), Flat * 0.06, 30.f + 60.f * Power, 2.2f + Power);
	}
	AddRing(Place, 60.f + 240.f * Power, 1.4f + 0.9f * Power);
	if (Power > 0.4f)
	{
		AddRing(Place, 35.f + 150.f * Power, 1.9f + Power);
	}
}

void AWaterSplash::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Busy <= 0.f)
	{
		return;
	}
	Busy -= DeltaSeconds;
	if (GameClock::IsNight(GetWorld()) != bDark)
	{
		bDark = !bDark;
		SetColors();
	}

	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const FVector Eye = Player && Player->PlayerCameraManager ? Player->PlayerCameraManager->GetCameraLocation() : FVector(0.0, 0.0, 5000.0);
	for (FDrop& Drop : Drops)
	{
		if (Drop.Life > 0.f)
		{
			Drop.Age += DeltaSeconds;
			Drop.Speed.Z -= SplashGravity * DeltaSeconds;
			Drop.At += Drop.Speed * DeltaSeconds;
			Drop.Life = Drop.Age > Drop.Life || (Drop.Speed.Z < 0.0 && Drop.At.Z < Drop.End) ? 0.f : Drop.Life;
		}
	}
	for (FDrop& Spray : Sprays)
	{
		if (Spray.Life > 0.f)
		{
			Spray.Age += DeltaSeconds;
			Spray.Speed.Z -= 0.5 * SplashGravity * DeltaSeconds;
			Spray.At += Spray.Speed * DeltaSeconds;
			Spray.Life = Spray.Age > Spray.Life ? 0.f : Spray.Life;
		}
	}
	for (FDrop& Bubble : Bubbles)
	{
		if (Bubble.Life > 0.f)
		{
			Bubble.Age += DeltaSeconds;
			const double Wobble = 26.0 * FMath::Sin(9.0 * Bubble.Age + Bubble.Size * 40.0);
			Bubble.At += FVector(Wobble, -0.7 * Wobble, Bubble.Speed.Z) * DeltaSeconds;
			if (Bubble.At.Z > Bubble.End)
			{
				Bubble.Life = 0.f;
				if (Bubble.Size > 2.f && FMath::FRand() < 0.35f)
				{
					AddRing(FVector(Bubble.At.X, Bubble.At.Y, Bubble.End), 9.f * Bubble.Size, 0.9f);
				}
			}
			Bubble.Life = Bubble.Age > Bubble.Life ? 0.f : Bubble.Life;
		}
	}
	for (TArray<FRing>* All : { &Rings, &Foams, &Prints })
	{
		for (FRing& Each : *All)
		{
			Each.Age += DeltaSeconds;
			Each.At += Each.Drift * DeltaSeconds;
		}
	}

	ShowDrops(SplashDrops, Drops, Eye);
	ShowDrops(SplashSpray, Sprays, Eye);
	ShowDrops(SplashBubbles, Bubbles, Eye);
	ShowRings();
	ShowFlat(SplashFoam, Foams, true);
	ShowFlat(SplashPrints, Prints, false);
}

void AWaterSplash::ShowDrops(int32 Section, const TArray<FDrop>& All, const FVector& Eye)
{
	TArray<FVector> Positions;
	Positions.Reserve(All.Num() * 4);
	for (const FDrop& Drop : All)
	{
		if (Drop.Life <= 0.f)
		{
			Positions.AddZeroed(4);
			continue;
		}
		const FVector ToEye = (Eye - Drop.At).GetSafeNormal();
		FVector Along = FVector(0.0, 0.0, 1.0);
		double Long = Drop.Size;
		double Thick = Drop.Size;
		if (Section == SplashDrops)
		{
			// The faster the longer
			Along = Drop.Speed.GetSafeNormal();
			Long = Drop.Size * (1.2 + Drop.Speed.Size() / 170.0);
		}
		else if (Section == SplashSpray)
		{
			const double Part = Drop.Age / Drop.Life;
			Long = Thick = Drop.Size * FMath::Sin(UE_PI * (0.18 + 0.82 * Part)) * (0.8 + 0.7 * Part);
		}
		const FVector Across = FVector::CrossProduct(ToEye, Along).GetSafeNormal();
		const FVector Upright = Section == SplashDrops ? Along : FVector::CrossProduct(Across, ToEye);
		const FVector A = Upright * Long;
		const FVector B = Across * Thick;
		Positions.Append({ Drop.At - A - B, Drop.At + A - B, Drop.At + A + B, Drop.At - A + B });
	}
	Send(Section, Positions);
}

void AWaterSplash::ShowRings()
{
	TArray<FVector> Positions;
	Positions.Reserve(Rings.Num() * RingSteps * 4);
	for (const FRing& Ring : Rings)
	{
		if (Ring.Age >= Ring.Life)
		{
			Positions.AddZeroed(RingSteps * 4);
			continue;
		}
		const double Part = Ring.Age / Ring.Life;
		const double Radius = Ring.Size * (0.12 + 0.88 * (1.0 - FMath::Square(1.0 - Part)));
		// It gets thinner until nothing is left
		const double Half = Ring.Size * 0.085 * (1.0 - Part);
		for (int32 Step = 0; Step < RingSteps; ++Step)
		{
			const double From = UE_TWO_PI * Step / RingSteps;
			const double To = UE_TWO_PI * (Step + 1) / RingSteps;
			const FVector A(FMath::Cos(From), FMath::Sin(From), 0.0);
			const FVector B(FMath::Cos(To), FMath::Sin(To), 0.0);
			Positions.Append({ Ring.At + A * (Radius - Half), Ring.At + B * (Radius - Half), Ring.At + B * (Radius + Half), Ring.At + A * (Radius + Half) });
		}
	}
	Send(SplashRings, Positions);
}

void AWaterSplash::ShowFlat(int32 Section, const TArray<FRing>& All, bool bGrows)
{
	TArray<FVector> Positions;
	Positions.Reserve(All.Num() * 4);
	for (int32 Index = 0; Index < All.Num(); ++Index)
	{
		const FRing& Each = All[Index];
		if (Each.Age >= Each.Life)
		{
			Positions.AddZeroed(4);
			continue;
		}
		const double Part = Each.Age / Each.Life;
		const double Size = Each.Size * (bGrows ? (0.5 + 0.7 * Part) * FMath::Min(1.0, 3.0 * (1.0 - Part)) : FMath::Min(1.0, 2.5 * (1.0 - Part)));
		const double Angle = 2.4 * Index;
		const FVector A = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * Size;
		const FVector B(-A.Y, A.X, 0.0);
		Positions.Append({ Each.At - A - B, Each.At + A - B, Each.At + A + B, Each.At - A + B });
	}
	Send(Section, Positions);
}

void AWaterSplash::Send(int32 Section, const TArray<FVector>& Positions)
{
	TArray<FVector> Normals;
	Normals.Init(FVector(0.0, 0.0, 1.0), Positions.Num());
	Mesh->UpdateMeshSection(Section, Positions, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
}
