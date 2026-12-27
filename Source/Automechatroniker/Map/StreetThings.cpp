// Grand Theft Automechatroniker

#include "StreetThings.h"
#include "AutoModel.h"
#include "Crate.h"
#include "HasanCar.h"
#include "IslandMap.h"
#include "IslandMesher.h"
#include "SpeedCamera.h"
#include "StreetBin.h"
#include "WaterJet.h"
#include "Yards.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
	/** How a thing feels when you bump into it. Sizes in cm: along the road, away from it, up. */
	struct FThingBody
	{
		FVector HalfSize;
		float BackOffset;   // the box stands this much behind the middle
		float KnockSpeed;   // cm/s; a faster car knocks it over. 0 = never
		float Brake;        // share of its speed that the car loses
		float MassKg;
	};

	const FThingBody& BodyOf(EIslandThing Kind)
	{
		static const FThingBody Bodies[] = {
			{ FVector(9.0, 9.0, 300.0), 0.f, 900.f, 0.22f, 110.f },   // lamp
			{ FVector(95.0, 22.0, 42.0), 0.f, 400.f, 0.10f, 60.f },   // bench
			{ FVector(21.0, 21.0, 55.0), 0.f, 300.f, 0.06f, 35.f },   // bin
			{ FVector(190.0, 6.0, 120.0), 52.f, 0.f, 0.f, 500.f },    // bus shelter: its back wall
			{ FVector(5.0, 5.0, 130.0), 0.f, 300.f, 0.04f, 25.f },    // sign
			{ FVector(6.0, 6.0, 48.0), 0.f, 150.f, 0.01f, 6.f },      // post
			{ FVector(13.0, 13.0, 47.0), 0.f, 800.f, 0.16f, 90.f },   // hydrant
		};
		return Bodies[FMath::Min<int32>(static_cast<int32>(Kind), UE_ARRAY_COUNT(Bodies) - 1)];
	}

	/** Painted lines and cars have no body here. */
	bool HasBody(EIslandThing Kind)
	{
		return Kind < EIslandThing::ParkingSpace;
	}

	constexpr int32 NumSolids = 16;
	constexpr int32 NumLampLights = 14;
	constexpr double LampReach = 85.0;   // metres
	constexpr int32 MaxFallen = 10;
	constexpr float FallenLife = 40.f;
	constexpr int32 MaxLooseCars = 4;
}

// ---- Something that was knocked over ----

AFallenThing::AFallenThing()
{
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetCollisionProfileName(TEXT("PhysicsActor"));
	// The car that did it drives on over it, and cameras do not notice it
	Box->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Box->SetLinearDamping(0.2f);
	Box->SetAngularDamping(0.6f);
	Box->SetCanEverAffectNavigation(false);
	RootComponent = Box;

	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Box);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
}

// ---- The streets ----

AStreetThings::AStreetThings()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AStreetThings::Setup(AIslandMap* InMap, const TSharedPtr<FIslandData>& InData, UMaterialInterface* InMaterial, UMaterialInterface* InLeaves, UMaterialInterface* InGrass)
{
	Map = InMap;
	Data = InData;
	Material = InMaterial;
	LeavesMaterial = InLeaves;
	GrassMaterial = InGrass;
	Radars::Find(*Data, RadarPlaces);
	SpeedCameras.Init(nullptr, RadarPlaces.Num());
	FindBins();
}

void AStreetThings::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	APawn* Player = Controller ? Controller->GetPawn() : nullptr;
	if (!Data || !Map || !Player)
	{
		return;
	}
	const FVector Viewer = Map->MapPosition(Player->GetActorLocation());
	UpdateTiles(Viewer);
	UpdateGreenery(Grass, Viewer, IslandMesher::GrassSquare, GrassDistance, false, GrassMaterial, &IslandMesher::AddGrass);
	UpdateGreenery(Branches, Viewer, IslandMesher::BranchSquare, BranchDistance, true, LeavesMaterial, &IslandMesher::AddBranches);
	if (AHasanCar* Car = Cast<AHasanCar>(Player))
	{
		KnockOver(*Car, DeltaSeconds);
	}
	UpdateSolids(Viewer);

	NextCarCheck -= DeltaSeconds;
	if (NextCarCheck <= 0.f)
	{
		NextCarCheck = 0.1f;
		UpdateRealCars(Viewer);
		UpdateLamps(Viewer);
		UpdateCrates(Viewer);
		UpdateRadars(Viewer);
		UpdateBins(Viewer);
	}
}

void AStreetThings::UpdateLamps(const FVector& Viewer)
{
	TArray<TPair<double, int32>> Near;
	if (Darkness > 0.f)
	{
		ForThingsNear(Viewer, LampReach, [&](int32 Index, const FIslandThing& Thing)
		{
			const double Distance = FVector2D(Thing.X - Viewer.X, Thing.Y - Viewer.Y).Size();
			if (Thing.Kind == EIslandThing::Lamp && Distance < LampReach && !Gone.Contains(Index) && Darkness > IslandMesher::LampMoment(Thing))
			{
				Near.Emplace(Distance, Index);
			}
		});
		Near.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
	}
	// The light fades out towards the first lamp that gets none, so that nobody sees it jump
	const double End = Near.Num() > NumLampLights ? Near[NumLampLights].Key : LampReach;
	if (Near.Num() > NumLampLights)
	{
		Near.SetNum(NumLampLights);
	}
	TMap<int32, double> Wanted;
	for (const TPair<double, int32>& Lamp : Near)
	{
		Wanted.Add(Lamp.Value, Lamp.Key);
	}
	while (Near.Num() > 0 && LampLights.Num() < NumLampLights)
	{
		USpotLightComponent* Light = NewObject<USpotLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->SetCastShadows(false);
		Light->SetLightColor(FLinearColor(1.f, 0.8f, 0.52f));
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetInnerConeAngle(35.f);
		Light->SetOuterConeAngle(72.f);
		Light->SetAttenuationRadius(2400.f);
		Light->SetSourceRadius(12.f);
		Light->RegisterComponent();
		Light->SetVisibility(false);
		LampLights.Add(FLampLight{ Light, INDEX_NONE });
	}

	// Lights that already hang in the right lamp stay there
	TSet<int32> Taken;
	for (FLampLight& Lamp : LampLights)
	{
		if (Wanted.Contains(Lamp.Thing))
		{
			Taken.Add(Lamp.Thing);
		}
		else
		{
			Lamp.Thing = INDEX_NONE;
		}
	}
	int32 Next = 0;
	for (FLampLight& Lamp : LampLights)
	{
		USpotLightComponent* Light = Lamp.Light.Get();
		if (!Light)
		{
			continue;
		}
		if (Lamp.Thing == INDEX_NONE)
		{
			while (Next < Near.Num() && Taken.Contains(Near[Next].Value))
			{
				++Next;
			}
			if (Next < Near.Num())
			{
				Lamp.Thing = Near[Next++].Value;
				Taken.Add(Lamp.Thing);
				const FIslandThing& Thing = Data->Things[Lamp.Thing];
				const FVector2D Head = IslandMesher::LampHead(Thing);
				const FVector Place(Thing.X + FMath::Sin(Thing.Yaw) * (Head.X + 0.25), Thing.Y - FMath::Cos(Thing.Yaw) * (Head.X + 0.25), Thing.Z + Head.Y - 0.2);
				Light->SetWorldLocationAndRotation(GetActorTransform().TransformPosition(IslandMesher::ToUnreal(*Data, Place)), FRotator(-90.f, 0.f, 0.f));
			}
		}
		Light->SetVisibility(Lamp.Thing != INDEX_NONE);
		if (Lamp.Thing != INDEX_NONE)
		{
			// About a tenth of the sun on the road below
			const double Height = IslandMesher::LampHead(Data->Things[Lamp.Thing]).Y;
			const double Fade = FMath::Clamp((End - Wanted[Lamp.Thing]) / 12.0, 0.0, 1.0);
			Light->SetIntensity(static_cast<float>(Sun * 0.20 * Height * Height * Fade));
		}
	}
}

FVector AStreetThings::WorldPlace(const FIslandThing& Thing) const
{
	return GetActorTransform().TransformPosition(IslandMesher::ToUnreal(*Data, FVector(Thing.X, Thing.Y, Thing.Z)));
}

FRotator AStreetThings::WorldTurn(const FIslandThing& Thing) const
{
	// Map angles turn the other way round than Unreal's
	return FRotator(FMath::RadiansToDegrees(Thing.Pitch), GetActorRotation().Yaw - FMath::RadiansToDegrees(Thing.Yaw), 0.0);
}

UProceduralMeshComponent* AStreetThings::MakeMesh(bool bShadow)
{
	UProceduralMeshComponent* Component = NewObject<UProceduralMeshComponent>(this);
	Component->SetupAttachment(RootComponent);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetGenerateOverlapEvents(false);
	Component->SetCanEverAffectNavigation(false);
	Component->SetCastShadow(bShadow);
	Component->RegisterComponent();
	return Component;
}

double AStreetThings::DistanceToTile(int32 Tile, const FVector& Viewer) const
{
	const double Size = Data->TileSize();
	const double X = (Tile % Data->TilesPerSide) * Size - Data->Border;
	const double Y = (Tile / Data->TilesPerSide) * Size - Data->Border;
	const double Dx = FMath::Max3(X - Viewer.X, Viewer.X - X - Size, 0.0);
	const double Dy = FMath::Max3(Y - Viewer.Y, Viewer.Y - Y - Size, 0.0);
	return FMath::Sqrt(Dx * Dx + Dy * Dy);
}

template <class FVisit>
void AStreetThings::ForThingsNear(const FVector& Viewer, double Reach, FVisit Visit) const
{
	for (int32 TileY = Data->TileOf(Viewer.Y - Reach); TileY <= Data->TileOf(Viewer.Y + Reach); ++TileY)
	{
		for (int32 TileX = Data->TileOf(Viewer.X - Reach); TileX <= Data->TileOf(Viewer.X + Reach); ++TileX)
		{
			for (const int32 Index : Data->Tile(TileX, TileY).Things)
			{
				Visit(Index, Data->Things[Index]);
			}
		}
	}
}

void AStreetThings::UpdateTiles(const FVector& Viewer)
{
	TArray<int32> Far;
	for (const TPair<int32, TWeakObjectPtr<UProceduralMeshComponent>>& Tile : Tiles)
	{
		if (DistanceToTile(Tile.Key, Viewer) > DropDistance)
		{
			Far.Add(Tile.Key);
		}
	}
	for (const int32 Tile : Far)
	{
		DropTile(Tile);
	}

	// One new tile per frame, the closest first
	double Best = ShowDistance;
	int32 BestTile = INDEX_NONE;
	for (int32 TileY = Data->TileOf(Viewer.Y - ShowDistance); TileY <= Data->TileOf(Viewer.Y + ShowDistance); ++TileY)
	{
		for (int32 TileX = Data->TileOf(Viewer.X - ShowDistance); TileX <= Data->TileOf(Viewer.X + ShowDistance); ++TileX)
		{
			const int32 Tile = TileY * Data->TilesPerSide + TileX;
			const double Distance = Tiles.Contains(Tile) ? Best : DistanceToTile(Tile, Viewer);
			if (Distance < Best)
			{
				Best = Distance;
				BestTile = Tile;
			}
		}
	}
	if (BestTile != INDEX_NONE)
	{
		FillTile(BestTile);
	}
}

void AStreetThings::UpdateGreenery(FGreenery& Greenery, const FVector& Viewer, double Side, double Distance, bool bShadow, UMaterialInterface* Look,
	void (*Fill)(const FIslandData& Data, int32 SquareX, int32 SquareY, FIslandMesh& Out))
{
	const auto DistanceTo = [&](const FIntPoint& Square)
	{
		const double Dx = (Square.X + 0.5) * Side - Data->Border - Viewer.X;
		const double Dy = (Square.Y + 0.5) * Side - Data->Border - Viewer.Y;
		return FMath::Sqrt(Dx * Dx + Dy * Dy);
	};
	for (auto It = Greenery.Squares.CreateIterator(); It; ++It)
	{
		if (DistanceTo(It.Key()) > Distance + Side)
		{
			if (UProceduralMeshComponent* Mesh = It.Value().Get())
			{
				Mesh->ClearAllMeshSections();
				Greenery.Spare.Add(Mesh);
			}
			It.RemoveCurrent();
		}
	}

	// One new square per frame, the closest first
	double Best = Distance;
	FIntPoint BestSquare(INDEX_NONE, INDEX_NONE);
	const FIntPoint Middle(FMath::FloorToInt32((Viewer.X + Data->Border) / Side), FMath::FloorToInt32((Viewer.Y + Data->Border) / Side));
	const int32 Reach = FMath::CeilToInt32(Distance / Side);
	const int32 NumSquares = FMath::FloorToInt32(Data->TilesPerSide * Data->TileSize() / Side);
	for (int32 Y = FMath::Max(Middle.Y - Reach, 0); Y <= FMath::Min(Middle.Y + Reach, NumSquares - 1); ++Y)
	{
		for (int32 X = FMath::Max(Middle.X - Reach, 0); X <= FMath::Min(Middle.X + Reach, NumSquares - 1); ++X)
		{
			const FIntPoint Square(X, Y);
			const double Away = DistanceTo(Square);
			if (Away < Best && !Greenery.Squares.Contains(Square))
			{
				Best = Away;
				BestSquare = Square;
			}
		}
	}
	if (BestSquare.X == INDEX_NONE)
	{
		return;
	}
	TWeakObjectPtr<UProceduralMeshComponent>& Target = Greenery.Squares.Add(BestSquare);
	FIslandMesh Part;
	Fill(*Data, BestSquare.X, BestSquare.Y, Part);
	if (Part.Triangles.Num() == 0)
	{
		return;
	}
	Target = Greenery.Spare.Num() > 0 ? Greenery.Spare.Pop() : TWeakObjectPtr<UProceduralMeshComponent>(MakeMesh(bShadow));
	if (UProceduralMeshComponent* Mesh = Target.Get())
	{
		Mesh->CreateMeshSection(0, Part.Vertices, Part.Triangles, Part.Normals, Part.UVs, Part.Colors, TArray<FProcMeshTangent>(), false);
		Mesh->SetMaterial(0, Look);
	}
}

void AStreetThings::FillTile(int32 Tile)
{
	Tiles.Add(Tile);
	BuildThings(Tile);
	for (const int32 Index : Data->Tile(Tile % Data->TilesPerSide, Tile / Data->TilesPerSide).Things)
	{
		const FIslandThing& Thing = Data->Things[Index];
		if (Thing.Kind != EIslandThing::ParkedCar)
		{
			continue;
		}
		FIslandThing Model = Thing;
		Model.X = static_cast<float>(Data->Start.X);
		Model.Y = static_cast<float>(Data->Start.Y);
		Model.Z = static_cast<float>(Data->Start.Z);
		Model.Yaw = 0.f;
		Model.Pitch = 0.f;
		FIslandMesh Part;
		IslandMesher::AddThing(*Data, Model, Part);

		UProceduralMeshComponent* Simple = MakeMesh(true);
		Simple->SetWorldLocationAndRotation(WorldPlace(Thing), WorldTurn(Thing));
		Simple->CreateMeshSection(0, Part.Vertices, Part.Triangles, Part.Normals, Part.UVs, Part.Colors, TArray<FProcMeshTangent>(), false);
		Simple->SetMaterial(0, Material);
		SimpleCars.Add(Index, Simple);
	}
	// A real car may still stand there
	for (const FRealCar& Real : RealCars)
	{
		if (Real.Thing != INDEX_NONE)
		{
			ShowSimpleCar(Real.Thing, false);
		}
	}
}

void AStreetThings::BuildThings(int32 Tile)
{
	FIslandMesh Part;
	for (const int32 Index : Data->Tile(Tile % Data->TilesPerSide, Tile / Data->TilesPerSide).Things)
	{
		if (Data->Things[Index].Kind != EIslandThing::ParkedCar && !Gone.Contains(Index))
		{
			IslandMesher::AddThing(*Data, Data->Things[Index], Part);
		}
	}

	TWeakObjectPtr<UProceduralMeshComponent>& Target = Tiles.FindOrAdd(Tile);
	if (Part.Triangles.Num() == 0)
	{
		if (Target.IsValid())
		{
			Target->ClearAllMeshSections();
		}
		return;
	}
	if (!Target.IsValid())
	{
		Target = MakeMesh(true);
	}
	Target->CreateMeshSection(0, Part.Vertices, Part.Triangles, Part.Normals, Part.UVs, Part.Colors, TArray<FProcMeshTangent>(), false);
	Target->SetMaterial(0, Material);
}

void AStreetThings::DropTile(int32 Tile)
{
	const auto Remove = [](const TWeakObjectPtr<UProceduralMeshComponent>& Component)
	{
		if (Component.IsValid())
		{
			Component->ClearAllMeshSections();
			Component->DestroyComponent();
		}
	};
	TWeakObjectPtr<UProceduralMeshComponent> Mesh;
	Tiles.RemoveAndCopyValue(Tile, Mesh);
	Remove(Mesh);
	for (const int32 Index : Data->Tile(Tile % Data->TilesPerSide, Tile / Data->TilesPerSide).Things)
	{
		TWeakObjectPtr<UProceduralMeshComponent> Simple;
		if (SimpleCars.RemoveAndCopyValue(Index, Simple))
		{
			Remove(Simple);
		}
		Gone.Remove(Index); // the town has repaired it
	}
}

// ---- Bumping into things ----

void AStreetThings::UpdateSolids(const FVector& Viewer)
{
	constexpr double Reach = 14.0;
	TArray<TPair<double, int32>> Near;
	ForThingsNear(Viewer, Reach, [&](int32 Index, const FIslandThing& Thing)
	{
		const double Distance = FVector2D(Thing.X - Viewer.X, Thing.Y - Viewer.Y).Size();
		if (HasBody(Thing.Kind) && Distance < Reach && !Gone.Contains(Index))
		{
			Near.Emplace(Distance, Index);
		}
	});
	Near.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
	if (Near.Num() > NumSolids)
	{
		Near.SetNum(NumSolids);
	}

	TSet<int32> Wanted;
	for (const TPair<double, int32>& Thing : Near)
	{
		Wanted.Add(Thing.Value);
	}
	while (Solids.Num() < NumSolids)
	{
		UBoxComponent* Box = NewObject<UBoxComponent>(this);
		Box->SetupAttachment(RootComponent);
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); // a pole must not push the camera around
		Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Box->SetGenerateOverlapEvents(false);
		Box->SetCanEverAffectNavigation(false);
		Box->RegisterComponent();
		Solids.AddDefaulted_GetRef().Box = Box;
	}
	for (FSolidBox& Solid : Solids)
	{
		if (Solid.Thing != INDEX_NONE && !Wanted.Contains(Solid.Thing))
		{
			Solid.Thing = INDEX_NONE;
			Solid.Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		Wanted.Remove(Solid.Thing);
	}
	for (FSolidBox& Solid : Solids)
	{
		if (Wanted.IsEmpty())
		{
			break;
		}
		if (Solid.Thing != INDEX_NONE)
		{
			continue;
		}
		const int32 Index = *Wanted.CreateConstIterator();
		Wanted.Remove(Index);
		const FIslandThing& Thing = Data->Things[Index];
		const FThingBody& Body = BodyOf(Thing.Kind);
		const FRotator Turn = WorldTurn(Thing);
		Solid.Thing = Index;
		Solid.Box->SetBoxExtent(Body.HalfSize);
		Solid.Box->SetWorldLocationAndRotation(WorldPlace(Thing) + Turn.RotateVector(FVector(0.0, -Body.BackOffset, Body.HalfSize.Z)), Turn);
		Solid.Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
}

void AStreetThings::KnockOver(AHasanCar& Car, float DeltaSeconds)
{
	if (!Car.Chassis->IsSimulatingPhysics())
	{
		return;
	}
	const FVector Velocity = Car.Chassis->GetPhysicsLinearVelocity();
	const double Speed = Velocity.Size2D();
	if (Speed < 150.0)
	{
		return;
	}

	// Seen from the car the things come closer. What it reaches within the next two frames falls now, before the car can get stuck on it
	const FTransform Chassis(Car.GetActorRotation(), Car.GetActorLocation());
	const double Ahead = FMath::Clamp(static_cast<double>(DeltaSeconds), 1.0 / 120.0, 0.05) * 2.5;
	const FVector Coming = Chassis.InverseTransformVectorNoScale(Velocity) * -Ahead;
	TArray<int32> Hit;
	const FVector Place = Map->MapPosition(Car.GetActorLocation());
	ForThingsNear(Place, 6.0, [&](int32 Index, const FIslandThing& Thing)
	{
		if (!HasBody(Thing.Kind) || Gone.Contains(Index))
		{
			return;
		}
		const FThingBody& Body = BodyOf(Thing.Kind);
		if (Body.KnockSpeed <= 0.f || Speed < Body.KnockSpeed || FVector2D(Thing.X - Place.X, Thing.Y - Place.Y).Size() > 6.0 + Speed * Ahead * 0.01)
		{
			return;
		}
		FVector From = Chassis.InverseTransformPosition(WorldPlace(Thing));
		if (From.Z > 60.0 || From.Z < -250.0)
		{
			return; // on another level, or the car flies over it
		}
		From.Z = 0.0;
		const FVector Way(Coming.X, Coming.Y, 0.0);
		const double Thick = FMath::Min(Body.HalfSize.X, 40.0) + 6.0;
		const FVector Half(HasanCarShape::BodyExtent.X + Thick, HasanCarShape::BodyExtent.Y + Thick, 50.0);
		const FBox Bumper(-Half, Half);
		if (Bumper.IsInside(From) || FMath::LineBoxIntersection(Bumper, From, From + Way, Way))
		{
			Hit.Add(Index);
		}
	});

	float Left = 1.f;
	for (const int32 Index : Hit)
	{
		Left *= 1.f - BodyOf(Data->Things[Index].Kind).Brake;
		Fall(Index, Velocity);
	}
	if (Hit.Num() > 0)
	{
		Car.Chassis->SetPhysicsLinearVelocity(Velocity * Left);
	}
}

void AStreetThings::UpdateCrates(const FVector& Viewer)
{
	constexpr double CrateSight = 75.0, CrateForget = 130.0;
	for (auto It = Crates.CreateIterator(); It; ++It)
	{
		const FIslandBuilding& Hall = Data->Buildings[It.Key()];
		if (FVector::Dist2D(FVector(Hall.X, Hall.Y, 0.0), Viewer) > CrateForget)
		{
			for (const TWeakObjectPtr<ACrate>& Crate : It.Value())
			{
				if (Crate.IsValid())
				{
					Crate->Destroy();
				}
			}
			It.RemoveCurrent();
		}
	}
	for (int32 TileY = Data->TileOf(Viewer.Y - CrateSight); TileY <= Data->TileOf(Viewer.Y + CrateSight); ++TileY)
	{
		for (int32 TileX = Data->TileOf(Viewer.X - CrateSight); TileX <= Data->TileOf(Viewer.X + CrateSight); ++TileX)
		{
			for (const int32 Index : Data->Tile(TileX, TileY).Buildings)
			{
				const FIslandBuilding& Hall = Data->Buildings[Index];
				if (Crates.Contains(Index) || FVector::Dist2D(FVector(Hall.X, Hall.Y, 0.0), Viewer) > CrateSight)
				{
					continue;
				}
				TArray<Yards::FCratePlace> Places;
				Yards::FindCrates(*Data, Index, Places);
				double Height = 0.0;
				if (Places.Num() > 0 && !Map->FindSolidGround(FVector(Places[0].X, Places[0].Y, Data->GroundHeight(Places[0].X, Places[0].Y)), Height))
				{
					continue;   // the ground is not there yet
				}
				TArray<TWeakObjectPtr<ACrate>>& Row = Crates.Add(Index);
				for (const Yards::FCratePlace& Place : Places)
				{
					if (!Map->FindSolidGround(FVector(Place.X, Place.Y, Data->GroundHeight(Place.X, Place.Y)), Height))
					{
						continue;
					}
					const FVector Ground = Map->WorldPosition(FVector(Place.X, Place.Y, Height));
					for (int32 Number = 0; Number < Place.Num; ++Number)
					{
						Row.Add(ACrate::Put(GetWorld(), Ground + FVector(0.0, 0.0, Number * ACrate::Height), -FMath::RadiansToDegrees(Place.Yaw)));
					}
				}
				if (Row.Num() > 0)
				{
					return;   // one hall at a time
				}
			}
		}
	}
}

void AStreetThings::UpdateRadars(const FVector& Viewer)
{
	constexpr double RadarSight = 220.0, RadarForget = 300.0;
	for (int32 Index = 0; Index < RadarPlaces.Num(); ++Index)
	{
		const Radars::FRadar& Radar = RadarPlaces[Index];
		const double Far = FVector::Dist2D(Radar.Place, Viewer);
		ASpeedCamera* Camera = SpeedCameras[Index].Get();
		double Height = 0.0;
		if (Camera && Far > RadarForget)
		{
			Camera->Destroy();
			SpeedCameras[Index] = nullptr;
		}
		else if (!Camera && Far < RadarSight && Map->FindSolidGround(Radar.Place, Height))
		{
			SpeedCameras[Index] = ASpeedCamera::Put(GetWorld(), Map->WorldPosition(FVector(Radar.Place.X, Radar.Place.Y, Height)),
				-FMath::RadiansToDegrees(Radar.Yaw), Radar.LimitKmh, Radar.Road);
		}
	}
}

void AStreetThings::FindBins()
{
	constexpr int32 EveryLamp = 3;        // has bins beside it
	constexpr double BesideLamp = 1.5, BetweenBins = 0.72, ToRoad = 0.2;
	int32 Number = 0;
	for (int32 Index = 0; Index < Data->Things.Num(); ++Index)
	{
		const FIslandThing& Lamp = Data->Things[Index];
		if (Lamp.Kind != EIslandThing::Lamp || Lamp.Variant != 0 || ++Number % EveryLamp != 0)
		{
			continue;
		}
		const FVector2D Along(FMath::Cos(Lamp.Yaw), FMath::Sin(Lamp.Yaw));
		const FVector2D Road(Along.Y, -Along.X);
		const int32 Row = 1 + (Number / EveryLamp) % 3;
		for (int32 Which = 0; Which < Row; ++Which)
		{
			const FVector2D Spot = FVector2D(Lamp.X, Lamp.Y) + Along * (BesideLamp + BetweenBins * Which) + Road * ToRoad;
			const FIslandTile& Tile = Data->Tile(Data->TileOf(Spot.X), Data->TileOf(Spot.Y));
			const bool bTaken = Tile.Things.ContainsByPredicate([&](int32 Other)
			{
				// A bus shelter is long
				const FIslandThing& Thing = Data->Things[Other];
				const double Room = Thing.Kind == EIslandThing::Shelter ? 3.0 : Thing.Kind == EIslandThing::Bench ? 1.6 : 0.8;
				return FVector2D(Thing.X - Spot.X, Thing.Y - Spot.Y).SizeSquared() < Room * Room;
			});
			if (!bTaken)
			{
				FBinPlace& Bin = BinPlaces.AddDefaulted_GetRef();
				Bin.Place = FVector(Spot.X, Spot.Y, Lamp.Z);
				Bin.Front = Road;
			}
		}
	}
}

void AStreetThings::UpdateBins(const FVector& Viewer)
{
	constexpr double BinSight = 130.0, BinForget = 180.0;
	constexpr double MostUneven = 0.4;    // away from the height of the lamp: not on the pavement any more
	for (FBinPlace& Place : BinPlaces)
	{
		const double Far = FVector::Dist2D(Place.Place, Viewer);
		if (AStreetBin* Bin = Place.Bin.Get())
		{
			if (Far > BinForget)
			{
				Bin->Destroy();
				Place.Bin = nullptr;
			}
			continue;
		}
		double Height = 0.0;
		if (Far < BinSight && Map->FindSolidGround(Place.Place, Height) && FMath::Abs(Height - Place.Place.Z) < MostUneven)
		{
			const FVector Spot(Place.Place.X, Place.Place.Y, Height);
			const FVector Ground = Map->WorldPosition(Spot);
			const FVector Way = Map->WorldPosition(Spot + FVector(Place.Front, 0.0)) - Ground;
			Place.Bin = AStreetBin::Put(GetWorld(), Ground, static_cast<float>(Way.Rotation().Yaw));
		}
	}
}

void AStreetThings::Fall(int32 Index, const FVector& Velocity)
{
	Gone.Add(Index);
	const FIslandThing& Thing = Data->Things[Index];
	BuildThings(Data->TileOf(Thing.Y) * Data->TilesPerSide + Data->TileOf(Thing.X));
	for (FSolidBox& Solid : Solids)
	{
		if (Solid.Thing == Index)
		{
			Solid.Thing = INDEX_NONE;
			Solid.Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}

	Fallen.RemoveAll([](const TWeakObjectPtr<AFallenThing>& Other) { return !Other.IsValid(); });
	if (Fallen.Num() >= MaxFallen)
	{
		Fallen[0]->Destroy();
		Fallen.RemoveAt(0);
	}

	if (Thing.Kind == EIslandThing::Hydrant)
	{
		AWaterJet::Start(GetWorld(), WorldPlace(Thing));
	}

	const FThingBody& Body = BodyOf(Thing.Kind);
	const FVector Middle(0.0, -Body.BackOffset, Body.HalfSize.Z);
	const FRotator Turn = WorldTurn(Thing);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AFallenThing* Part = GetWorld()->SpawnActor<AFallenThing>(AFallenThing::StaticClass(), WorldPlace(Thing) + Turn.RotateVector(Middle) + FVector(0.0, 0.0, 6.0), Turn, Params);
	if (!Part)
	{
		return;
	}
	FIslandThing Model = Thing;
	Model.X = static_cast<float>(Data->Start.X);
	Model.Y = static_cast<float>(Data->Start.Y);
	Model.Z = static_cast<float>(Data->Start.Z);
	Model.Yaw = 0.f;
	Model.Pitch = 0.f;
	FIslandMesh Look;
	IslandMesher::AddThing(*Data, Model, Look);
	for (FColor& Color : Look.Colors)
	{
		Color.A = 255;   // the lamp is broken
	}
	Part->Mesh->CreateMeshSection(0, Look.Vertices, Look.Triangles, Look.Normals, Look.UVs, Look.Colors, TArray<FProcMeshTangent>(), false);
	Part->Mesh->SetMaterial(0, Material);
	Part->Mesh->SetRelativeLocation(-Middle);

	Part->Box->SetBoxExtent(Body.HalfSize);
	Part->Box->SetSimulatePhysics(true);
	Part->Box->SetMassOverrideInKg(NAME_None, Body.MassKg, true);
	// The bumper takes the foot along and the top stays behind, so tall things fall towards the car
	const FVector Way = Velocity.GetSafeNormal2D();
	const double Speed = Velocity.Size2D();
	const double Heavy = FMath::Clamp(1.05 - Body.MassKg * 0.004, 0.55, 1.0);
	Part->Box->SetPhysicsLinearVelocity(Velocity * Heavy + FVector(0.0, 0.0, FMath::Min(Speed * 0.16, 330.0)));
	Part->Box->SetPhysicsAngularVelocityInRadians(FVector::CrossProduct(Way, FVector::UpVector) * FMath::Min(Speed / (Body.HalfSize.Z * 2.5), 7.0)
		+ FVector(0.0, 0.0, FMath::FRandRange(-1.5, 1.5)));
	Part->SetLifeSpan(FallenLife);
	Fallen.Add(Part);
}

// ---- Parked cars ----

void AStreetThings::ShowSimpleCar(int32 Index, bool bShow)
{
	if (const TWeakObjectPtr<UProceduralMeshComponent>* Simple = SimpleCars.Find(Index); Simple && Simple->IsValid())
	{
		(*Simple)->SetVisibility(bShow && !Gone.Contains(Index));
	}
}

void AStreetThings::UpdateRealCars(const FVector& Viewer)
{
	// Who has left? Somebody drove it away or crashed into it: then it is a car like any other
	for (int32 Slot = RealCars.Num() - 1; Slot >= 0; --Slot)
	{
		const FRealCar& Real = RealCars[Slot];
		AHasanCar* Car = Real.Car.Get();
		if (Car && !Car->HasDriver() && !Car->IsWrecked() && FVector::DistSquared2D(Car->GetActorLocation(), Real.Place) < FMath::Square(45.0))
		{
			continue;
		}
		Gone.Add(Real.Thing);
		ShowSimpleCar(Real.Thing, false);
		if (Car)
		{
			LooseCars.Add(Car);
		}
		RealCars.RemoveAtSwap(Slot);
	}
	LooseCars.RemoveAll([](const TWeakObjectPtr<AHasanCar>& Car) { return !Car.IsValid(); });
	for (int32 Index = 0; Index < LooseCars.Num() && LooseCars.Num() > MaxLooseCars; ++Index)
	{
		AHasanCar* Car = LooseCars[Index].Get();
		if (!Car->HasDriver() && !Car->IsOwnedByHasan() && FVector::Dist2D(Map->MapPosition(Car->GetActorLocation()), Viewer) > 250.0)
		{
			Car->Destroy();
			LooseCars.RemoveAt(Index);
			break;
		}
	}

	TArray<TPair<double, int32>> Near;
	ForThingsNear(Viewer, RealCarDistance, [&](int32 Index, const FIslandThing& Thing)
	{
		const double Distance = FVector2D(Thing.X - Viewer.X, Thing.Y - Viewer.Y).Size();
		if (Thing.Kind == EIslandThing::ParkedCar && Distance < RealCarDistance && !Gone.Contains(Index))
		{
			Near.Emplace(Distance, Index);
		}
	});
	Near.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
	if (Near.Num() > MaxRealCars)
	{
		Near.SetNum(MaxRealCars);
	}

	const auto Stands = [this](int32 Index) { return RealCars.ContainsByPredicate([Index](const FRealCar& Real) { return Real.Thing == Index; }); };
	for (const TPair<double, int32>& Next : Near)
	{
		double Height = 0.0;
		const FIslandThing& Thing = Data->Things[Next.Value];
		if (Stands(Next.Value) || !Map->FindSolidGround(FVector(Thing.X, Thing.Y, Thing.Z), Height))
		{
			continue;
		}
		if (RealCars.Num() < MaxRealCars)
		{
			PutCar(RealCars.AddDefaulted_GetRef(), Next.Value);
			if (!RealCars.Last().Car.IsValid())
			{
				RealCars.Pop();
			}
			return; // building a car takes a moment, so only one at a time
		}
		// The one that is furthest away and not needed moves here
		double Furthest = 0.0;
		FRealCar* Free = nullptr;
		for (FRealCar& Real : RealCars)
		{
			const FIslandThing& Old = Data->Things[Real.Thing];
			const double Distance = FVector2D(Old.X - Viewer.X, Old.Y - Viewer.Y).Size();
			if (Distance > Furthest && !Near.ContainsByPredicate([&Real](const TPair<double, int32>& Other) { return Other.Value == Real.Thing; }))
			{
				Furthest = Distance;
				Free = &Real;
			}
		}
		if (!Free)
		{
			return;
		}
		const int32 Old = Free->Thing;
		PutCar(*Free, Next.Value);
		ShowSimpleCar(Old, true);
	}
}

void AStreetThings::PutCar(FRealCar& Real, int32 Index)
{
	const FIslandThing& Thing = Data->Things[Index];
	const FRotator Turn = WorldTurn(Thing);
	const FVector Place = WorldPlace(Thing) + Turn.RotateVector(FVector(0.0, 0.0, 2.0 - HasanCarShape::GroundHeight));
	if (Real.Car.IsValid())
	{
		Real.Car->Chassis->SetSimulatePhysics(false);
		Real.Car->SetActorLocationAndRotation(Place, Turn, false, nullptr, ETeleportType::ResetPhysics);
		Real.Car->Chassis->SetSimulatePhysics(true); // settles on its springs, then it freezes
	}
	else
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Real.Car = GetWorld()->SpawnActor<AHasanCar>(AHasanCar::StaticClass(), Place, Turn, Params);
	}
	if (AHasanCar* Car = Real.Car.Get())
	{
		Real.Thing = Index;
		Real.Place = Place;
		Car->MakeOrdinary(AutoModels::ToLinear(Thing.Color));
		ShowSimpleCar(Index, false);
	}
}
