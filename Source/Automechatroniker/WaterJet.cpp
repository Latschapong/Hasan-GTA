// Grand Theft Automechatroniker

#include "WaterJet.h"
#include "AutoMaterials.h"
#include "Citizen.h"
#include "CitizenBodyComponent.h"
#include "HasanBalance.h"
#include "HasanBodyComponent.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "PersonRagdoll.h"
#include "WaterSound.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
	constexpr double WaterHeight = 560.0;
	constexpr double WaterGravity = 980.0;
	/** So near to the pipe the water catches people (cm) */
	constexpr double WaterReach = 48.0;
	constexpr double WaterStops = 5.0;

	enum EWaterLook : int32 { Puddle, Column, Drops, Mist, NumWaterLooks };
	constexpr int32 WaterQuads[NumWaterLooks] = { 1, 30, 300, 26 };
	/** As bright as the white smoke of the tyres, a bit blue */
	const FLinearColor WaterColors[NumWaterLooks] = { FLinearColor(0.012f, 0.015f, 0.018f, 0.55f), FLinearColor(0.50f, 0.58f, 0.63f, 0.42f), FLinearColor(0.60f, 0.68f, 0.73f, 0.6f), FLinearColor(0.46f, 0.52f, 0.56f, 0.13f) };

	/** The same number for the same drop every time, 0..1 */
	double WaterDice(int32 Drop, int32 Which)
	{
		return FMath::Frac(FMath::Abs(FMath::Sin(Drop * 12.9898 + Which * 78.233) * 43758.5453));
	}
}

AWaterJet::AWaterJet()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);
	RootComponent = Mesh;
	Sound = CreateDefaultSubobject<UWaterSoundComponent>(TEXT("Sound"));
}

AWaterJet* AWaterJet::Start(UWorld* World, const FVector& Ground, float Seconds)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AWaterJet* Jet = World->SpawnActor<AWaterJet>(AWaterJet::StaticClass(), Ground, FRotator::ZeroRotator, Params);
	if (!Jet)
	{
		return nullptr;
	}
	Jet->Life = Seconds;
	UMaterialInterface* Puff = AutoMaterials::SoftPuff();
	for (int32 Look = 0; Look < NumWaterLooks; ++Look)
	{
		TArray<FVector> Positions;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<int32> Triangles;
		Positions.Init(FVector::ZeroVector, WaterQuads[Look] * 4);
		Normals.Init(FVector(0.0, 0.0, 1.0), WaterQuads[Look] * 4);
		for (int32 Quad = 0; Quad < WaterQuads[Look]; ++Quad)
		{
			for (const FVector2D& Corner : { FVector2D(0.0, 0.0), FVector2D(1.0, 0.0), FVector2D(1.0, 1.0), FVector2D(0.0, 1.0) })
			{
				UVs.Add(Corner);
			}
			for (const int32 Step : { 0, 1, 2, 0, 2, 3 })
			{
				Triangles.Add(Quad * 4 + Step);
			}
		}
		Jet->Mesh->CreateMeshSection(Look, Positions, Triangles, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
		UMaterialInstanceDynamic* Material = Puff ? UMaterialInstanceDynamic::Create(Puff, Jet) : nullptr;
		if (Material)
		{
			Material->SetVectorParameterValue(TEXT("Color"), WaterColors[Look]);
			Material->SetScalarParameterValue(TEXT("Soft"), Look == Mist ? 60.f : 3.f);
			Jet->Mesh->SetMaterial(Look, Material);
		}
		Jet->Looks.Add(Material);
	}
	return Jet;
}

double AWaterJet::GetHeight() const
{
	const double Open = FMath::Clamp(Age / 0.35, 0.0, 1.0) * FMath::Clamp((Life - Age) / WaterStops, 0.0, 1.0);
	return WaterHeight * Open * (1.0 + 0.03 * FMath::Sin(Age * 5.3) + 0.02 * FMath::Sin(Age * 13.1));
}

void AWaterJet::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age > Life + 6.f)
	{
		Destroy();
		return;
	}
	const double Reach = Lift(DeltaSeconds);
	Smooth = Smooth > Reach ? Reach : FMath::Min(Reach, Smooth + 900.0 * DeltaSeconds);
	Sound->Wanted = 0.85f * static_cast<float>(FMath::Min(1.0, GetHeight() / (0.5 * WaterHeight)));
	Draw(Smooth);
}

double AWaterJet::Lift(float DeltaSeconds)
{
	const FVector Ground = GetActorLocation();
	const double Height = GetHeight();
	double Reach = Height;
	Blocked = FMath::Max(0.0, Blocked - 4.0 * DeltaSeconds);
	if (Height < 30.0)
	{
		return Height;
	}

	// ---- Cars: the water pushes from below, less the higher they are. Rarely in the middle, so they tip over ----
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		const FVector Place = It->GetActorLocation();
		if ((Place - Ground).SizeSquared2D() > FMath::Square(260.0) || Place.Z < Ground.Z - 60.0 || Place.Z > Ground.Z + Height + 60.0)
		{
			continue;
		}
		const FTransform& Car = It->GetActorTransform();
		const FVector Local = Car.InverseTransformPosition(FVector(Ground.X, Ground.Y, Place.Z));
		if (FMath::Abs(Local.X) > HasanCarShape::BodyExtent.X + 8.0 || FMath::Abs(Local.Y) > HasanCarShape::BodyExtent.Y + 8.0)
		{
			continue;
		}
		const FVector Point(Ground.X, Ground.Y, Place.Z);
		const double Over = FMath::Max(0.0, Place.Z - Ground.Z - 60.0);
		const double Still = FMath::Clamp(1.0 - It->GetVelocity().Z / 420.0, 0.0, 1.5);
		const double Push = 2.5 * FMath::Clamp(1.0 - Over / (0.6 * Height), 0.0, 1.0) * Still * (Height / WaterHeight);
		It->PushUp(Push * WaterGravity, FMath::Lerp(Point, Place, 0.6));
		Reach = FMath::Min(Reach, FMath::Max(25.0, Place.Z - Ground.Z - 25.0));
		Blocked = 1.0;
	}

	// ---- People: first off their feet, then up as long as they are above it ----
	const auto IsOver = [&](const FVector& Middle) { return (Middle - Ground).SizeSquared2D() < FMath::Square(WaterReach) && Middle.Z > Ground.Z - 30.0 && Middle.Z < Ground.Z + Height; };
	const auto PushOf = [&](const FVector& Middle) { return FVector(FMath::FRandRange(-120.0, 120.0), FMath::FRandRange(-120.0, 120.0), 2.6 * WaterGravity * (1.0 - (Middle.Z - Ground.Z) / Height)) * DeltaSeconds; };
	const auto FirstPush = [] { return FVector(FMath::FRandRange(-110.0, 110.0), FMath::FRandRange(-110.0, 110.0), 560.0); };
	for (TActorIterator<AHasanCharacter> It(GetWorld()); It; ++It)
	{
		const bool bLimp = It->Body->IsLimp();
		const FVector Middle = bLimp ? It->Body->GetRagdoll().GetMiddle() : It->GetActorLocation();
		if (It->Body->IsSitting() || !IsOver(Middle))
		{
			continue;
		}
		if (bLimp)
		{
			It->Body->GetRagdoll().PushAll(PushOf(Middle));
		}
		else if (It->GetController() && !It->Balance->IsFallen())
		{
			It->Balance->Fall(FirstPush());
		}
	}
	for (TActorIterator<ACitizen> It(GetWorld()); It; ++It)
	{
		const FVector Middle = It->GetMiddle();
		if (IsOver(Middle))
		{
			It->Toss(It->Body->IsLimp() ? PushOf(Middle) : FirstPush());
		}
	}
	return Reach;
}

void AWaterJet::Draw(double Reach)
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const FVector Eye = Player && Player->PlayerCameraManager ? Player->PlayerCameraManager->GetCameraLocation() - GetActorLocation() : FVector(-800.0, 0.0, 200.0);
	const FVector Side = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), Eye).GetSafeNormal();
	const double Open = Reach / WaterHeight;

	TArray<FVector> Positions;
	const auto AddQuad = [&Positions](const FVector& Middle, const FVector& Along, const FVector& Across)
	{
		Positions.Append({ Middle - Along - Across, Middle + Along - Across, Middle + Along + Across, Middle - Along + Across });
	};
	const auto Send = [this, &Positions](int32 Look)
	{
		TArray<FVector> Normals;
		Normals.Init(FVector(0.0, 0.0, 1.0), Positions.Num());
		Mesh->UpdateMeshSection(Look, Positions, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
		Positions.Reset();
	};

	// ---- The puddle grows, and stays a moment longer than the water ----
	const double Wet = 70.0 + 330.0 * (1.0 - FMath::Exp(-Age / 9.0));
	AddQuad(FVector(0.0, 0.0, 1.5), FVector(Wet, 0.0, 0.0), FVector(0.0, Wet * 0.9, 0.0));
	Send(Puddle);
	if (Looks[Puddle])
	{
		FLinearColor Color = WaterColors[Puddle];
		Color.A *= FMath::Clamp((Life + 6.f - Age) / 5.f, 0.f, 1.f);
		Looks[Puddle]->SetVectorParameterValue(TEXT("Color"), Color);
	}

	// ---- The column: long clouds above each other that rush upwards ----
	for (int32 Quad = 0; Quad < WaterQuads[Column]; ++Quad)
	{
		const double Part = FMath::Frac(WaterDice(Quad, 1) + Age * (1.1 + 0.5 * WaterDice(Quad, 2)));
		const double Rise = 1.0 - FMath::Square(1.0 - Part); // slower towards the top
		const double Thick = (8.0 + 17.0 * Rise + 13.0 * Rise * Rise * Rise) * FMath::Min(1.0, Open * 3.0 + 0.2) * (0.8 + 0.4 * WaterDice(Quad, 3));
		const double Long = FMath::Max(Thick, 0.17 * Reach) * (1.0 - 0.6 * Rise);
		const FVector Middle = Side * ((WaterDice(Quad, 4) - 0.5) * 72.0 * Rise * Rise) + FVector(0.0, 0.0, FMath::Min(Rise * Reach, Reach - 0.4 * Long));
		AddQuad(FVector(Middle.X, Middle.Y, FMath::Max(Middle.Z, 0.5 * Long)), FVector(0.0, 0.0, Long), Side * Thick);
	}
	Send(Column);

	// ---- Drops: up, over and down. Under a car they shoot out to the sides ----
	const double Fastest = FMath::Sqrt(2.0 * WaterGravity * FMath::Max(Reach, 1.0));
	for (int32 Quad = 0; Quad < WaterQuads[Drops]; ++Quad)
	{
		const double Up = Fastest * (0.72 + 0.32 * WaterDice(Quad, 1));
		const double Flight = 2.0 * Up / WaterGravity;
		const double Turns = Age / Flight + WaterDice(Quad, 2);
		const double Time = FMath::Frac(Turns) * Flight;
		const int32 Again = Quad + 131 * (static_cast<int32>(Turns) % 97); // every time another way
		const double Angle = UE_TWO_PI * WaterDice(Again, 3);
		const double Out = (12.0 + 95.0 * FMath::Square(WaterDice(Again, 4))) * (1.0 + 2.6 * Blocked);
		const FVector Way(FMath::Cos(Angle) * Out, FMath::Sin(Angle) * Out, Up - WaterGravity * Time);
		const FVector Middle(FMath::Cos(Angle) * Out * Time, FMath::Sin(Angle) * Out * Time, FMath::Max(3.0, Up * Time - 0.5 * WaterGravity * Time * Time));
		const FVector ToEye = (Eye - Middle).GetSafeNormal();
		const FVector Along = Way.GetSafeNormal();
		const double Size = (1.6 + 4.6 * FMath::Square(WaterDice(Quad, 5))) * (0.6 + 0.8 * Time / Flight) * FMath::Min(1.0, Open * 4.0);
		AddQuad(Middle, Along * (Size * (1.4 + Way.Size() / 140.0)), FVector::CrossProduct(ToEye, Along).GetSafeNormal() * Size);
	}
	Send(Drops);

	// ---- Mist around the top, and where it comes down ----
	for (int32 Quad = 0; Quad < WaterQuads[Mist]; ++Quad)
	{
		const bool bTop = Quad % 2 == 0;
		const double Part = FMath::Frac(WaterDice(Quad, 1) + Age * 0.55);
		const double Angle = UE_TWO_PI * WaterDice(Quad, 2) + Age * 0.3;
		const double Out = (bTop ? 20.0 + 110.0 * Part : 50.0 + 150.0 * Part) * (1.0 + 0.8 * Blocked);
		const double Size = (40.0 + 75.0 * Part) * FMath::Sin(UE_PI * Part) * FMath::Min(1.0, Open * 2.5);
		const FVector Middle(FMath::Cos(Angle) * Out, FMath::Sin(Angle) * Out, bTop ? Reach * (0.95 - 0.45 * Part * Part) : 25.0 + 30.0 * Part);
		const FVector ToEye = (Eye - Middle).GetSafeNormal();
		const FVector Right = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), ToEye).GetSafeNormal();
		AddQuad(Middle, Right * Size, FVector::CrossProduct(ToEye, Right) * Size);
	}
	Send(Mist);
}
