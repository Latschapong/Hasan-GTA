// Grand Theft Automechatroniker

#include "CrashEffects.h"
#include "AutoMaterials.h"
#include "AutoModel.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
	constexpr int32 MaxSparks = 110;
	constexpr int32 MaxChipGroups = 12;
	constexpr int32 ChipsPerGroup = 16;
	constexpr int32 MaxPuffs = 26;
	/** Seconds until splinters are gone */
	constexpr float ChipLife = 7.f;
	constexpr double Gravity = 980.0;

	/** The four corners of a splinter: a flat, crooked pyramid */
	const FVector ChipCorners[4] = { FVector(1.0, 0.1, -0.25), FVector(-0.6, 0.9, -0.2), FVector(-0.5, -0.8, -0.15), FVector(0.05, 0.0, 0.45) };
	const int32 ChipFaces[4][3] = { { 0, 2, 1 }, { 0, 1, 3 }, { 1, 2, 3 }, { 2, 0, 3 } };

	void MakeEmptyQuads(UProceduralMeshComponent* Mesh, int32 Section, int32 Count)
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
}

ACrashEffects::ACrashEffects()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // after the camera has moved

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SparkMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("SparkMesh"));
	ChipMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ChipMesh"));
	SmokeMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("SmokeMesh"));
	for (UProceduralMeshComponent* Mesh : { SparkMesh.Get(), ChipMesh.Get(), SmokeMesh.Get() })
	{
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
	}
	SparkMesh->SetCastShadow(false);
	SmokeMesh->SetCastShadow(false);

	Flash = CreateDefaultSubobject<UPointLightComponent>(TEXT("Flash"));
	Flash->SetupAttachment(RootComponent);
	Flash->SetMobility(EComponentMobility::Movable);
	Flash->SetLightColor(FLinearColor(1.f, 0.45f, 0.12f));
	Flash->SetAttenuationRadius(300.f);
	Flash->SetCastShadows(false);
	Flash->SetIntensity(0.f);
}

ACrashEffects* ACrashEffects::Get(UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ACrashEffects> It(World); It; ++It)
	{
		return *It;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<ACrashEffects>(ACrashEffects::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
}

void ACrashEffects::BeginPlay()
{
	Super::BeginPlay();

	Sparks.SetNum(MaxSparks);
	ChipGroups.SetNum(MaxChipGroups);
	Puffs.SetNum(MaxPuffs);

	UMaterialInterface* Puff = AutoMaterials::SoftPuff();
	MakeEmptyQuads(SparkMesh, 0, MaxSparks);
	if (Puff)
	{
		UMaterialInstanceDynamic* Glow = UMaterialInstanceDynamic::Create(Puff, this);
		Glow->SetVectorParameterValue(TEXT("Color"), FLinearColor(11.f, 3.1f, 0.35f, 1.f)); // brighter than the sun on white, so it glows, but still orange
		SparkMesh->SetMaterial(0, Glow);
	}
	else
	{
		AutoModels::Paint(SparkMesh, 0, FLinearColor(1.f, 0.6f, 0.15f));
	}
	SparkMesh->SetVisibility(false);

	// Splinters: every face has its own corners, so the edges stay sharp
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<int32> Triangles;
	Positions.Init(FVector::ZeroVector, ChipsPerGroup * 12);
	Normals.Init(FVector(0.0, 0.0, 1.0), ChipsPerGroup * 12);
	for (int32 Index = 0; Index < ChipsPerGroup * 12; ++Index)
	{
		Triangles.Add(Index);
	}
	for (int32 Group = 0; Group < MaxChipGroups; ++Group)
	{
		ChipMesh->CreateMeshSection(Group, Positions, Triangles, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), false);
		ChipMesh->SetMeshSectionVisible(Group, false);
	}

	for (int32 Index = 0; Puff && Index < MaxPuffs; ++Index)
	{
		MakeEmptyQuads(SmokeMesh, Index, 1);
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Puff, this);
		SmokeMesh->SetMaterial(Index, Material);
		SmokeMesh->SetMeshSectionVisible(Index, false);
		SmokeMaterials.Add(Material);
	}
}

float ACrashEffects::FindGround(const FVector& Location) const
{
	FHitResult Hit;
	const FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(CrashGround), /*bTraceComplex*/ false);
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	return GetWorld()->LineTraceSingleByObjectType(Hit, Location + FVector(0.0, 0.0, 30.0), Location - FVector(0.0, 0.0, 600.0), Objects, TraceParams)
		? static_cast<float>(Hit.ImpactPoint.Z)
		: static_cast<float>(Location.Z) - 600.f;
}

void ACrashEffects::AddSparks(const FVector& Location, const FVector& Away, const FVector& Along, int32 Count)
{
	const float Ground = FindGround(Location);
	for (int32 Index = 0; Index < FMath::Min(Count, MaxSparks); ++Index)
	{
		FCrashSpark& Spark = Sparks[NextSpark];
		NextSpark = (NextSpark + 1) % MaxSparks;
		Spark.Position = Location + FMath::VRand() * 6.0;
		Spark.Velocity = Along * FMath::FRandRange(0.15, 0.75) + (Away + FMath::VRand() * 0.9) * FMath::FRandRange(90.0, 480.0) + FVector(0.0, 0.0, FMath::FRandRange(40.0, 260.0));
		Spark.Age = 0.f;
		Spark.Life = FMath::FRandRange(0.25f, 0.95f);
		Spark.GroundHeight = Ground;
	}
	Flash->SetWorldLocation(Location + Away * 25.0 + FVector(0.0, 0.0, 15.0));
	FlashPower = FMath::Min(1.f, FlashPower + Count / 90.f);
	SparkMesh->SetVisibility(true);
}

void ACrashEffects::AddChips(const FVector& Location, const FVector& Away, const FVector& Along, const FLinearColor& Color, int32 Count, float Size)
{
	const int32 Slot = NextChips;
	NextChips = (NextChips + 1) % MaxChipGroups;

	FCrashChips& Group = ChipGroups[Slot];
	Group.Age = 0.f;
	Group.GroundHeight = FindGround(Location);
	Group.Chips.SetNum(FMath::Clamp(Count, 1, ChipsPerGroup));
	for (FCrashChip& Chip : Group.Chips)
	{
		Chip.Position = Location + FMath::VRand() * 14.0;
		Chip.Velocity = Along * FMath::FRandRange(0.2, 0.7) + (Away + FMath::VRand() * 0.8) * FMath::FRandRange(60.0, 330.0) + FVector(0.0, 0.0, FMath::FRandRange(80.0, 330.0));
		Chip.SpinAxis = FMath::VRand();
		Chip.Shape = FVector(FMath::FRandRange(0.5, 1.3), FMath::FRandRange(0.4, 1.0), FMath::FRandRange(0.3, 0.8)) * Size;
		Chip.Angle = FMath::FRandRange(0.f, UE_TWO_PI);
		Chip.Spin = FMath::FRandRange(-22.f, 22.f);
	}
	AutoModels::Paint(ChipMesh, Slot, Color);
	ChipMesh->SetMeshSectionVisible(Slot, true);
}

void ACrashEffects::AddSmoke(const FVector& Location, const FVector& Along, float Darkness)
{
	if (SmokeMaterials.Num() == 0)
	{
		return;
	}
	FCrashPuff& Puff = Puffs[NextPuff];
	SmokeMesh->SetMeshSectionVisible(NextPuff, true);
	NextPuff = (NextPuff + 1) % MaxPuffs;
	Puff.Position = Location + FMath::VRand() * 12.0;
	Puff.Velocity = Along * 0.35 + FVector(FMath::FRandRange(-18.0, 18.0), FMath::FRandRange(-18.0, 18.0), FMath::FRandRange(70.0, 120.0));
	Puff.Age = 0.f;
	Puff.Life = FMath::FRandRange(1.6f, 2.5f);
	Puff.Size = FMath::FRandRange(24.f, 36.f);
	Puff.Turn = FMath::FRandRange(0.f, UE_TWO_PI);
	Puff.Darkness = Darkness;
}

void ACrashEffects::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	FVector Eye = FVector::ZeroVector;
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		if (Player->PlayerCameraManager)
		{
			Eye = Player->PlayerCameraManager->GetCameraLocation();
		}
	}
	UpdateSparks(DeltaSeconds, Eye);
	UpdateChips(DeltaSeconds);
	UpdateSmoke(DeltaSeconds, Eye);
}

void ACrashEffects::UpdateSparks(float DeltaSeconds, const FVector& Eye)
{
	if (FlashPower > 0.f)
	{
		FlashPower = FMath::Max(0.f, FlashPower - DeltaSeconds * 6.f);
		Flash->SetIntensity(1700.f * FlashPower);
	}
	if (!SparkMesh->IsVisible())
	{
		return;
	}

	bool bAny = false;
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	Positions.Init(FVector::ZeroVector, MaxSparks * 4);
	Normals.Init(FVector(0.0, 0.0, 1.0), MaxSparks * 4);
	for (int32 Index = 0; Index < MaxSparks; ++Index)
	{
		FCrashSpark& Spark = Sparks[Index];
		if (Spark.Age >= Spark.Life)
		{
			continue;
		}
		bAny = true;
		Spark.Age += DeltaSeconds;
		Spark.Velocity.Z -= Gravity * 0.8 * DeltaSeconds;
		Spark.Velocity *= FMath::Max(0.0, 1.0 - 1.1 * DeltaSeconds);
		Spark.Position += Spark.Velocity * DeltaSeconds;
		if (Spark.Position.Z < Spark.GroundHeight + 1.0)
		{
			Spark.Position.Z = Spark.GroundHeight + 1.0;
			Spark.Velocity = FVector(Spark.Velocity.X * 0.7, Spark.Velocity.Y * 0.7, FMath::Abs(Spark.Velocity.Z) * 0.42);
		}

		// A thin streak along the way it flies, turned to the camera
		const float Left = FMath::Clamp(1.f - Spark.Age / Spark.Life, 0.f, 1.f);
		const FVector Streak = Spark.Velocity * 0.032 * Left + Spark.Velocity.GetSafeNormal() * 5.0;
		const FVector Side = FVector::CrossProduct(Streak, Eye - Spark.Position).GetSafeNormal() * (1.1 + 1.9 * Left);
		Positions[Index * 4] = Spark.Position - Side;
		Positions[Index * 4 + 1] = Spark.Position + Side;
		Positions[Index * 4 + 2] = Spark.Position + Side - Streak;
		Positions[Index * 4 + 3] = Spark.Position - Side - Streak;
	}
	SparkMesh->UpdateMeshSection(0, Positions, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
	if (!bAny)
	{
		SparkMesh->SetVisibility(false);
	}
}

void ACrashEffects::UpdateChips(float DeltaSeconds)
{
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	for (int32 GroupIndex = 0; GroupIndex < ChipGroups.Num(); ++GroupIndex)
	{
		FCrashChips& Group = ChipGroups[GroupIndex];
		if (Group.Age > ChipLife)
		{
			continue;
		}
		Group.Age += DeltaSeconds;
		if (Group.Age > ChipLife)
		{
			ChipMesh->SetMeshSectionVisible(GroupIndex, false);
			continue;
		}

		// They shrink away at the end instead of popping
		const double Fade = FMath::Clamp((ChipLife - Group.Age) / 0.8f, 0.f, 1.f);
		Positions.Init(FVector::ZeroVector, ChipsPerGroup * 12);
		Normals.Init(FVector(0.0, 0.0, 1.0), ChipsPerGroup * 12);
		for (int32 Index = 0; Index < Group.Chips.Num(); ++Index)
		{
			FCrashChip& Chip = Group.Chips[Index];
			Chip.Velocity.Z -= Gravity * DeltaSeconds;
			Chip.Position += Chip.Velocity * DeltaSeconds;
			Chip.Angle += Chip.Spin * DeltaSeconds;
			const double Floor = Group.GroundHeight + Chip.Shape.Z * 0.3;
			if (Chip.Position.Z < Floor)
			{
				Chip.Position.Z = Floor;
				Chip.Velocity = FVector(Chip.Velocity.X * 0.55, Chip.Velocity.Y * 0.55, FMath::Abs(Chip.Velocity.Z) > 60.0 ? FMath::Abs(Chip.Velocity.Z) * 0.35 : 0.0);
				Chip.Spin *= 0.5f;
			}

			const FQuat Turn(Chip.SpinAxis, Chip.Angle);
			FVector Corners[4];
			for (int32 Corner = 0; Corner < 4; ++Corner)
			{
				Corners[Corner] = Chip.Position + Turn.RotateVector(ChipCorners[Corner] * Chip.Shape) * Fade;
			}
			for (int32 Face = 0; Face < 4; ++Face)
			{
				const FVector A = Corners[ChipFaces[Face][0]];
				const FVector B = Corners[ChipFaces[Face][1]];
				const FVector C = Corners[ChipFaces[Face][2]];
				const FVector Middle = (Corners[0] + Corners[1] + Corners[2] + Corners[3]) * 0.25;
				FVector Normal = FVector::CrossProduct(B - A, C - A).GetSafeNormal();
				if (FVector::DotProduct(Normal, A - Middle) < 0.0)
				{
					Normal = -Normal;
				}
				for (int32 Corner = 0; Corner < 3; ++Corner)
				{
					const int32 Vertex = (Index * 4 + Face) * 3 + Corner;
					Positions[Vertex] = Corners[ChipFaces[Face][Corner]];
					Normals[Vertex] = Normal;
				}
			}
		}
		ChipMesh->UpdateMeshSection(GroupIndex, Positions, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
	}
}

void ACrashEffects::UpdateSmoke(float DeltaSeconds, const FVector& Eye)
{
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	for (int32 Index = 0; Index < SmokeMaterials.Num(); ++Index)
	{
		FCrashPuff& Puff = Puffs[Index];
		if (Puff.Age >= Puff.Life)
		{
			continue;
		}
		Puff.Age += DeltaSeconds;
		if (Puff.Age >= Puff.Life)
		{
			SmokeMesh->SetMeshSectionVisible(Index, false);
			continue;
		}

		Puff.Velocity *= FMath::Max(0.0, 1.0 - 0.9 * DeltaSeconds);
		Puff.Position += Puff.Velocity * DeltaSeconds;
		Puff.Turn += 0.35f * DeltaSeconds;
		const float Part = Puff.Age / Puff.Life;
		const double Size = Puff.Size * (1.0 + 2.6 * Part);

		const FVector ToEye = (Eye - Puff.Position).GetSafeNormal();
		const FVector Right = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), ToEye).GetSafeNormal();
		const FVector UpDir = FVector::CrossProduct(ToEye, Right);
		const FVector A = (Right * FMath::Cos(Puff.Turn) + UpDir * FMath::Sin(Puff.Turn)) * Size;
		const FVector B = (UpDir * FMath::Cos(Puff.Turn) - Right * FMath::Sin(Puff.Turn)) * Size;
		Positions = { Puff.Position - A - B, Puff.Position + A - B, Puff.Position + A + B, Puff.Position - A + B };
		Normals.Init(ToEye, 4);
		SmokeMesh->UpdateMeshSection(Index, Positions, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());

		const float Grey = FMath::Lerp(0.55f, 0.03f, Puff.Darkness);
		const float Strength = FMath::Lerp(0.34f, 0.6f, Puff.Darkness) * FMath::Min(1.f, Puff.Age * 7.f) * (1.f - Part);
		SmokeMaterials[Index]->SetVectorParameterValue(TEXT("Color"), FLinearColor(Grey, Grey, Grey * 1.03f, Strength));
	}
}
