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
	constexpr int32 MaxPuffs = 80;
	constexpr int32 MaxScorches = 16;
	/** Seconds until splinters are gone */
	constexpr float ChipLife = 7.f;
	constexpr double ChipGravity = 980.0;
	/** Empty cases have a group of their own, so that a burst does not wipe away the splinters of a crash */
	constexpr int32 CasingGroup = MaxChipGroups;
	constexpr int32 MaxFlashes = 4;
	constexpr int32 QuadsPerFlash = 7;
	constexpr int32 MaxTracers = 12;
	constexpr int32 ShotQuads = MaxFlashes * QuadsPerFlash + MaxTracers;
	constexpr float FlashLife = 0.045f;
	constexpr double TracerSpeed = 24000.0;
	constexpr double TracerLength = 420.0;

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
	ShotMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ShotMesh"));
	ScorchMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ScorchMesh"));
	for (UProceduralMeshComponent* Mesh : { SparkMesh.Get(), ChipMesh.Get(), SmokeMesh.Get(), ShotMesh.Get(), ScorchMesh.Get() })
	{
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
	}
	SparkMesh->SetCastShadow(false);
	SmokeMesh->SetCastShadow(false);
	ShotMesh->SetCastShadow(false);
	ScorchMesh->SetCastShadow(false);

	Flash = CreateDefaultSubobject<UPointLightComponent>(TEXT("Flash"));
	Flash->SetupAttachment(RootComponent);
	Flash->SetMobility(EComponentMobility::Movable);
	Flash->SetLightColor(FLinearColor(1.f, 0.45f, 0.12f));
	Flash->SetAttenuationRadius(300.f);
	Flash->SetCastShadows(false);
	Flash->SetIntensity(0.f);

	MuzzleLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleLight"));
	MuzzleLight->SetupAttachment(RootComponent);
	MuzzleLight->SetMobility(EComponentMobility::Movable);
	MuzzleLight->SetLightColor(FLinearColor(1.f, 0.66f, 0.3f));
	MuzzleLight->SetAttenuationRadius(420.f);
	MuzzleLight->SetCastShadows(false);
	MuzzleLight->SetIntensity(0.f);

	BlastLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BlastLight"));
	BlastLight->SetupAttachment(RootComponent);
	BlastLight->SetMobility(EComponentMobility::Movable);
	BlastLight->SetAttenuationRadius(2200.f);
	BlastLight->SetCastShadows(false);
	BlastLight->SetIntensity(0.f);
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
	ChipGroups.SetNum(MaxChipGroups + 1);
	Puffs.SetNum(MaxPuffs);
	MuzzleFlashes.SetNum(MaxFlashes);
	Tracers.SetNum(MaxTracers);

	UMaterialInterface* Puff = AutoMaterials::SoftPuff();
	MakeEmptyQuads(SparkMesh, 0, MaxSparks);
	MakeEmptyQuads(ShotMesh, 0, ShotQuads);
	MakeEmptyQuads(ScorchMesh, 0, MaxScorches);
	ScorchPositions.Init(FVector::ZeroVector, MaxScorches * 4);
	ScorchNormals.Init(FVector(0.0, 0.0, 1.0), MaxScorches * 4);
	if (Puff)
	{
		UMaterialInstanceDynamic* Glow = UMaterialInstanceDynamic::Create(Puff, this);
		Glow->SetVectorParameterValue(TEXT("Color"), FLinearColor(11.f, 3.1f, 0.35f, 1.f)); // brighter than the sun on white, so it glows, but still orange
		SparkMesh->SetMaterial(0, Glow);
		UMaterialInstanceDynamic* Fire = UMaterialInstanceDynamic::Create(Puff, this);
		Fire->SetVectorParameterValue(TEXT("Color"), FLinearColor(11.f, 4.4f, 0.8f, 1.f));
		ShotMesh->SetMaterial(0, Fire);
		UMaterialInstanceDynamic* Soot = UMaterialInstanceDynamic::Create(Puff, this);
		Soot->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.006f, 0.005f, 0.005f, 0.9f));
		Soot->SetScalarParameterValue(TEXT("Soft"), 0.6f); // lies right on the ground
		ScorchMesh->SetMaterial(0, Soot);
	}
	else
	{
		AutoModels::Paint(SparkMesh, 0, FLinearColor(1.f, 0.6f, 0.15f));
		AutoModels::Paint(ShotMesh, 0, FLinearColor(1.f, 0.7f, 0.25f));
	}
	SparkMesh->SetVisibility(false);
	ShotMesh->SetVisibility(false);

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
	for (int32 Group = 0; Group <= CasingGroup; ++Group)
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

void ACrashEffects::AddSparks(const FVector& Location, const FVector& Away, const FVector& Along, int32 Count, float Size)
{
	const float Ground = FindGround(Location);
	for (int32 Index = 0; Index < FMath::Min(Count, MaxSparks); ++Index)
	{
		FCrashSpark& Spark = Sparks[NextSpark];
		NextSpark = (NextSpark + 1) % MaxSparks;
		Spark.Position = Location + FMath::VRand() * (6.0 * Size);
		Spark.Velocity = Along * FMath::FRandRange(0.15, 0.75) + (Away + FMath::VRand() * 0.9) * FMath::FRandRange(90.0, 480.0) + FVector(0.0, 0.0, FMath::FRandRange(40.0, 260.0));
		Spark.Age = 0.f;
		Spark.Life = FMath::FRandRange(0.25f, 0.95f);
		Spark.GroundHeight = Ground;
		Spark.Size = Size;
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
	Puff.Strength = 1.f;
	Puff.Heat = 0.f;
	Puff.Growth = 2.6f;
}

FCrashPuff& ACrashEffects::NewPuff(const FVector& Location, const FVector& Velocity, float Life, float Size)
{
	AddSmoke(Location, FVector::ZeroVector, 0.f);
	FCrashPuff& Puff = Puffs[(NextPuff + MaxPuffs - 1) % MaxPuffs];
	Puff.Position = Location;
	Puff.Velocity = Velocity;
	Puff.Life = Life;
	Puff.Size = Size;
	return Puff;
}

void ACrashEffects::AddExplosion(const FVector& Location, float Power)
{
	const double Reach = 0.6 + 0.4 * Power;
	for (int32 Index = 0; Index < 9; ++Index)
	{
		// Black smoke first: it lies behind the fire and stays longer
		FVector Away = FMath::VRand();
		Away.Z = FMath::Abs(Away.Z);
		FCrashPuff& Cloud = NewPuff(Location + Away * 70.0 * Reach, Away * FMath::FRandRange(60.0, 190.0) + FVector(0.0, 0.0, FMath::FRandRange(110.0, 250.0)),
			FMath::FRandRange(2.2f, 3.8f), FMath::FRandRange(60.f, 95.f) * static_cast<float>(Reach));
		Cloud.Darkness = FMath::FRandRange(0.85f, 1.f);
		Cloud.Growth = 1.8f;
		Cloud.Strength = 1.2f;
	}
	for (int32 Index = 0; Index < 13; ++Index)
	{
		FVector Away = FMath::VRand();
		Away.Z = FMath::Abs(Away.Z) * 1.2;
		FCrashPuff& Fire = NewPuff(Location + Away * 35.0 * Reach, Away * FMath::FRandRange(180.0, 620.0) * Reach,
			FMath::FRandRange(0.45f, 0.95f), FMath::FRandRange(48.f, 85.f) * static_cast<float>(Reach));
		Fire.Heat = FMath::FRandRange(0.8f, 1.2f);
		Fire.Darkness = 1.f;
		Fire.Growth = 1.5f;
		Fire.Strength = 1.6f;
	}
	const FVector Up(0.0, 0.0, 1.0);
	AddSparks(Location, Up * 0.9, FVector::ZeroVector, 70);
	for (int32 Index = 1; Index <= 70; ++Index)
	{
		FCrashSpark& Spark = Sparks[(NextSpark + MaxSparks - Index) % MaxSparks];
		Spark.Velocity = Spark.Velocity * FMath::FRandRange(1.6, 3.4);
		Spark.Life *= 1.6f;
	}
	AddChips(Location, Up, FVector::ZeroVector, FLinearColor(0.05f, 0.045f, 0.04f), ChipsPerGroup, 6.f);
	AddChips(Location, Up, FVector::ZeroVector, FLinearColor(0.2f, 0.18f, 0.16f), ChipsPerGroup, 4.f);
	AddScorch(Location, 150.f * Power);
	BlastLight->SetWorldLocation(Location + FVector(0.0, 0.0, 130.0));
	BlastLight->SetLightColor(FLinearColor(1.f, 0.52f, 0.2f));
	BlastPower = 1.f;
}

void ACrashEffects::AddFlashbang(const FVector& Location)
{
	for (int32 Index = 0; Index < 5; ++Index)
	{
		const FVector Away = FMath::VRand();
		FCrashPuff& Cloud = NewPuff(Location + Away * 15.0, Away * 130.0 + FVector(0.0, 0.0, 60.0), FMath::FRandRange(0.9f, 1.6f), FMath::FRandRange(28.f, 45.f));
		Cloud.Strength = 1.3f;
	}
	AddSparks(Location, FVector(0.0, 0.0, 0.6), FVector::ZeroVector, 35);
	BlastLight->SetWorldLocation(Location + FVector(0.0, 0.0, 60.0));
	BlastLight->SetLightColor(FLinearColor(0.9f, 0.95f, 1.f));
	BlastPower = 1.f;
}

void ACrashEffects::AddFlame(const FVector& Location, const FVector& Along, float Size)
{
	FCrashPuff& Fire = NewPuff(Location, Along * 0.5 + FVector(FMath::FRandRange(-25.0, 25.0), FMath::FRandRange(-25.0, 25.0), FMath::FRandRange(130.0, 230.0)),
		FMath::FRandRange(0.45f, 0.8f), Size * FMath::FRandRange(0.75f, 1.2f));
	Fire.Heat = FMath::FRandRange(0.5f, 0.8f);
	Fire.Darkness = 1.f;
	Fire.Growth = 0.7f;
	Fire.Strength = 1.2f;
}

void ACrashEffects::AddTyreSmoke(const FVector& Location, const FVector& Along, float Amount)
{
	FCrashPuff* Puff = SmokeMaterials.Num() > 0 ? &NewPuff(Location, Along + FMath::VRand() * 35.0 + FVector(0.0, 0.0, 45.0), FMath::FRandRange(0.9f, 1.6f), FMath::FRandRange(12.f, 18.f) + 8.f * Amount) : nullptr;
	if (Puff)
	{
		Puff->Darkness = 0.f;
		Puff->Strength = 0.35f + 0.5f * Amount;
		Puff->Growth = 4.2f;
	}
}

void ACrashEffects::AddTrail(const FVector& Location, const FVector& Away)
{
	FCrashPuff& Cloud = NewPuff(Location, Away * 120.0 + FMath::VRand() * 25.0, FMath::FRandRange(0.6f, 1.1f), FMath::FRandRange(9.f, 14.f));
	Cloud.Darkness = 0.15f;
	Cloud.Growth = 3.2f;
}

void ACrashEffects::AddScorch(const FVector& Location, float Size)
{
	const double Ground = FindGround(Location);
	if (Location.Z - Ground > 160.0)
	{
		return; // too high up
	}
	const FVector Middle(Location.X, Location.Y, Ground + 1.2 + 0.05 * NextScorch);
	const double Angle = FMath::FRandRange(0.0, 3.1);
	const FVector A = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * Size;
	const FVector B = FVector(-FMath::Sin(Angle), FMath::Cos(Angle), 0.0) * Size;
	const FVector Corners[4] = { Middle - A - B, Middle + A - B, Middle + A + B, Middle - A + B };
	for (int32 Corner = 0; Corner < 4; ++Corner)
	{
		ScorchPositions[NextScorch * 4 + Corner] = Corners[Corner];
	}
	NextScorch = (NextScorch + 1) % MaxScorches;
	ScorchMesh->UpdateMeshSection(0, ScorchPositions, ScorchNormals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
}

void ACrashEffects::AddDust(const FVector& Location, const FVector& Away, float Size)
{
	AddSmoke(Location, FVector::ZeroVector, 0.12f);
	if (SmokeMaterials.Num() == 0)
	{
		return;
	}
	FCrashPuff& Puff = Puffs[(NextPuff + MaxPuffs - 1) % MaxPuffs];
	Puff.Position = Location;
	Puff.Velocity = Away * FMath::FRandRange(60.0, 130.0) + FVector(0.0, 0.0, FMath::FRandRange(10.0, 40.0));
	Puff.Life = FMath::FRandRange(0.35f, 0.7f);
	Puff.Size = Size * FMath::FRandRange(0.8f, 1.2f);
	Puff.Strength = 0.9f;
}

void ACrashEffects::AddMuzzleFlash(const FVector& Location, const FVector& Direction, float Size)
{
	FMuzzleFlash& Fire = MuzzleFlashes[NextFlash];
	NextFlash = (NextFlash + 1) % MaxFlashes;
	Fire.Position = Location;
	Fire.Direction = Direction;
	Fire.Size = Size * FMath::FRandRange(0.8f, 1.2f);
	Fire.Turn = FMath::FRandRange(0.f, UE_PI);
	Fire.Age = 0.f;
	MuzzleLight->SetWorldLocation(Location + Direction * 20.0);
	MuzzlePower = FMath::Min(1.f, 0.6f * Size);
	ShotMesh->SetVisibility(true);
}

void ACrashEffects::AddTracer(const FVector& Start, const FVector& End)
{
	const double Length = (End - Start).Size();
	if (Length < 200.0)
	{
		return; // too short to see
	}
	FBulletTracer& Tracer = Tracers[NextTracer];
	NextTracer = (NextTracer + 1) % MaxTracers;
	Tracer.Start = Start;
	Tracer.Way = (End - Start) / Length;
	Tracer.Length = Length;
	Tracer.Travelled = FMath::FRandRange(60.0, 300.0);
	Tracer.bFlying = true;
	ShotMesh->SetVisibility(true);
}

void ACrashEffects::AddCasing(const FVector& Location, const FVector& Away, const FVector& Along, const FLinearColor& Color, float Size)
{
	FCrashChips& Group = ChipGroups[CasingGroup];
	if (Group.Age > ChipLife || Group.Chips.Num() != ChipsPerGroup)
	{
		Group.Chips.Reset();
		Group.Chips.SetNum(ChipsPerGroup);
		for (FCrashChip& Old : Group.Chips)
		{
			Old.Shape = FVector::ZeroVector;
		}
	}
	Group.Age = 0.f;
	Group.GroundHeight = FindGround(Location);
	FCrashChip& Case = Group.Chips[NextCasing];
	NextCasing = (NextCasing + 1) % ChipsPerGroup;
	Case.Position = Location;
	Case.Velocity = Along + Away * FMath::FRandRange(150.0, 230.0) + FMath::VRand() * 25.0;
	Case.SpinAxis = FMath::VRand();
	Case.Shape = FVector(1.0, 0.45, 0.6) * Size;
	Case.Angle = FMath::FRandRange(0.f, UE_TWO_PI);
	Case.Spin = FMath::FRandRange(-25.f, 25.f);
	AutoModels::Paint(ChipMesh, CasingGroup, Color);
	ChipMesh->SetMeshSectionVisible(CasingGroup, true);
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
	UpdateShots(DeltaSeconds, Eye);
}

void ACrashEffects::UpdateShots(float DeltaSeconds, const FVector& Eye)
{
	if (MuzzlePower > 0.f)
	{
		MuzzleLight->SetIntensity(2600.f * MuzzlePower);
		MuzzlePower = MuzzlePower < 0.03f ? 0.f : MuzzlePower * FMath::Exp(-DeltaSeconds * 32.f);
		if (MuzzlePower <= 0.f)
		{
			MuzzleLight->SetIntensity(0.f);
		}
	}
	if (BlastPower > 0.f)
	{
		BlastLight->SetIntensity(60000.f * BlastPower);
		BlastPower = BlastPower < 0.02f ? 0.f : BlastPower * FMath::Exp(-DeltaSeconds * 6.f);
		if (BlastPower <= 0.f)
		{
			BlastLight->SetIntensity(0.f);
		}
	}
	if (!ShotMesh->IsVisible())
	{
		return;
	}

	bool bAny = false;
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	Positions.Init(FVector::ZeroVector, ShotQuads * 4);
	Normals.Init(FVector(0.0, 0.0, 1.0), ShotQuads * 4);
	auto SetQuad = [&Positions](int32 Quad, const FVector& Middle, const FVector& Along, const FVector& Across)
	{
		Positions[Quad * 4] = Middle - Along - Across;
		Positions[Quad * 4 + 1] = Middle + Along - Across;
		Positions[Quad * 4 + 2] = Middle + Along + Across;
		Positions[Quad * 4 + 3] = Middle - Along + Across;
	};

	for (int32 Index = 0; Index < MaxFlashes; ++Index)
	{
		FMuzzleFlash& Fire = MuzzleFlashes[Index];
		if (Fire.Age >= FlashLife)
		{
			continue;
		}
		bAny = true;
		const double Size = Fire.Size * (1.0 - 0.5 * Fire.Age / FlashLife);
		const FVector Right = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), Fire.Direction).GetSafeNormal();
		const FVector UpDir = FVector::CrossProduct(Fire.Direction, Right);
		// Two crossed flames along the barrel, and from behind a ragged star around a small bright core
		for (int32 Flame = 0; Flame < 2; ++Flame)
		{
			const double Angle = Fire.Turn + Flame * 1.5708;
			const FVector Across = Right * FMath::Cos(Angle) + UpDir * FMath::Sin(Angle);
			SetQuad(Index * QuadsPerFlash + Flame, Fire.Position + Fire.Direction * (15.0 * Size), Fire.Direction * (25.0 * Size), Across * (4.5 * Size));
		}
		const FVector ToEye = (Eye - Fire.Position).GetSafeNormal();
		const FVector Side = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), ToEye).GetSafeNormal();
		const FVector UpSide = FVector::CrossProduct(ToEye, Side);
		const FVector Heart = Fire.Position + Fire.Direction * (6.0 * Size);
		for (int32 Ray = 0; Ray < 4; ++Ray)
		{
			const double Angle = Fire.Turn + Ray * 0.785 + 0.25 * FMath::Sin(Fire.Turn * 7.0 + Ray * 2.1);
			const double Length = 8.5 + 5.0 * FMath::Sin(Fire.Turn * 5.0 + Ray * 2.4);
			const FVector Out = Side * FMath::Cos(Angle) + UpSide * FMath::Sin(Angle);
			SetQuad(Index * QuadsPerFlash + 2 + Ray, Heart + Out * (0.25 * Length * Size), Out * (Length * Size), FVector::CrossProduct(ToEye, Out) * (2.6 * Size));
		}
		SetQuad(Index * QuadsPerFlash + 6, Heart, Side * (4.5 * Size), UpSide * (4.5 * Size));
		Fire.Age += DeltaSeconds; // counted after drawing: even at 20 pictures per second it is seen once
	}

	for (int32 Index = 0; Index < MaxTracers; ++Index)
	{
		FBulletTracer& Tracer = Tracers[Index];
		if (!Tracer.bFlying)
		{
			continue;
		}
		bAny = true;
		const double Head = FMath::Min(Tracer.Travelled, Tracer.Length);
		const double Tail = FMath::Max(0.0, Tracer.Travelled - TracerLength);
		const FVector Middle = Tracer.Start + Tracer.Way * ((Head + Tail) * 0.5);
		const double Far = FMath::Clamp((Eye - Middle).Size() / 1500.0, 0.5, 3.0); // stays visible in the distance
		const FVector Across = FVector::CrossProduct(Tracer.Way, Eye - Middle).GetSafeNormal() * (0.9 * Far);
		SetQuad(MaxFlashes * QuadsPerFlash + Index, Middle, Tracer.Way * ((Head - Tail) * 0.5), Across);
		Tracer.Travelled += TracerSpeed * DeltaSeconds;
		Tracer.bFlying = Tracer.Travelled - TracerLength < Tracer.Length;
	}

	ShotMesh->UpdateMeshSection(0, Positions, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
	if (!bAny)
	{
		ShotMesh->SetVisibility(false);
	}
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
		Spark.Velocity.Z -= ChipGravity * 0.8 * DeltaSeconds;
		Spark.Velocity *= FMath::Max(0.0, 1.0 - 1.1 * DeltaSeconds);
		Spark.Position += Spark.Velocity * DeltaSeconds;
		if (Spark.Position.Z < Spark.GroundHeight + 1.0)
		{
			Spark.Position.Z = Spark.GroundHeight + 1.0;
			Spark.Velocity = FVector(Spark.Velocity.X * 0.7, Spark.Velocity.Y * 0.7, FMath::Abs(Spark.Velocity.Z) * 0.42);
		}

		// A thin streak along the way it flies, turned to the camera
		const float Left = FMath::Clamp(1.f - Spark.Age / Spark.Life, 0.f, 1.f);
		const FVector Streak = Spark.Velocity * 0.032 * Left + Spark.Velocity.GetSafeNormal() * (5.0 * Spark.Size);
		const FVector Side = FVector::CrossProduct(Streak, Eye - Spark.Position).GetSafeNormal() * ((1.1 + 1.9 * Left) * Spark.Size);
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
			Chip.Velocity.Z -= ChipGravity * DeltaSeconds;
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
		const double Size = Puff.Size * (1.0 + Puff.Growth * (Puff.Heat > 0.f ? FMath::Sqrt(Part) : Part));

		const FVector ToEye = (Eye - Puff.Position).GetSafeNormal();
		const FVector Right = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), ToEye).GetSafeNormal();
		const FVector UpDir = FVector::CrossProduct(ToEye, Right);
		const FVector A = (Right * FMath::Cos(Puff.Turn) + UpDir * FMath::Sin(Puff.Turn)) * Size;
		const FVector B = (UpDir * FMath::Cos(Puff.Turn) - Right * FMath::Sin(Puff.Turn)) * Size;
		Positions = { Puff.Position - A - B, Puff.Position + A - B, Puff.Position + A + B, Puff.Position - A + B };
		Normals.Init(ToEye, 4);
		SmokeMesh->UpdateMeshSection(Index, Positions, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());

		const float Grey = FMath::Lerp(0.55f, 0.03f, Puff.Darkness);
		const float Strength = FMath::Lerp(0.34f, 0.6f, Puff.Darkness) * FMath::Min(1.f, Puff.Age * 7.f) * (1.f - Part) * Puff.Strength;
		FLinearColor Color(Grey, Grey, Grey * 1.03f, FMath::Min(1.f, Strength));
		if (Puff.Heat > 0.f)
		{
			// White-yellow, orange, dark red, and then it is just smoke
			const float Glow = Puff.Heat * FMath::Square(FMath::Max(0.f, 1.f - Part * 1.25f));
			Color.R += 13.f * Glow;
			Color.G += 5.6f * Glow * FMath::Sqrt(Glow);
			Color.B += 1.7f * Glow * Glow * Glow;
		}
		SmokeMaterials[Index]->SetVectorParameterValue(TEXT("Color"), Color);
	}
}
