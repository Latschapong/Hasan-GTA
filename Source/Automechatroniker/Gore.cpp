// Grand Theft Automechatroniker

#include "Gore.h"
#include "AutoMaterials.h"
#include "AutoPlayerSettings.h"
#include "CitizenBodyComponent.h"
#include "HasanCar.h"
#include "HasanWeapons.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
	constexpr double BloodGravity = -980.0;
	/** Fully grown: everything in the picture that is not quite clean */
	constexpr float FullSpot = 0.93f;
	/** Seconds until blood is dry and brown */
	constexpr float DryTime = 240.f;

	const int32 LumpCorners = 6;

	FVector RandomWay()
	{
		return FVector(FMath::FRandRange(-1.0, 1.0), FMath::FRandRange(-1.0, 1.0), FMath::FRandRange(-1.0, 1.0)).GetSafeNormal();
	}

	uint8 ToByte(float Value)
	{
		return static_cast<uint8>(255.f * FMath::Clamp(Value, 0.f, 1.f));
	}

	bool WantsBlood()
	{
		return UAutoPlayerSettings::Get()->GetBlood() != EBloodAmount::None;
	}

	bool WantsLessBlood()
	{
		return UAutoPlayerSettings::Get()->GetBlood() == EBloodAmount::Less;
	}
}

AGore::AGore()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SpotMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Spots"));
	DropMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Drops"));
	LumpMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Lumps"));
	MistMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mist"));
	for (UProceduralMeshComponent* Mesh : { SpotMesh.Get(), DropMesh.Get(), LumpMesh.Get(), MistMesh.Get() })
	{
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	SpotMesh->SetCastShadow(false);
	DropMesh->SetCastShadow(false);
	MistMesh->SetCastShadow(false);
}

AGore* AGore::Find(const UWorld* World)
{
	for (TActorIterator<AGore> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

AGore* AGore::Get(UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	if (AGore* Already = Find(World))
	{
		return Already;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<AGore>(AGore::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
}

void AGore::BeginPlay()
{
	Super::BeginPlay();
	Spots.SetNum(SpotsPerBlock * NumBlocks);
	Drops.SetNum(NumDrops);
	Lumps.SetNum(NumLumps);
	Mist.SetNum(NumMist);
	BlockWait.Init(-1.f, NumBlocks);

	const auto MakeQuads = [](int32 Count, TArray<FVector>& Positions, TArray<int32>& Triangles, TArray<FVector2D>& UVs, TArray<FColor>& Colors)
	{
		Positions.Init(FVector::ZeroVector, Count * 4);
		UVs.Init(FVector2D(0.625, 0.625), Count * 4); // inside a pool: nothing but blood
		Colors.Init(FColor(ToByte(FullSpot), 255, 0, 255), Count * 4);
		Triangles.Reset();
		for (int32 Quad = 0; Quad < Count; ++Quad)
		{
			for (const int32 Corner : { 0, 1, 2, 0, 2, 3 })
			{
				Triangles.Add(Quad * 4 + Corner);
			}
		}
	};
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<int32> Triangles;
	TArray<FVector2D> UVs;
	TArray<FColor> Colors;
	UMaterialInterface* Material = AutoMaterials::Blood();

	MakeQuads(SpotsPerBlock, Positions, Triangles, UVs, Colors);
	Normals.Init(FVector(0.0, 0.0, 1.0), Positions.Num());
	for (int32 Block = 0; Block < NumBlocks; ++Block)
	{
		SpotMesh->CreateMeshSection(Block, Positions, Triangles, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false);
		SpotMesh->SetMaterial(Block, Material);
	}
	MakeQuads(NumDrops, Positions, Triangles, UVs, Colors);
	Normals.Init(FVector(0.0, 0.0, 1.0), Positions.Num());
	DropMesh->CreateMeshSection(0, Positions, Triangles, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false);
	DropMesh->SetMaterial(0, Material);

	MakeQuads(1, Positions, Triangles, UVs, Colors);
	Normals.Init(FVector(0.0, 0.0, 1.0), Positions.Num());
	UVs = { FVector2D(0.0, 0.0), FVector2D(1.0, 0.0), FVector2D(1.0, 1.0), FVector2D(0.0, 1.0) };
	for (int32 Index = 0; Index < NumMist; ++Index)
	{
		MistMesh->CreateMeshSection(Index, Positions, Triangles, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false);
		MistMesh->SetMeshSectionVisible(Index, false);
		UMaterialInterface* Puff = AutoMaterials::SoftPuff();
		UMaterialInstanceDynamic* Look = Puff ? UMaterialInstanceDynamic::Create(Puff, this) : nullptr;
		MistMaterials.Add(Look);
		if (Look)
		{
			MistMesh->SetMaterial(Index, Look);
		}
	}

	// Lumps: crooked little eight-sided things
	Positions.Init(FVector::ZeroVector, NumLumps * LumpCorners);
	Normals.Init(FVector(0.0, 0.0, 1.0), Positions.Num());
	UVs.Init(FVector2D(0.625, 0.625), Positions.Num());
	Colors.Reset();
	Triangles.Reset();
	for (int32 Lump = 0; Lump < NumLumps; ++Lump)
	{
		for (int32 Corner = 0; Corner < LumpCorners; ++Corner)
		{
			Colors.Add(FColor(ToByte(FullSpot), 255, static_cast<uint8>(FMath::RandRange(0, 200)), 255));
		}
		const int32 First = Lump * LumpCorners;
		for (const int32 Corner : { 0, 2, 4, 2, 1, 4, 1, 3, 4, 3, 0, 4, 2, 0, 5, 1, 2, 5, 3, 1, 5, 0, 3, 5 })
		{
			Triangles.Add(First + Corner);
		}
	}
	LumpMesh->CreateMeshSection(0, Positions, Triangles, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false);
	LumpMesh->SetMaterial(0, Material);
}

void AGore::Clean()
{
	for (FSpot& Spot : Spots)
	{
		Spot = FSpot();
	}
	for (int32 Block = 0; Block < NumBlocks; ++Block)
	{
		BlockWait[Block] = 0.f;
	}
	Pools.Reset();
}

int32 AGore::CountDrops() const
{
	int32 Count = 0;
	for (const FDrop& Drop : Drops)
	{
		Count += Drop.Life > 0.f ? 1 : 0;
	}
	return Count;
}

bool AGore::Trace(const FVector& From, const FVector& To, FHitResult& OutHit) const
{
	const FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(Gore), /*bTraceComplex*/ false, this);
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	return GetWorld()->LineTraceSingleByObjectType(OutHit, From, To, Objects, TraceParams);
}

// ---------------------------------------------------------------------------------------------
// What happens
// ---------------------------------------------------------------------------------------------

void AGore::Hit(const FVector& Place, const FVector& Way, float Power, const AActor* Body)
{
	if (!WantsBlood())
	{
		return;
	}
	Power *= WantsLessBlood() ? 0.35f : 1.f;
	const FVector Ahead = Way.GetSafeNormal();
	// A little comes back out of the hole, most of it flies on
	const int32 Back = FMath::RoundToInt32(5.f * Power);
	const int32 Through = FMath::RoundToInt32(16.f * Power);
	for (int32 Index = 0; Index < Back; ++Index)
	{
		AddDrop(Place, (RandomWay() * 0.7 - Ahead * 0.8) * FMath::FRandRange(80.0, 230.0) + FVector(0.0, 0.0, 60.0), FMath::FRandRange(0.5f, 1.1f));
	}
	for (int32 Index = 0; Index < Through; ++Index)
	{
		AddDrop(Place + Ahead * FMath::FRandRange(0.0, 14.0), (Ahead + RandomWay() * 0.42) * FMath::FRandRange(140.0, 720.0) * FMath::Sqrt(Power) + FVector(0.0, 0.0, 70.0), FMath::FRandRange(0.5f, 1.5f));
	}
	AddMist(Place + Ahead * 12.0, Ahead * 110.0, 9.f + 9.f * Power);
	if (Power < 0.7f)
	{
		return;
	}

	// ---- The wall behind: a big splash that runs down ----
	const FVector From = Place + Ahead * 25.0;
	const FBulletHit Wall = UHasanWeaponsComponent::Trace(GetWorld(), From, From + Ahead * 420.0, Body);
	if (!Wall.bHit || Cast<AHasanCar>(Wall.Actor))
	{
		return;
	}
	FHitResult Surface;
	Surface.ImpactPoint = Wall.Point;
	Surface.ImpactNormal = Wall.Normal;
	const float Near = static_cast<float>(1.0 - 0.6 * Wall.Distance / 420.0);
	SplashOn(Surface, Ahead, (26.f + 22.f * Power) * Near);
	if (Power >= 1.5f)
	{
		Surface.ImpactPoint += FVector::CrossProduct(Wall.Normal, RandomWay()) * 24.0;
		SplashOn(Surface, Ahead, 34.f * Near);
	}
}

void AGore::Burst(const FVector& Place, const FVector& Way, float Power)
{
	if (!WantsBlood() || WantsLessBlood())
	{
		Hit(Place, Way, Power, nullptr);
		return;
	}
	const FVector Ahead = Way.GetSafeNormal();
	const int32 NumLoose = FMath::RoundToInt32(70.f * Power);
	for (int32 Index = 0; Index < NumLoose; ++Index)
	{
		AddDrop(Place + RandomWay() * 6.0, (RandomWay() + Ahead * 0.6 + FVector(0.0, 0.0, 0.5)) * FMath::FRandRange(90.0, 620.0), FMath::FRandRange(0.7f, 2.2f));
	}
	const int32 NumMeat = FMath::RoundToInt32(11.f * Power);
	for (int32 Index = 0; Index < NumMeat; ++Index)
	{
		AddLump(Place + RandomWay() * 5.0, (RandomWay() + Ahead * 0.7 + FVector(0.0, 0.0, 0.8)) * FMath::FRandRange(120.0, 520.0), FMath::FRandRange(1.4f, 4.6f));
	}
	for (int32 Index = 0; Index < 3; ++Index)
	{
		AddMist(Place + RandomWay() * 9.0, Ahead * 60.0 + RandomWay() * 50.0, 24.f + 9.f * Power);
	}
	FHitResult Ground;
	if (Trace(Place, Place - FVector(0.0, 0.0, 260.0), Ground))
	{
		SplashOn(Ground, FVector(0.0, 0.0, -1.0), 62.f * FMath::Sqrt(Power));
	}
}

void AGore::Drip(const FVector& Place, const FVector& Speed, int32 Count, float Size)
{
	Count = !WantsBlood() ? 0 : WantsLessBlood() ? (Count + 1) / 3 : Count;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		AddDrop(Place, Speed + RandomWay() * 35.0, Size * FMath::FRandRange(0.5f, 1.1f));
	}
}

void AGore::Squirt(const FVector& Place, const FVector& Way, float Strength)
{
	if (!WantsBlood() || (WantsLessBlood() && FMath::FRand() < 0.75f))
	{
		return;
	}
	AddDrop(Place, (Way + RandomWay() * 0.10).GetSafeNormal() * FMath::Lerp(90.0, 330.0, static_cast<double>(Strength)), FMath::FRandRange(0.8f, 1.7f));
}

void AGore::AddPool(const FVector& Place, float Radius, float Seconds)
{
	if (!WantsBlood())
	{
		return;
	}
	Radius *= WantsLessBlood() ? 0.55f : 1.f;
	if (Pools.Num() < MostPools)
	{
		Pools.AddDefaulted();
		NextPool = Pools.Num() - 1;
	}
	else
	{
		NextPool = (NextPool + 1) % MostPools;
	}
	FPool& Pool = Pools[NextPool];
	Pool.Place = Place;
	Pool.Radius = Radius;
	Pool.GrowTime = FMath::Max(0.1f, Seconds);
	Pool.Age = 0.f;

	// Cut into tiles that follow the ground, so that a kerb or a slope does not swallow half of it
	constexpr int32 Tiles = 4;
	FVector Grid[Tiles + 1][Tiles + 1];
	bool bGround[Tiles + 1][Tiles + 1];
	const double Turned = FMath::FRandRange(0.0, 6.2831853);
	const FVector SideA(FMath::Cos(Turned), FMath::Sin(Turned), 0.0);
	const FVector SideB(-SideA.Y, SideA.X, 0.0);
	for (int32 X = 0; X <= Tiles; ++X)
	{
		for (int32 Y = 0; Y <= Tiles; ++Y)
		{
			const FVector Corner = Place + SideA * (Radius * (2.0 * X / Tiles - 1.0)) + SideB * (Radius * (2.0 * Y / Tiles - 1.0));
			FHitResult Ground;
			bGround[X][Y] = Trace(Corner + FVector(0.0, 0.0, 35.0), Corner - FVector(0.0, 0.0, 45.0), Ground);
			Grid[X][Y] = bGround[X][Y] ? Ground.ImpactPoint + Ground.ImpactNormal * 0.7 : Corner;
		}
	}
	const int32 Cell = FirstPool + FMath::RandRange(0, 1);
	const FVector2D Corner(Cell % 4 * 0.25, Cell / 4 * 0.25);
	for (int32 X = 0; X < Tiles; ++X)
	{
		for (int32 Y = 0; Y < Tiles; ++Y)
		{
			if (!bGround[X][Y] || !bGround[X + 1][Y] || !bGround[X + 1][Y + 1] || !bGround[X][Y + 1])
			{
				continue;
			}
			FSpot& Spot = NewSpot();
			const int32 StepX[] = { 0, 1, 1, 0 };
			const int32 StepY[] = { 0, 0, 1, 1 };
			for (int32 Index = 0; Index < 4; ++Index)
			{
				Spot.Corners[Index] = Grid[X + StepX[Index]][Y + StepY[Index]];
				Spot.UVs[Index] = Corner + FVector2D((X + StepX[Index]) * 0.25 / Tiles, (Y + StepY[Index]) * 0.25 / Tiles);
			}
			Spot.Normal = FVector::CrossProduct(Spot.Corners[3] - Spot.Corners[0], Spot.Corners[1] - Spot.Corners[0]).GetSafeNormal();
			Spot.Normal = Spot.Normal.Z < 0.0 ? -Spot.Normal : Spot.Normal;
			Spot.From = 0.1f;
			Spot.To = FullSpot;
			Spot.GrowTime = Pool.GrowTime;
			Spot.Age = 0.f;
		}
	}
}

void AGore::AddSmear(const FVector& From, const FVector& To, float HalfWidth, float Strength)
{
	if (!WantsBlood() || WantsLessBlood())
	{
		return;
	}
	const FVector Middle = (From + To) * 0.5;
	FHitResult Ground;
	if (Trace(Middle + FVector(0.0, 0.0, 40.0), Middle - FVector(0.0, 0.0, 60.0), Ground))
	{
		AddSpot(SmearCell, Ground.ImpactPoint, Ground.ImpactNormal, To - From, (To - From).Size() * 0.62, HalfWidth, 0.2f, 0.45f + 0.48f * Strength, 0.4f);
	}
}

// ---------------------------------------------------------------------------------------------
// Feet and tyres
// ---------------------------------------------------------------------------------------------

namespace
{
	/** Is this place in one of the pools? */
	template <class TPools>
	bool IsInBlood(const TPools& Pools, const FVector& Place)
	{
		for (const auto& Pool : Pools)
		{
			const double Now = Pool.Radius * 0.78 * FMath::Sqrt(FMath::Clamp(Pool.Age / Pool.GrowTime, 0.f, 1.f));
			if (Pool.Age < 150.f && FMath::Abs(Pool.Place.Z - Place.Z) < 45.0 && (Pool.Place - Place).SizeSquared2D() < Now * Now)
			{
				return true;
			}
		}
		return false;
	}
}

void AGore::Step(FBloodyFoot& Foot, const FVector& Place, const FVector& Forward, bool bLeft)
{
	if (IsInBlood(Pools, Place))
	{
		Foot.Wet = 1.f;
		if (FMath::FRandRange(0.f, 1.f) < 0.5f)
		{
			Drip(Place + FVector(0.0, 0.0, 3.0), FVector(0.0, 0.0, 70.0), 3, 0.6f);
		}
		return;
	}
	if (Foot.Wet < 0.1f)
	{
		return;
	}
	FHitResult Ground;
	if (Trace(Place + FVector(0.0, 0.0, 30.0), Place - FVector(0.0, 0.0, 30.0), Ground))
	{
		AddSpot(ShoePrint, Ground.ImpactPoint, Ground.ImpactNormal, FVector::CrossProduct(Ground.ImpactNormal, Forward), bLeft ? 9.0 : -9.0, 15.0, 0.18f + 0.72f * Foot.Wet, 0.18f + 0.72f * Foot.Wet, 0.1f);
	}
	Foot.Wet *= 0.80f;
}

void AGore::Roll(FBloodyFoot& Tyre, const FVector& Place, const FVector& Normal, const FVector& Across, float HalfWidth)
{
	const double Far = (Place - Tyre.Last).Size();
	if (IsInBlood(Pools, Place))
	{
		if (Tyre.Wet < 0.9f && Far > 1.0)
		{
			Drip(Place + Normal * 5.0, FVector(0.0, 0.0, 150.0), 6, 0.9f);
		}
		Tyre.Wet = 1.f;
		Tyre.Last = Place;
		Tyre.LastLeft = Place - Across * HalfWidth;
		Tyre.LastRight = Place + Across * HalfWidth;
		return;
	}
	if (Tyre.Wet < 0.08f || Far < 28.0)
	{
		return;
	}
	const FVector Left = Place - Across * HalfWidth;
	const FVector Right = Place + Across * HalfWidth;
	if (Far < 260.0)
	{
		FSpot& Spot = NewSpot();
		const FVector Up = Normal * 0.8;
		Spot.Corners[0] = Tyre.LastLeft + Up;
		Spot.Corners[1] = Left + Up;
		Spot.Corners[2] = Right + Up;
		Spot.Corners[3] = Tyre.LastRight + Up;
		// Only the middle of the smear, where it is closed
		const FVector2D Corner(SmearCell % 4 * 0.25, SmearCell / 4 * 0.25);
		Spot.UVs[0] = Corner + FVector2D(0.03, 0.06);
		Spot.UVs[1] = Corner + FVector2D(0.22, 0.06);
		Spot.UVs[2] = Corner + FVector2D(0.22, 0.19);
		Spot.UVs[3] = Corner + FVector2D(0.03, 0.19);
		Spot.Normal = Normal;
		Spot.From = Spot.To = 0.12f + 0.8f * Tyre.Wet;
		Spot.GrowTime = 0.1f;
		Spot.Age = 0.f;
	}
	Tyre.Wet *= static_cast<float>(FMath::Exp(-Far / 700.0));
	Tyre.Last = Place;
	Tyre.LastLeft = Left;
	Tyre.LastRight = Right;
}

// ---------------------------------------------------------------------------------------------
// Spots
// ---------------------------------------------------------------------------------------------

AGore::FSpot& AGore::NewSpot()
{
	const int32 Index = SpotsMade++ % Spots.Num();
	BlockWait[Index / SpotsPerBlock] = 0.f;
	return Spots[Index];
}

void AGore::AddSpot(int32 Cell, const FVector& Place, const FVector& Normal, const FVector& Along, double HalfLength, double HalfWidth, float From, float To, float GrowTime)
{
	FVector X = Along - Normal * FVector::DotProduct(Along, Normal);
	X = X.IsNearlyZero() ? FVector::CrossProduct(Normal, FVector(0.3, 1.0, 0.2)) : X;
	X = X.GetSafeNormal();
	const FVector Y = FVector::CrossProduct(Normal, X) * HalfWidth;
	X *= HalfLength; // negative = mirrored
	FSpot& Spot = NewSpot();
	// Every spot lies a hair above the one before
	const FVector Middle = Place + Normal * (0.5 + 0.03 * (SpotsMade % 16));
	Spot.Corners[0] = Middle - X - Y;
	Spot.Corners[1] = Middle + X - Y;
	Spot.Corners[2] = Middle + X + Y;
	Spot.Corners[3] = Middle - X + Y;
	const FVector2D Corner(Cell % 4 * 0.25, Cell / 4 * 0.25);
	Spot.UVs[0] = Corner;
	Spot.UVs[1] = Corner + FVector2D(0.25, 0.0);
	Spot.UVs[2] = Corner + FVector2D(0.25, 0.25);
	Spot.UVs[3] = Corner + FVector2D(0.0, 0.25);
	Spot.Normal = Normal;
	Spot.From = From;
	Spot.To = To;
	Spot.GrowTime = FMath::Max(0.05f, GrowTime);
	Spot.Age = 0.f;
}

void AGore::SplashOn(const FHitResult& Surface, const FVector& Way, float Size)
{
	const FVector Normal = Surface.ImpactNormal;
	const double Straight = -FVector::DotProduct(Way.GetSafeNormal(), Normal);
	if (Straight < 0.5)
	{
		// At a flat angle it is drawn out
		AddSpot(FirstFlying + FMath::RandRange(0, NumFlying - 1), Surface.ImpactPoint, Normal, Way, Size * 1.5, Size * 0.8, 0.3f, FullSpot, 0.12f);
	}
	else
	{
		AddSpot(FirstSplash + FMath::RandRange(0, NumSplashes - 1), Surface.ImpactPoint, Normal, RandomWay(), Size, Size, 0.3f, FullSpot, 0.12f);
	}
	if (FMath::Abs(Normal.Z) < 0.4 && Size > 16.f)
	{
		// The picture's lower side points down the wall
		const FVector Down = FVector(0.0, 0.0, -1.0) - Normal * -Normal.Z;
		const FVector Side = FVector::CrossProduct(Down, Normal);
		const double Long = Size * FMath::FRandRange(0.9, 1.5);
		AddSpot(FirstDrips + FMath::RandRange(0, 1), Surface.ImpactPoint + Down * (Long * 0.7), Normal, Side, Size * 0.62, Long, 0.05f, FullSpot, FMath::FRandRange(5.f, 11.f));
	}
}

void AGore::UpdateSpots(float DeltaSeconds)
{
	const int32 Used = FMath::Min(SpotsMade, Spots.Num());
	for (int32 Index = 0; Index < Used; ++Index)
	{
		Spots[Index].Age += DeltaSeconds;
	}
	for (FPool& Pool : Pools)
	{
		Pool.Age += DeltaSeconds;
	}

	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FColor> Colors;
	int32 Drawn = 0;
	for (int32 Block = 0; Block < NumBlocks; ++Block)
	{
		if (BlockWait[Block] < 0.f)
		{
			continue;
		}
		BlockWait[Block] -= DeltaSeconds;
		if (BlockWait[Block] > 0.f || Drawn >= 6)
		{
			BlockWait[Block] = FMath::Max(BlockWait[Block], 0.f);
			continue;
		}
		++Drawn;
		Positions.Reset();
		Normals.Reset();
		UVs.Reset();
		Colors.Reset();
		bool bGrowing = false;
		bool bFresh = false;
		for (int32 Index = Block * SpotsPerBlock; Index < (Block + 1) * SpotsPerBlock; ++Index)
		{
			const FSpot& Spot = Spots[Index];
			const float Part = FMath::Clamp(Spot.Age / Spot.GrowTime, 0.f, 1.f);
			const float Fresh = 1.f - 0.85f * FMath::Clamp((Spot.Age - 20.f) / DryTime, 0.f, 1.f);
			// Fast at first, slower and slower
			const FColor Color(ToByte(FMath::Lerp(Spot.From, Spot.To, 1.f - FMath::Square(1.f - Part))), ToByte(Fresh), 0, 255);
			bGrowing |= Part < 1.f && Spot.To > 0.f;
			bFresh |= Spot.Age < DryTime + 20.f && Spot.To > 0.f;
			for (int32 Corner = 0; Corner < 4; ++Corner)
			{
				Positions.Add(Spot.To > 0.f ? Spot.Corners[Corner] : FVector::ZeroVector);
				Normals.Add(Spot.Normal);
				UVs.Add(Spot.To > 0.f ? Spot.UVs[Corner] : FVector2D(0.0, 0.0));
				Colors.Add(Color);
			}
		}
		SpotMesh->UpdateMeshSection(Block, Positions, Normals, UVs, Colors, TArray<FProcMeshTangent>());
		BlockWait[Block] = bGrowing ? 0.05f : bFresh ? 4.f : -1.f;
	}
}

// ---------------------------------------------------------------------------------------------
// Drops, mist, lumps and limbs
// ---------------------------------------------------------------------------------------------

void AGore::AddDrop(const FVector& Place, const FVector& Speed, float Size)
{
	FDrop& Drop = Drops[NextDrop];
	NextDrop = (NextDrop + 1) % NumDrops;
	Drop.Place = Place;
	Drop.Checked = Place;
	Drop.Speed = Speed;
	Drop.Size = Size;
	Drop.Life = 2.2f;
}

void AGore::UpdateDrops(float DeltaSeconds, const FVector& Eye)
{
	Odd ^= 1;
	bool bAny = false;
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	Positions.Init(FVector::ZeroVector, NumDrops * 4);
	Normals.Init(FVector(0.0, 0.0, 1.0), NumDrops * 4);
	for (int32 Index = 0; Index < NumDrops; ++Index)
	{
		FDrop& Drop = Drops[Index];
		if (Drop.Life <= 0.f)
		{
			continue;
		}
		bAny = true;
		Drop.Life -= DeltaSeconds;
		Drop.Speed.Z += BloodGravity * DeltaSeconds;
		Drop.Speed *= FMath::Exp(-0.7 * DeltaSeconds);
		Drop.Place += Drop.Speed * DeltaSeconds;
		// Half of them look for the ground in this picture, the others in the next one
		if ((Index & 1) == Odd)
		{
			FHitResult Surface;
			if (Trace(Drop.Checked, Drop.Place + Drop.Speed * (DeltaSeconds * 0.5), Surface))
			{
				Drop.Life = 0.f;
				if (Drop.Size > 1.f || FMath::FRandRange(0.f, 1.f) < 0.55f)
				{
					const FVector Way = Drop.Speed.GetSafeNormal();
					const float Wide = Drop.Size * FMath::FRandRange(2.2f, 5.5f);
					const bool bFlat = -FVector::DotProduct(Way, Surface.ImpactNormal) < 0.55;
					AddSpot(bFlat ? FirstFlying + FMath::RandRange(0, NumFlying - 1) : FirstSplash + FMath::RandRange(0, NumSplashes - 1), Surface.ImpactPoint, Surface.ImpactNormal, bFlat ? Way : RandomWay(),
						bFlat ? Wide * 1.7 : Wide, Wide, FullSpot, FullSpot, 0.05f);
				}
				continue;
			}
			Drop.Checked = Drop.Place;
		}
		// Drawn as a short streak along its way
		const FVector ToEye = (Eye - Drop.Place).GetSafeNormal();
		const FVector Along = Drop.Speed.GetSafeNormal();
		const FVector Side = FVector::CrossProduct(Along, ToEye).GetSafeNormal() * (0.42 * Drop.Size);
		const FVector Half = Along * (0.5 * Drop.Size + FMath::Min(0.006 * Drop.Speed.Size(), 4.0));
		Positions[Index * 4] = Drop.Place - Half;
		Positions[Index * 4 + 1] = Drop.Place - Side;
		Positions[Index * 4 + 2] = Drop.Place + Half;
		Positions[Index * 4 + 3] = Drop.Place + Side;
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			Normals[Index * 4 + Corner] = (ToEye + FVector(0.0, 0.0, 0.7)).GetSafeNormal();
		}
	}
	if (bAny || bDropsShown)
	{
		DropMesh->UpdateMeshSection(0, Positions, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
	}
	bDropsShown = bAny;
}

void AGore::AddMist(const FVector& Place, const FVector& Speed, float Size)
{
	FMist& Puff = Mist[NextMist];
	NextMist = (NextMist + 1) % NumMist;
	Puff.Place = Place;
	Puff.Speed = Speed;
	Puff.Size = Size;
	Puff.Age = 0.f;
}

void AGore::UpdateMist(float DeltaSeconds, const FVector& Eye)
{
	constexpr float MistLife = 0.55f;
	for (int32 Index = 0; Index < NumMist; ++Index)
	{
		FMist& Puff = Mist[Index];
		if (Puff.Age >= MistLife)
		{
			continue;
		}
		Puff.Age += DeltaSeconds;
		const bool bShown = Puff.Age < MistLife;
		MistMesh->SetMeshSectionVisible(Index, bShown);
		if (!bShown)
		{
			continue;
		}
		Puff.Speed *= FMath::Exp(-5.0 * DeltaSeconds);
		Puff.Speed.Z -= 120.0 * DeltaSeconds;
		Puff.Place += Puff.Speed * DeltaSeconds;
		const float Part = Puff.Age / MistLife;
		const double Half = Puff.Size * (0.6 + 1.3 * FMath::Sqrt(Part));
		const FVector ToEye = (Eye - Puff.Place).GetSafeNormal();
		const FVector Side = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), ToEye).GetSafeNormal() * Half;
		const FVector Up = FVector::CrossProduct(ToEye, Side).GetSafeNormal() * Half;
		TArray<FVector> Positions = { Puff.Place - Side - Up, Puff.Place + Side - Up, Puff.Place + Side + Up, Puff.Place - Side + Up };
		TArray<FVector> Normals;
		Normals.Init(ToEye, 4);
		MistMesh->UpdateMeshSection(Index, Positions, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
		if (MistMaterials[Index])
		{
			MistMaterials[Index]->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.16f, 0.006f, 0.005f, 0.75f * FMath::Square(1.f - Part)));
		}
	}
}

void AGore::AddLump(const FVector& Place, const FVector& Speed, float Size)
{
	FLump& Lump = Lumps[NextLump];
	NextLump = (NextLump + 1) % NumLumps;
	Lump.Place = Place;
	Lump.Speed = Speed;
	Lump.Shape = FVector(FMath::FRandRange(0.6, 1.7), FMath::FRandRange(0.5, 1.2), FMath::FRandRange(0.35, 0.9)) * Size;
	Lump.SpinAxis = RandomWay();
	Lump.Spin = FMath::FRandRange(4.f, 22.f);
	Lump.Turned = FQuat(RandomWay(), FMath::FRandRange(0.0, 6.0));
	Lump.bFlying = true;
	Lump.bUsed = true;
	bLumpsMoving = true;
}

void AGore::UpdateLumps(float DeltaSeconds)
{
	if (!bLumpsMoving)
	{
		return;
	}
	bLumpsMoving = false;
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	const FVector Corners[LumpCorners] = { FVector(1.0, 0.1, 0.0), FVector(-0.9, -0.2, 0.2), FVector(0.1, 0.9, 0.1), FVector(-0.1, -1.0, -0.1), FVector(0.2, 0.1, 1.0), FVector(-0.2, 0.0, -0.9) };
	for (FLump& Lump : Lumps)
	{
		if (Lump.bFlying)
		{
			bLumpsMoving = true;
			const FVector Before = Lump.Place;
			Lump.Speed.Z += BloodGravity * DeltaSeconds;
			Lump.Place += Lump.Speed * DeltaSeconds;
			Lump.Turned = FQuat(Lump.SpinAxis, Lump.Spin * DeltaSeconds) * Lump.Turned;
			FHitResult Surface;
			const double Thick = Lump.Shape.Z * 0.6;
			if (Trace(Before, Lump.Place + Lump.Speed.GetSafeNormal() * Thick, Surface))
			{
				const double Into = -FVector::DotProduct(Lump.Speed, Surface.ImpactNormal);
				Lump.Place = Surface.ImpactPoint + Surface.ImpactNormal * Thick;
				Lump.Speed = (Lump.Speed + Surface.ImpactNormal * (Into * 1.28)) * 0.5;
				Lump.Spin *= 0.4f;
				if (Into > 90.0)
				{
					SplashOn(Surface, -Surface.ImpactNormal, static_cast<float>(Lump.Shape.X) * 2.8f);
				}
				Lump.bFlying = Lump.Speed.Size() > 45.0 || Surface.ImpactNormal.Z < 0.5;
			}
			Lump.bFlying &= Lump.Place.Z > -200000.0;
		}
		for (const FVector& Corner : Corners)
		{
			Positions.Add(Lump.bUsed ? Lump.Place + Lump.Turned.RotateVector(Corner * Lump.Shape) : FVector::ZeroVector);
			Normals.Add(Lump.Turned.RotateVector(Corner).GetSafeNormal());
		}
	}
	LumpMesh->UpdateMeshSection(0, Positions, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
}

void AGore::AddPiece(const FBodyPiece& Piece, const TCHAR* Texture, const FVector& Velocity)
{
	if (PieceMeshes.Num() < MostPieces)
	{
		UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this);
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->RegisterComponent();
		PieceMeshes.Add(Mesh);
		Pieces.AddDefaulted();
		NextPiece = PieceMeshes.Num() - 1;
	}
	else
	{
		NextPiece = (NextPiece + 1) % MostPieces;
	}
	UProceduralMeshComponent* Mesh = PieceMeshes[NextPiece];
	Mesh->ClearAllMeshSections();
	Mesh->CreateMeshSection(0, Piece.Positions, Piece.Triangles, Piece.Normals, Piece.UVs, Piece.Colors, TArray<FProcMeshTangent>(), false);
	if (UMaterialInterface* Material = AutoMaterials::Person(Mesh, Texture))
	{
		if (UMaterialInstanceDynamic* Look = Cast<UMaterialInstanceDynamic>(Material))
		{
			Look->SetVectorParameterValue(TEXT("Paint"), Piece.Paint);
		}
		Mesh->SetMaterial(0, Material);
	}
	Mesh->SetWorldLocationAndRotation(Piece.Middle, FQuat::Identity);

	FFlyingPiece& Flying = Pieces[NextPiece];
	double Longest = 0.0;
	for (const FVector& Position : Piece.Positions)
	{
		if (Position.SizeSquared() > Longest)
		{
			Longest = Position.SizeSquared();
			Flying.Long = Position;
		}
	}
	Flying.Long = Flying.Long.GetSafeNormal();
	// How thick it is, across its long side
	double Thick = 0.0;
	for (const FVector& Position : Piece.Positions)
	{
		Thick += (Position - Flying.Long * FVector::DotProduct(Position, Flying.Long)).Size();
	}
	Flying.Radius = static_cast<float>(Thick / FMath::Max(1, Piece.Positions.Num()));
	Flying.Speed = Velocity;
	Flying.SpinAxis = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), Velocity + RandomWay() * 60.0).GetSafeNormal();
	Flying.Spin = FMath::FRandRange(6.f, 14.f);
	Flying.bFlying = true;
	Flying.Bleeding = 0.f;
}

void AGore::UpdatePieces(float DeltaSeconds)
{
	for (int32 Index = 0; Index < Pieces.Num(); ++Index)
	{
		FFlyingPiece& Piece = Pieces[Index];
		if (!Piece.bFlying)
		{
			continue;
		}
		UProceduralMeshComponent* Mesh = PieceMeshes[Index];
		const FVector Before = Mesh->GetComponentLocation();
		Piece.Speed.Z += BloodGravity * DeltaSeconds;
		FVector Place = Before + Piece.Speed * DeltaSeconds;
		FQuat Turned = FQuat(Piece.SpinAxis, Piece.Spin * DeltaSeconds) * Mesh->GetComponentQuat();
		Piece.Bleeding -= DeltaSeconds;
		if (Piece.Bleeding <= 0.f)
		{
			Piece.Bleeding = 0.035f;
			Drip(Before, Piece.Speed * 0.35, 1, 1.3f);
		}
		FHitResult Surface;
		if (Trace(Before, Place + Piece.Speed.GetSafeNormal() * Piece.Radius, Surface))
		{
			const double Into = -FVector::DotProduct(Piece.Speed, Surface.ImpactNormal);
			Place = Surface.ImpactPoint + Surface.ImpactNormal * Piece.Radius;
			Piece.Speed = (Piece.Speed + Surface.ImpactNormal * (Into * 1.32)) * 0.62;
			Piece.Spin *= 0.55f;
			if (Into > 120.0)
			{
				SplashOn(Surface, -Surface.ImpactNormal, 15.f);
			}
			if (Surface.ImpactNormal.Z > 0.5)
			{
				// Falls over until its long side lies on the ground
				const FVector Long = Turned.RotateVector(Piece.Long);
				const FVector Flat = (Long - Surface.ImpactNormal * FVector::DotProduct(Long, Surface.ImpactNormal)).GetSafeNormal();
				Turned = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Long, Flat), 0.5) * Turned;
				if (Piece.Speed.Size() < 40.0 && FMath::Abs(FVector::DotProduct(Long, Surface.ImpactNormal)) < 0.1)
				{
					Piece.bFlying = false;
					AddPool(Place, FMath::FRandRange(17.f, 27.f), 9.f);
				}
			}
		}
		Piece.bFlying &= Place.Z > -200000.0;
		Mesh->SetWorldLocationAndRotation(Place, Turned);
	}
}

void AGore::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FVector Eye = FVector::ZeroVector;
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		Eye = Player->PlayerCameraManager ? Player->PlayerCameraManager->GetCameraLocation() : Eye;
	}
	UpdateDrops(DeltaSeconds, Eye);
	UpdateMist(DeltaSeconds, Eye);
	UpdateLumps(DeltaSeconds);
	UpdatePieces(DeltaSeconds);
	UpdateSpots(DeltaSeconds);
}
