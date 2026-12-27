// Grand Theft Automechatroniker

#include "IslandMap.h"
#include "AutoHud.h"
#include "AutoMaterials.h"
#include "AutoSave.h"
#include "Automechatroniker.h"
#include "Bank.h"
#include "CarWash.h"
#include "CashMachine.h"
#include "ChuteBag.h"
#include "DayTime.h"
#include "Flat.h"
#include "GameClock.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanPhone.h"
#include "Herds.h"
#include "ImpoundYard.h"
#include "IslandMaterials.h"
#include "HasanWeapons.h"
#include "KebabStand.h"
#include "Laedeli.h"
#include "PetrolStation.h"
#include "Police.h"
#include "Rides.h"
#include "StreetThings.h"
#include "StreetRace.h"
#include "StyleShop.h"
#include "Traffic.h"
#include "Trains.h"
#include "StreetPeople.h"
#include "WalkingLines.h"
#include "Villa.h"
#include "Water.h"
#include "Weather.h"

#include "Async/Async.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"

namespace
{
	constexpr int32 MaxJobs = 4;
	constexpr double UploadSeconds = 0.004;   // how long one frame may spend on new pieces

	FAutoConsoleCommandWithWorldAndArgs TravelCommand(
		TEXT("auto.Travel"),
		TEXT("Travel on the island map, for example: auto.Travel Luzern"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			for (TActorIterator<AIslandMap> It(World); It; ++It)
			{
				It->TravelTo(FString::Join(Args, TEXT(" ")));
			}
		}));

	/** "Zuerich" with or without its dots are the same place for the travel command. */
	FString Simplify(const FString& Name)
	{
		FString Result = Name.ToLower();
		Result.ReplaceInline(TEXT("\u00e4"), TEXT("a"));
		Result.ReplaceInline(TEXT("\u00f6"), TEXT("o"));
		Result.ReplaceInline(TEXT("\u00fc"), TEXT("u"));
		return Result;
	}
}

AIslandMap::AIslandMap()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AIslandMap::BeginPlay()
{
	Super::BeginPlay();

	const double StartTime = FPlatformTime::Seconds();
	if (!LoadData())
	{
		SetActorTickEnabled(false);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(INDEX_NONE, 20.f, FColor::Red, TEXT("The island map is missing: Art/Map/Island.bin"));
		}
		return;
	}

	BlocksPerSide = Data->TilesPerSide / FIslandData::BlockTiles;
	Blocks.SetNum(BlocksPerSide * BlocksPerSide);
	for (int32 Layer = 0; Layer < static_cast<int32>(EIslandLayer::Count); ++Layer)
	{
		Materials.Add(IslandMaterials::Get(static_cast<EIslandLayer>(Layer), this));
	}
	Overview = AutoMaterials::LoadTexture(TEXT("T_MapOverview.jpg"));
	AddSea();

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStreetThings* Streets = GetWorld()->SpawnActor<AStreetThings>(AStreetThings::StaticClass(), GetActorTransform(), Params);
	if (Streets)
	{
		Streets->Setup(this, Data, Materials[static_cast<int32>(EIslandLayer::Plain)], Materials[static_cast<int32>(EIslandLayer::Leaves)], IslandMaterials::GetGrass(this));
	}
	if (ATraffic* Traffic = GetWorld()->SpawnActor<ATraffic>(ATraffic::StaticClass(), GetActorTransform(), Params))
	{
		Traffic->Setup(this, Data);
	}
	if (AHerds* Herds = GetWorld()->SpawnActor<AHerds>(AHerds::StaticClass(), GetActorTransform(), Params))
	{
		Herds->Setup(this);
	}
	if (ATrains* Trains = GetWorld()->SpawnActor<ATrains>(ATrains::StaticClass(), GetActorTransform(), Params))
	{
		Trains->Setup(this);
	}
	if (ADayTime* Clock = GetWorld()->SpawnActor<ADayTime>(ADayTime::StaticClass(), FTransform::Identity, Params))
	{
		Clock->Setup(this, Streets);
		if (AWeather* Weather = GetWorld()->SpawnActor<AWeather>(AWeather::StaticClass(), FTransform::Identity, Params))
		{
			Weather->Setup(this, Clock);
		}
	}
	GameClock::SetFinder([](const UWorld* World)
	{
		const ADayTime* Clock = ADayTime::Find(World);
		return Clock ? Clock->GetHour() : -1.0;
	});
	GameClock::SetSetter([](UWorld* World, double Hour)
	{
		if (ADayTime* Clock = ADayTime::Find(World))
		{
			// Always forwards: whoever sleeps until seven wakes up on the next day
			const double Now = Clock->GetHoursSinceStart();
			const double Midnight = FMath::FloorToDouble(Now / 24.0) * 24.0;
			Clock->SetHoursSinceStart(Midnight + Hour + (Midnight + Hour < Now - 0.01 ? 24.0 : 0.0));
		}
	});
	PutPlots();
	ConnectSaving();
	ConnectPhone();
	ConnectWater();
	ConnectRides();
	UHasanWeaponsComponent::SetSurfaceFinder([Weak = TWeakObjectPtr<const AIslandMap>(this)](const FBulletHit& Hit, ESurfaceKind& OutKind)
	{
		const AIslandMap* Island = Weak.Get();
		if (!Island)
		{
			return false;
		}
		if (Cast<AStreetThings>(Hit.Actor))
		{
			OutKind = ESurfaceKind::Metal;   // lamps, signs, bins
			return true;
		}
		EIslandStuff Stuff = EIslandStuff::Stone;
		if (!Island->FindStuff(Hit.Target, Hit.Face, Stuff))
		{
			return false;
		}
		const FVector Place = Island->MapPosition(Hit.Point);
		if (Stuff == EIslandStuff::Soil && Hit.Normal.Z < 0.72)
		{
			Stuff = EIslandStuff::Stone;   // cliffs
		}
		switch (Stuff)
		{
		case EIslandStuff::Metal:
			OutKind = ESurfaceKind::Metal;
			break;
		case EIslandStuff::Wood:
			OutKind = ESurfaceKind::Wood;
			break;
		case EIslandStuff::Glass:
			OutKind = ESurfaceKind::Glass;
			break;
		case EIslandStuff::Soil:
			OutKind = Island->GetData().WaterHeight(Place.X, Place.Y) > Place.Z ? ESurfaceKind::Water : ESurfaceKind::Soil;
			break;
		default:
			OutKind = ESurfaceKind::Stone;
			break;
		}
		return true;
	});
	if (APolice* Police = APolice::Get(GetWorld()))
	{
		Police->SetCover([Weak = TWeakObjectPtr<const AIslandMap>(this)](const FVector& Place)
		{
			const AIslandMap* Island = Weak.Get();
			return Island && Island->IsUnderTree(Place);
		});
	}
	if (AStreetPeople* People = AStreetPeople::Get(GetWorld()))
	{
		People->AddSource([Weak = TWeakObjectPtr<const AIslandMap>(this)](const FVector& Near, double Radius, TArray<FWalkway>& OutWays)
		{
			if (const AIslandMap* Island = Weak.Get())
			{
				Island->FindWalkways(Near, Radius, OutWays);
			}
		});
	}
	UE_LOG(LogAuto, Log, TEXT("Island loaded in %.2f s: %d roads, %d buildings, %d trees, %d things along the streets"),
		FPlatformTime::Seconds() - StartTime, Data->Roads.Num(), Data->Buildings.Num(), Data->Trees.Num(), Data->Things.Num());
}

void AIslandMap::ShowNight(float Darkness, float LitWindows, float LitShops, float Sun)
{
	for (int32 Layer = 0; Layer < Materials.Num(); ++Layer)
	{
		if (UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Materials[Layer]))
		{
			IslandMaterials::ShowNight(*Material, static_cast<EIslandLayer>(Layer), Darkness, LitWindows, LitShops, Sun);
		}
	}
}

void AIslandMap::ShowWet(float Wetness)
{
	for (const EIslandLayer Layer : { EIslandLayer::Ground, EIslandLayer::Asphalt, EIslandLayer::Pavement, EIslandLayer::Marks })
	{
		if (UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Materials[static_cast<int32>(Layer)]))
		{
			Material->SetScalarParameterValue(TEXT("Wet"), Wetness);
		}
	}
}

bool AIslandMap::LoadData()
{
	const FString Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("Art"), TEXT("Map"), TEXT("Island.bin"));
	TArray<uint8> File;
	if (!FFileHelper::LoadFileToArray(File, *Path))
	{
		UE_LOG(LogAuto, Warning, TEXT("Map not found: %s"), *Path);
		return false;
	}

	// "ISLE", version, size in memory, size in the file
	constexpr int32 HeaderSize = 16;
	int32 Header[3] = { 0, 0, 0 };
	if (File.Num() < HeaderSize || FMemory::Memcmp(File.GetData(), "ISLE", 4) != 0)
	{
		UE_LOG(LogAuto, Warning, TEXT("Not a map file: %s"), *Path);
		return false;
	}
	FMemory::Memcpy(Header, File.GetData() + 4, sizeof(Header));
	if (Header[0] != 5 || Header[1] <= 0 || Header[1] > 512 * 1024 * 1024 || Header[2] != File.Num() - HeaderSize)
	{
		UE_LOG(LogAuto, Warning, TEXT("The map file is damaged or has another version: %s"), *Path);
		return false;
	}

	TArray<uint8> Bytes;
	Bytes.SetNumUninitialized(Header[1]);
	if (!FCompression::UncompressMemory(NAME_Zlib, Bytes.GetData(), Header[1], File.GetData() + HeaderSize, Header[2]))
	{
		UE_LOG(LogAuto, Warning, TEXT("The map file could not be unpacked: %s"), *Path);
		return false;
	}

	const TSharedPtr<FIslandData> NewData = MakeShared<FIslandData>();
	if (!NewData->Parse(Bytes.GetData(), Bytes.Num()))
	{
		UE_LOG(LogAuto, Warning, TEXT("The map file could not be read: %s"), *Path);
		return false;
	}
	Data = NewData;
	return true;
}

void AIslandMap::AddSea()
{
	constexpr double Far = 2500000.0;
	const double Z = (Data->SeaLevel - Data->Start.Z) * 100.0;
	const TArray<FVector> Vertices = { FVector(-Far, -Far, Z), FVector(Far, -Far, Z), FVector(Far, Far, Z), FVector(-Far, Far, Z) };
	const TArray<int32> Triangles = { 0, 2, 1, 0, 3, 2 };
	const TArray<FVector> Normals = { FVector::UpVector, FVector::UpVector, FVector::UpVector, FVector::UpVector };
	const TArray<FVector2D> UVs = { FVector2D(0, 0), FVector2D(1, 0), FVector2D(1, 1), FVector2D(0, 1) };

	UProceduralMeshComponent* Sea = MakeMeshComponent(false);
	Sea->CreateMeshSection(0, Vertices, Triangles, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
	Sea->SetMaterial(0, Materials[static_cast<int32>(EIslandLayer::Water)]);
}

void AIslandMap::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	APawn* Player = Controller ? Controller->GetPawn() : nullptr;
	const FVector Viewer = Player ? MapPosition(Player->GetActorLocation()) : Data->Start;

	UpdateBlocks(Viewer);
	FinishJobs();
	StartJobs(Viewer);

	if (Player && !Hold.IsSet() && !PlayerPlace.IsZero() && FVector::Dist2D(PlayerPlace, Viewer) > 40.0)
	{
		// Somebody has put him somewhere else, a mission for example
		double Height = 0.0;
		if (!FindSolidGround(Viewer, Height))
		{
			Hold = FTransform(Player->GetActorRotation(), Player->GetActorLocation() + FVector(0.0, 0.0, 3.0));
			HoldTime = 0.f;
		}
	}
	PlayerPlace = Player ? Viewer : FVector::ZeroVector;
	if (Player && Hold.IsSet())
	{
		HoldTime += DeltaSeconds;
		HoldPlayer(Player);
	}
	NextCheck -= DeltaSeconds;
	if (NextCheck <= 0.f)
	{
		NextCheck = 0.25f;
		UpdateCars();
		if (Player && !Hold.IsSet())
		{
			RescuePlayer(Player);
			FindPlaceName(Viewer);
		}
	}
}

// ---- Blocks ----

double AIslandMap::DistanceToBlock(int32 Index, const FVector& Viewer) const
{
	const double Size = Data->TileSize() * FIslandData::BlockTiles;
	const double X = (Index % BlocksPerSide) * Size - Data->Border;
	const double Y = (Index / BlocksPerSide) * Size - Data->Border;
	const double Dx = FMath::Max3(X - Viewer.X, Viewer.X - X - Size, 0.0);
	const double Dy = FMath::Max3(Y - Viewer.Y, Viewer.Y - Y - Size, 0.0);
	return FMath::Sqrt(Dx * Dx + Dy * Dy);
}

void AIslandMap::UpdateBlocks(const FVector& Viewer)
{
	constexpr uint32 AllTiles = (1u << TilesInBlock) - 1;
	for (int32 Index = 0; Index < Blocks.Num(); ++Index)
	{
		FBlock& Block = Blocks[Index];
		const double Distance = DistanceToBlock(Index, Viewer);
		if (Distance < DetailDistance)
		{
			Block.bWantNear = true;
		}
		else if (Block.bWantNear && Distance > ForgetDistance)
		{
			Block.bWantNear = false;
			ForgetDetails(Block);
		}

		// Swap the simple version for the detailed one only when all of it is there
		if (Block.bWantNear && !Block.bShowsNear && Block.TilesReady == AllTiles)
		{
			Block.bShowsNear = true;
			for (int32 Tile = 0; Tile < TilesInBlock; ++Tile)
			{
				for (const TWeakObjectPtr<UProceduralMeshComponent>& Part : { Block.Near[Tile], Block.Marks[Tile] })
				{
					if (Part.IsValid())
					{
						Part->SetVisibility(true);
					}
				}
			}
			if (Block.Far.IsValid())
			{
				Block.Far->SetVisibility(false);
			}
		}
	}
}

void AIslandMap::ForgetDetails(FBlock& Block)
{
	for (int32 Tile = 0; Tile < TilesInBlock; ++Tile)
	{
		if (Block.Near[Tile].IsValid())
		{
			Block.Near[Tile]->ClearAllMeshSections(); // the memory is free at once, not only at the next clean-up
			Block.Near[Tile]->DestroyComponent();
		}
		if (Block.Marks[Tile].IsValid())
		{
			Block.Marks[Tile]->ClearAllMeshSections();
			Block.Marks[Tile]->DestroyComponent();
		}
		if (Block.Solid[Tile].IsValid())
		{
			Block.Solid[Tile]->ClearAllMeshSections();
			Block.Solid[Tile]->DestroyComponent();
		}
		Block.Near[Tile].Reset();
		Block.Marks[Tile].Reset();
		Block.Solid[Tile].Reset();
		Block.Stuff[Tile].Empty();
	}
	Block.TilesAsked = 0;
	Block.TilesReady = 0;
	Block.bShowsNear = false;
	if (Block.Far.IsValid())
	{
		Block.Far->SetVisibility(true);
	}
}

void AIslandMap::StartJobs(const FVector& Viewer)
{
	while (Jobs.Num() < MaxJobs)
	{
		// The most urgent piece: details close by first, then the simple version of everything else
		double Best = TNumericLimits<double>::Max();
		int32 BestBlock = INDEX_NONE;
		int32 BestTile = INDEX_NONE;
		for (int32 Index = 0; Index < Blocks.Num(); ++Index)
		{
			const FBlock& Block = Blocks[Index];
			const int32 BlockX = Index % BlocksPerSide;
			const int32 BlockY = Index / BlocksPerSide;
			if (Block.bWantNear)
			{
				for (int32 Tile = 0; Tile < TilesInBlock; ++Tile)
				{
					if (Block.TilesAsked & (1u << Tile))
					{
						continue;
					}
					const double X = Data->CellX((BlockX * FIslandData::BlockTiles + Tile % FIslandData::BlockTiles) * FIslandData::TileCells) + Data->TileSize() / 2;
					const double Y = Data->CellX((BlockY * FIslandData::BlockTiles + Tile / FIslandData::BlockTiles) * FIslandData::TileCells) + Data->TileSize() / 2;
					const double Distance = FVector2D(X - Viewer.X, Y - Viewer.Y).Size();
					if (Distance < Best)
					{
						Best = Distance;
						BestBlock = Index;
						BestTile = Tile;
					}
				}
			}
			if (!Block.bFarAsked)
			{
				const double Distance = 1000.0 + DistanceToBlock(Index, Viewer);
				if (Distance < Best)
				{
					Best = Distance;
					BestBlock = Index;
					BestTile = INDEX_NONE;
				}
			}
		}
		if (BestBlock == INDEX_NONE)
		{
			return;
		}

		FBlock& Block = Blocks[BestBlock];
		const int32 BlockX = BestBlock % BlocksPerSide;
		const int32 BlockY = BestBlock / BlocksPerSide;
		if (BestTile == INDEX_NONE)
		{
			Block.bFarAsked = true;
		}
		else
		{
			Block.TilesAsked |= 1u << BestTile;
		}

		FJob& Job = Jobs.AddDefaulted_GetRef();
		Job.Block = BestBlock;
		Job.Tile = BestTile;
		// The thread keeps its own reference to the data, so it does not matter if the game ends meanwhile
		Job.Result = Async(EAsyncExecution::ThreadPool, [Source = Data, BlockX, BlockY, BestTile]() -> TSharedPtr<FBuilt>
		{
			const TSharedPtr<FBuilt> Built = MakeShared<FBuilt>();
			if (BestTile == INDEX_NONE)
			{
				IslandMesher::BuildBlock(*Source, BlockX, BlockY, Built->Visible);
			}
			else
			{
				IslandMesher::BuildTile(*Source,
					BlockX * FIslandData::BlockTiles + BestTile % FIslandData::BlockTiles,
					BlockY * FIslandData::BlockTiles + BestTile / FIslandData::BlockTiles, Built->Visible);
				IslandMesher::MergeSolid(Built->Visible, Built->Solid, Built->Stuff);
			}
			return Built;
		});
	}
}

void AIslandMap::FinishJobs()
{
	const double Start = FPlatformTime::Seconds();
	for (int32 Index = 0; Index < Jobs.Num() && FPlatformTime::Seconds() - Start < UploadSeconds;)
	{
		if (!Jobs[Index].Result.IsReady())
		{
			++Index;
			continue;
		}
		const int32 BlockIndex = Jobs[Index].Block;
		const int32 Tile = Jobs[Index].Tile;
		const TSharedPtr<FBuilt> Built = Jobs[Index].Result.Get();
		Jobs.RemoveAt(Index);

		FBlock& Block = Blocks[BlockIndex];
		if (Tile == INDEX_NONE)
		{
			UProceduralMeshComponent* Far = MakeMeshComponent(false);
			Far->SetVisibility(!Block.bShowsNear);
			Fill(Far, Built->Visible);
			Block.Far = Far;
			continue;
		}
		const uint32 Bit = 1u << Tile;
		if (!(Block.TilesAsked & Bit) || (Block.TilesReady & Bit))
		{
			continue; // the player has already left again
		}

		FIslandMeshSet Paint;
		Paint[EIslandLayer::Marks] = MoveTemp(Built->Visible[EIslandLayer::Marks]);
		Paint[EIslandLayer::Water] = MoveTemp(Built->Visible[EIslandLayer::Water]);   // its shadow would make the bed of the lake black
		UProceduralMeshComponent* Near = MakeMeshComponent(true);
		Near->SetVisibility(Block.bShowsNear);
		Fill(Near, Built->Visible);
		Block.Near[Tile] = Near;

		if (Paint[EIslandLayer::Marks].Triangles.Num() + Paint[EIslandLayer::Water].Triangles.Num() > 0)
		{
			UProceduralMeshComponent* Marks = MakeMeshComponent(false);
			Marks->SetVisibility(Block.bShowsNear);
			Fill(Marks, Paint);
			Block.Marks[Tile] = Marks;
		}

		if (Built->Solid.Triangles.Num() > 0)
		{
			// Invisible, only for touching. One piece, so that Unreal prepares it just once, in the background
			UProceduralMeshComponent* Solid = MakeMeshComponent(false);
			Solid->SetVisibility(false);
			Solid->bUseAsyncCooking = true;
			Solid->SetCollisionProfileName(TEXT("BlockAll"));
			Solid->CreateMeshSection(0, Built->Solid.Vertices, Built->Solid.Triangles, TArray<FVector>(), TArray<FVector2D>(),
				TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ true);
			Block.Solid[Tile] = Solid;
			Block.Stuff[Tile] = MoveTemp(Built->Stuff);
		}
		Block.TilesReady |= Bit;
	}
}

UProceduralMeshComponent* AIslandMap::MakeMeshComponent(bool bShadow)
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

void AIslandMap::Fill(UProceduralMeshComponent* Target, const FIslandMeshSet& Meshes)
{
	int32 Section = 0;
	for (int32 Layer = 0; Layer < static_cast<int32>(EIslandLayer::Count); ++Layer)
	{
		const FIslandMesh& Part = Meshes.Layers[Layer];
		if (Part.Triangles.Num() == 0)
		{
			continue;
		}
		Target->CreateMeshSection(Section, Part.Vertices, Part.Triangles, Part.Normals, Part.UVs, Part.Colors, TArray<FProcMeshTangent>(), false);
		Target->SetMaterial(Section, Materials[Layer]);
		++Section;
	}
}

// ---- The player ----

void AIslandMap::FindWalkways(const FVector& Near, double Radius, TArray<FWalkway>& OutWays) const
{
	TArray<TArray<FVector>> Lines;
	WalkingLines::Find(*Data, MapPosition(Near), Radius / 100.0, Lines);
	for (const TArray<FVector>& Line : Lines)
	{
		FWalkway& Way = OutWays.AddDefaulted_GetRef();
		Way.HalfWidth = WalkingLines::HalfWidth * 100.f;
		Way.Points.Reserve(Line.Num());
		for (const FVector& Point : Line)
		{
			Way.Points.Add(GetActorTransform().TransformPosition(IslandMesher::ToUnreal(*Data, Point)));
		}
	}
}

FVector AIslandMap::MapPosition(const FVector& World) const
{
	return IslandMesher::ToMap(*Data, GetActorTransform().InverseTransformPosition(World));
}

FVector AIslandMap::WorldPosition(const FVector& Map) const
{
	return GetActorTransform().TransformPosition(IslandMesher::ToUnreal(*Data, Map));
}

bool AIslandMap::FindStuff(const USceneComponent* Part, int32 Face, EIslandStuff& OutStuff) const
{
	if (!Part || Part->GetOwner() != this)
	{
		return false;
	}
	for (const FBlock& Block : Blocks)
	{
		for (int32 Tile = 0; Tile < TilesInBlock && Block.TilesReady != 0; ++Tile)
		{
			if (Block.Solid[Tile].Get() == Part)
			{
				OutStuff = Block.Stuff[Tile].IsValidIndex(Face) ? Block.Stuff[Tile][Face] : EIslandStuff::Stone;
				return true;
			}
		}
	}
	return false;
}

bool AIslandMap::IsUnderTree(const FVector& World) const
{
	const FVector Place = MapPosition(World);
	constexpr double Widest = 8.0;
	for (int32 TileY = Data->TileOf(Place.Y - Widest); TileY <= Data->TileOf(Place.Y + Widest); ++TileY)
	{
		for (int32 TileX = Data->TileOf(Place.X - Widest); TileX <= Data->TileOf(Place.X + Widest); ++TileX)
		{
			for (const int32 Index : Data->Tile(TileX, TileY).Trees)
			{
				const FIslandTree& Tree = Data->Trees[Index];
				const double Reach = Tree.Height * (Tree.IsLeafy() ? 0.28 : 0.18);
				if (FMath::Square(Tree.X - Place.X) + FMath::Square(Tree.Y - Place.Y) < Reach * Reach && Place.Z < Data->GroundHeight(Tree.X, Tree.Y) + Tree.Height * 0.6)
				{
					return true;
				}
			}
		}
	}
	return false;
}

bool AIslandMap::FindSolidGround(const FVector& MapPlace, double& OutHeight) const
{
	const int32 TileX = Data->TileOf(MapPlace.X);
	const int32 TileY = Data->TileOf(MapPlace.Y);
	const FBlock& Block = Blocks[(TileY / FIslandData::BlockTiles) * BlocksPerSide + TileX / FIslandData::BlockTiles];
	const int32 Tile = (TileY % FIslandData::BlockTiles) * FIslandData::BlockTiles + TileX % FIslandData::BlockTiles;
	UProceduralMeshComponent* Solid = Block.Solid[Tile].Get();
	if (!Solid)
	{
		return false;
	}
	FHitResult Hit;
	const FVector Top = WorldPosition(MapPlace + FVector(0, 0, 3.0));
	const FVector Bottom = WorldPosition(MapPlace - FVector(0, 0, 10.0));
	if (!Solid->LineTraceComponent(Hit, Top, Bottom, FCollisionQueryParams(SCENE_QUERY_STAT(IslandGround), /*bTraceComplex*/ true)))
	{
		return false;
	}
	OutHeight = MapPosition(Hit.ImpactPoint).Z;
	return true;
}

bool AIslandMap::TravelTo(const FString& PlaceName)
{
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	APawn* Player = Controller ? Controller->GetPawn() : nullptr;
	const FString Wanted = Simplify(PlaceName);
	if (!Data || !Player || Wanted.IsEmpty())
	{
		return false;
	}
	for (const FIslandPlace& Place : Data->Places)
	{
		if (Simplify(Place.Name).Contains(Wanted))
		{
			return PutOnRoad(Player, Place.X, Place.Y);
		}
	}
	UE_LOG(LogAuto, Warning, TEXT("No place called \"%s\" on the map"), *PlaceName);
	return false;
}

void AIslandMap::PutPlots()
{
	// X and Y in map metres, and the way to the road
	const auto Find = [this](double X, double Y, double WayX, double WayY)
	{
		const FVector Middle(X, Y, Data->GroundHeight(X, Y));
		const FVector Way = WorldPosition(Middle + FVector(WayX, WayY, 0.0)) - WorldPosition(Middle);
		return FTransform(FRotator(0.0, Way.Rotation().Yaw, 0.0), WorldPosition(Middle));
	};
	const FTransform Yard = Find(1459.15, 5621.6, 0.08, 0.997);   // Bernstrasse, Schlieren
	AImpoundYard::Put(GetWorld(), Yard.GetLocation(), static_cast<float>(Yard.Rotator().Yaw));
	const FTransform Wash = Find(587.7, 5666.65, 0.86, 0.51);     // Fahrweidstrasse, Dietikon
	ACarWash::Put(GetWorld(), Wash.GetLocation(), static_cast<float>(Wash.Rotator().Yaw));

	// A cash machine beside every shop, with its front in line with the front of the house
	const auto PutCashMachine = [this](const FTransform& Shop)
	{
		ACashMachine::Put(GetWorld(), Shop.TransformPosition(FVector(300.0, 520.0, 0.0)), static_cast<float>(Shop.Rotator().Yaw));
	};
	for (const FTransform& Shop : {
		Find(1111.64, 5549.8, 0.813, -0.582),     // Chlosterstrasse, Schlieren
		Find(457.46, 5433.95, -0.633, -0.774),    // Schöneggstrasse, Dietikon
		Find(1792.8, 3130.88, -0.792, 0.611),     // Zürichstrasse, Mettmenstetten
		Find(1559.34, 2421.44, -0.219, -0.976),   // Luzernerstrasse, Knonau
		Find(4041.69, 939.82, 0.722, -0.692) })   // Verbindigsstrass, Andermatt
	{
		ALaedeli::Put(GetWorld(), Shop.GetLocation(), static_cast<float>(Shop.Rotator().Yaw));
		PutCashMachine(Shop);
	}
	const FTransform Clothes = Find(3464.21, 4670.68, -0.666, -0.746);   // Loewenstrasse, Zuerich
	AStyleShop::Put(GetWorld(), Clothes.GetLocation(), static_cast<float>(Clothes.Rotator().Yaw), EStyleShop::Clothes);
	const FTransform Barber = Find(372.63, 5593.11, -0.736, 0.677);      // Weiningerstrasse, Dietikon
	AStyleShop::Put(GetWorld(), Barber.GetLocation(), static_cast<float>(Barber.Rotator().Yaw), EStyleShop::Barber);
	PutCashMachine(Clothes);
	PutCashMachine(Barber);

	// ... and at walls in the middle of the towns, found by Tools/Map/cashmachines.py: where it stands on the pavement, and where it looks
	constexpr double Walls[][5] = {
		{ 1444.42, 5377.85, 13.41, 0.997, 0.074 },   // Schlieren
		{ 2303.27, 5021.85, 19.29, -0.408, -0.913 },   // Altstetten
		{ 2988.02, 4803.17, 21.82, -0.542, -0.841 },   // Hardbruecke
		{ 3263.69, 4729.00, 22.83, -0.573, -0.820 },   // Langstrasse
		{ 3571.89, 4587.90, 24.99, 1.000, 0.011 },   // Zuerich HB
		{ 3500.36, 4502.72, 25.21, 0.836, -0.549 },   // Paradeplatz
		{ 3950.14, 3994.79, 26.50, 0.892, 0.453 },   // Seefeld
		{ 3739.55, 5589.74, 51.66, -0.321, -0.947 },   // Oerlikon
		{ 1222.91, 1760.72, 38.45, -0.114, -0.993 },   // Luzern
		{ 384.28, 1013.25, 58.00, 0.949, 0.314 },   // Kriens
		{ 5565.20, 4902.94, 35.55, 0.865, -0.501 },   // Winterthur HB
		{ 5853.11, 4828.87, 37.09, 0.992, -0.128 },   // Winterthur Altstadt
	};
	for (const double (&At)[5] : Walls)
	{
		const FVector Ground = WorldPosition(FVector(At[0], At[1], At[2]));
		const FVector Way = WorldPosition(FVector(At[0] + At[3], At[1] + At[4], At[2])) - Ground;
		ACashMachine::Put(GetWorld(), Ground, static_cast<float>(Way.Rotation().Yaw));
	}

	// Houses in quiet streets, where somebody sleeps. The house is a bit nearer to the road than the middle of its plot
	for (const FTransform& House : {
		Find(4409.71, 3625.43, 0.340, -0.940),    // Ruetistrasse, Zollikon
		Find(4660.81, 2518.24, 0.929, 0.370),     // Untere Heslibachstrasse, Kuesnacht
		Find(4540.37, 4934.46, -0.169, 0.986),    // Zuerichbergstrasse, Zuerich
		Find(749.68, 2678.22, 0.261, 0.965),      // Langmattstrasse, Maschwanden
		Find(1724.68, 3081.15, 0.912, -0.411),    // Zuerichstrasse, Mettmenstetten
		Find(1845.23, 2659.63, -0.559, 0.829) })  // Zuerichstrasse, Knonau
	{
		AVilla::Put(GetWorld(), House.TransformPosition(FVector(60.0, 0.0, 0.0)), static_cast<float>(House.Rotator().Yaw));
	}

	// Kebab stands. The lane goes around behind the hut, so that one stands nearer to the road than the middle of its plot
	// The names are in saved games: never change them
	const auto PutKebab = [this](const FTransform& Plot, const TCHAR* Name)
	{
		AKebabStand::Put(GetWorld(), Plot.TransformPosition(FVector(80.0, 0.0, 0.0)), static_cast<float>(Plot.Rotator().Yaw), Name);
	};
	PutKebab(Find(1455.47, 5448.5, -0.98, -0.2), TEXT("D\u00fcr\u00fcm Drive Schlieren"));      // Engstringerstrasse
	PutKebab(Find(2445.48, 4800.16, -0.41, -0.91), TEXT("D\u00fcr\u00fcm Drive Altstetten"));   // Rautistrasse
	PutKebab(Find(5868.47, 4744.37, 0.82, 0.58), TEXT("D\u00fcr\u00fcm Drive Winterthur"));     // Zeughausstrasse

	// Petrol stations. The shop is behind the pumps, so that their roof stands nearer to the road than the middle of the plot
	for (const FTransform& Station : {
		Find(1131.81, 5585.59, 0.85, -0.52),      // Chlosterstrasse, Schlieren
		Find(1475.52, 3479.38, -0.43, -0.9),      // Birmensdorferstrasse, on the way to Mettmenstetten
		Find(1296.49, 2204.13, -0.14, 0.99),      // Luzernerstrasse, between Knonau and Luzern
		Find(2624.52, 5205.76, 0.85, -0.52) })    // Pfingstweidstrasse, Zuerich
	{
		APetrolStation::Put(GetWorld(), Station.TransformPosition(FVector(370.0, 0.0, 0.0)), static_cast<float>(Station.Rotator().Yaw));
	}
	for (const FTransform& Bank : {
		Find(3593.08, 4410.63, -0.66, 0.75),      // Bahnhofstrasse, Zuerich
		Find(5940.77, 4782.0, 0.61, 0.79) })      // Toesstalstrasse, Winterthur
	{
		ABank::Put(GetWorld(), Bank.GetLocation(), static_cast<float>(Bank.Rotator().Yaw));
	}

	// Flats to buy, behind front doors that are in the picture of the house already. Doors and parking spaces found by Tools/Map/homes.py.
	// The names are in saved games: never change them
	struct FHome
	{
		const TCHAR* Name;
		double Door[3];     // map metres
		double Out[2];      // the way out of the house
		double Bay[4];      // the parking space, and its angle on the map
		int32 Level, Francs;
	};
	const FHome Homes[] = {
		{ TEXT("Flat in Schlieren"), { 1391.23, 5271.17, 15.79 }, { 0.008, -1.000 }, { 1401.52, 5264.77, 16.16, 0.148 }, 0, 3800 },
		{ TEXT("Flat in Altstetten"), { 2239.16, 4946.06, 23.21 }, { -0.388, -0.922 }, { 2232.10, 4941.33, 23.46, -0.391 }, 1, 9000 },
		{ TEXT("Flat in Winterthur"), { 5820.00, 4895.09, 39.19 }, { -0.981, -0.196 }, { 5809.44, 4903.09, 38.72, 0.198 }, 1, 12000 },
		{ TEXT("Flat in Luzern"), { 1257.71, 1939.33, 60.56 }, { 0.992, -0.125 }, { 1264.85, 1938.11, 60.83, -1.776 }, 1, 14000 },
		{ TEXT("Flat in the Seefeld"), { 3924.09, 4066.34, 24.61 }, { 0.528, -0.849 }, { 3917.88, 4055.31, 24.87, 2.112 }, 2, 28000 },
		{ TEXT("Lake view in K\u00fcsnacht"), { 4695.27, 2465.12, 25.81 }, { 0.860, 0.510 }, { 4702.41, 2466.90, 25.98, 2.119 }, 2, 65000 },
	};
	for (const FHome& Home : Homes)
	{
		const FVector Door = WorldPosition(FVector(Home.Door[0], Home.Door[1], Home.Door[2]));
		const FVector Way = WorldPosition(FVector(Home.Door[0] + Home.Out[0], Home.Door[1] + Home.Out[1], Home.Door[2])) - Door;
		AFlat::Put(GetWorld(), Home.Name, Door, static_cast<float>(Way.Rotation().Yaw), WorldPosition(FVector(Home.Bay[0], Home.Bay[1], Home.Bay[2])),
			static_cast<float>(GetActorRotation().Yaw - FMath::RadiansToDegrees(Home.Bay[3])), Home.Level, Home.Francs, /*bPainted*/ true);
	}

	// A street race: once around the hill of Oberengstringen, not far from Garage Buenzli. All points are on the road; the name is in saved games
	const FVector Line = WorldPosition(FVector(1951.72, 5647.77, 26.53));    // Zuercherstrasse, in the lane towards Zuerich
	const FVector Along = (WorldPosition(FVector(1951.72 + 0.905, 5647.77 - 0.426, 26.53)) - Line).GetSafeNormal2D();
	const FTransform Grid(FRotator(0.0, Along.Rotation().Yaw, 0.0), Line);
	AStreetRace::Put(GetWorld(), TEXT("Around the Weinberg"), Grid.TransformPosition(FVector(100.0, 390.0, 10.0)), static_cast<float>(Grid.Rotator().Yaw - 90.0), Grid,
		{ WorldPosition(FVector(2172.9, 5791.9, 55.6)), WorldPosition(FVector(2257.8, 6020.9, 82.4)), WorldPosition(FVector(1774.3, 5947.5, 57.9)), Line }, 1);

	// Parachutes, a few steps beside a road that a car can drive up, where the hill falls away: the place, and the way down
	constexpr double Edges[][5] = {
		{ 6058.9, 2515.4, 154.60, 0.95, 0.32 },      // Wuerzbrunnenstrasse, above Erlenbach: 180 m down
		{ 2328.6, 919.7, 186.20, -0.90, -0.43 }      // Breitenstrasse, above Horw: 180 m down
	};
	for (const double (&Edge)[5] : Edges)
	{
		const FVector Ground = WorldPosition(FVector(Edge[0], Edge[1], Edge[2]));
		const FVector Down = WorldPosition(FVector(Edge[0] + Edge[3], Edge[1] + Edge[4], Edge[2])) - Ground;
		AChuteBag::Put(GetWorld(), Ground, static_cast<float>(Down.Rotation().Yaw));
	}
}

bool AIslandMap::PutOnRoad(APawn* Player, double MapX, double MapY)
{
	FVector Point;
	float Yaw = 0.f;
	if (!Data->NearestRoad(MapX, MapY, Point, Yaw))
	{
		return false;
	}
	// Map angles turn the other way round than Unreal's
	const FRotator Turn(0.0, GetActorRotation().Yaw - FMath::RadiansToDegrees(Yaw), 0.0);
	Hold = FTransform(Turn, WorldPosition(Point + FVector(0, 0, 1.2)));
	HoldTime = 0.f;
	HoldPlayer(Player);
	return true;
}

bool AIslandMap::Arrive(APawn& Who, const FVector& Place, float Yaw)
{
	if (!Data)
	{
		return false;
	}
	Hold = FTransform(FRotator(0.0, Yaw, 0.0), Place + FVector(0.0, 0.0, 3.0));
	HoldTime = 0.f;
	HoldPlayer(&Who);
	return true;
}

void AIslandMap::ConnectSaving()
{
	AutoSaves::SetArrival([Weak = TWeakObjectPtr<AIslandMap>(this)](AHasanCharacter& Hasan, const FVector& Place, float Yaw)
	{
		AIslandMap* Island = Weak.Get();
		return Island && Island->GetWorld() == Hasan.GetWorld() && Island->Arrive(Hasan, Place, Yaw);
	});

	const auto FindMap = [](const AIslandMap& Island) -> FHudMap*
	{
		const APlayerController* Controller = Island.GetWorld()->GetFirstPlayerController();
		AAutoHud* Hud = Controller ? Controller->GetHUD<AAutoHud>() : nullptr;
		return Hud ? &Hud->GetMap() : nullptr;
	};
	const auto Write = [Weak = TWeakObjectPtr<AIslandMap>(this), FindMap](UAutoSaveGame& Game)
	{
		const AIslandMap* Island = Weak.Get();
		if (!Island)
		{
			return;
		}
		if (const ADayTime* Clock = ADayTime::Find(Island->GetWorld()))
		{
			Game.Numbers.Add(TEXT("Island.Hours"), Clock->GetHoursSinceStart());
		}
		if (const AWeather* Weather = AWeather::Find(Island->GetWorld()))
		{
			Game.Numbers.Add(TEXT("Island.Wetness"), Weather->GetWetness());
		}
		FVector Goal;
		if (const FHudMap* HudMap = FindMap(*Island); HudMap && HudMap->GetWaypoint(Goal))
		{
			Game.Numbers.Add(TEXT("Island.GoalX"), Goal.X);
			Game.Numbers.Add(TEXT("Island.GoalY"), Goal.Y);
			Game.Numbers.Add(TEXT("Island.GoalZ"), Goal.Z);
		}
	};
	const auto Read = [Weak = TWeakObjectPtr<AIslandMap>(this), FindMap](const UAutoSaveGame& Game)
	{
		const AIslandMap* Island = Weak.Get();
		const double* Hours = Game.Numbers.Find(TEXT("Island.Hours"));
		if (!Island || !Hours)
		{
			return;
		}
		if (ADayTime* Clock = ADayTime::Find(Island->GetWorld()))
		{
			Clock->SetHoursSinceStart(*Hours);
		}
		if (AWeather* Weather = AWeather::Find(Island->GetWorld()))
		{
			Weather->Restore(static_cast<float>(Game.Numbers.FindRef(TEXT("Island.Wetness"))));
		}
		FHudMap* HudMap = FindMap(*Island);
		const double* GoalX = Game.Numbers.Find(TEXT("Island.GoalX"));
		if (HudMap && GoalX)
		{
			HudMap->SetWaypoint(FVector(*GoalX, Game.Numbers.FindRef(TEXT("Island.GoalY")), Game.Numbers.FindRef(TEXT("Island.GoalZ"))));
		}
	};
	AutoSaves::AddPart(TEXT("Island"), Write, Read);
}

void AIslandMap::ConnectWater()
{
	Water::SetFinder([Weak = TWeakObjectPtr<const AIslandMap>(this)](const UWorld* World, const FVector& Place, double& OutSurface)
	{
		const AIslandMap* Island = Weak.Get();
		if (!Island || Island->GetWorld() != World || !Island->Data)
		{
			return false;
		}
		const FVector Spot = Island->MapPosition(Place);
		const float Level = Island->Data->WaterHeight(Spot.X, Spot.Y);
		// Cellars and the rooms of the flats are below the ground
		if (Level <= FIslandData::NoWater || Spot.Z < Island->Data->GroundHeight(Spot.X, Spot.Y) - 1.5)
		{
			return false;
		}
		OutSurface = Island->WorldPosition(FVector(Spot.X, Spot.Y, Level)).Z;
		return true;
	});
}

void AIslandMap::ConnectRides()
{
	ARides::SetGoalFinder([Weak = TWeakObjectPtr<const AIslandMap>(this)](const UWorld* World, const FVector& Here, TArray<FRideGoal>& OutGoals)
	{
		constexpr int32 MostTowns = 6, NearTowns = 3;
		constexpr double Walkable = 350.0;    // metres
		static const TCHAR* const Big[] = { TEXT("Z\u00fcrich HB"), TEXT("Winterthur HB"), TEXT("Luzern"), TEXT("Flughafen Z\u00fcri") };
		const AIslandMap* Island = Weak.Get();
		if (!Island || Island->GetWorld() != World || !Island->Data)
		{
			return;
		}
		const APlayerController* Player = World->GetFirstPlayerController();
		AAutoHud* Hud = Player ? Player->GetHUD<AAutoHud>() : nullptr;
		FVector Own;
		if (Hud && Hud->GetMap().GetWaypoint(Own))
		{
			OutGoals.Add({ TEXT("Your point on the map"), Own });
		}
		const FVector Spot = Island->MapPosition(Here);
		TArray<const FIslandPlace*> Towns;
		for (const FIslandPlace& Place : Island->Data->Places)
		{
			if (FVector2D(Place.X - Spot.X, Place.Y - Spot.Y).Size() > Walkable)
			{
				Towns.Add(&Place);
			}
		}
		const auto Way = [&Spot](const FIslandPlace& Place) { return FVector2D(Place.X - Spot.X, Place.Y - Spot.Y).SizeSquared(); };
		const auto IsBig = [](const FIslandPlace& Place)
		{
			for (const TCHAR* Name : Big)
			{
				if (Place.Name == Name)
				{
					return true;
				}
			}
			return false;
		};
		Towns.Sort([&Way](const FIslandPlace& A, const FIslandPlace& B) { return Way(A) < Way(B); });
		int32 NumTowns = 0;
		for (int32 Index = 0; Index < Towns.Num() && NumTowns < MostTowns; ++Index)
		{
			const FIslandPlace& Town = *Towns[Index];
			FVector Road;
			float Yaw = 0.f;
			if ((Index < NearTowns || IsBig(Town)) && Island->Data->NearestRoad(Town.X, Town.Y, Road, Yaw))
			{
				OutGoals.Add({ Town.Name.Replace(TEXT("Goldk\u00fcste: "), TEXT("")), Island->WorldPosition(Road) });
				++NumTowns;
			}
		}
	});
}

void AIslandMap::ConnectPhone()
{
	UHasanPhoneComponent::SetMapDrawer([](AHUD& Hud, const FBox2D& Area, double MetersWide)
	{
		AAutoHud* Mine = Cast<AAutoHud>(&Hud);
		return Mine && Mine->DrawMapInto(Area, static_cast<float>(MetersWide));
	});
	UHasanPhoneComponent::SetPlaceFinder([Weak = TWeakObjectPtr<const AIslandMap>(this)](const UWorld* World, const FVector& Place)
	{
		const AIslandMap* Island = Weak.Get();
		return Island && Island->GetWorld() == World ? Island->TownAt(Island->MapPosition(Place)).Replace(TEXT(" HB"), TEXT("")) : FString();
	});
}

void AIslandMap::HoldPlayer(APawn* Player)
{
	// Stay in the air until there is ground to stand on
	Player->SetActorLocationAndRotation(Hold->GetLocation(), Hold->GetRotation(), false, nullptr, ETeleportType::ResetPhysics);
	if (UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(Player->GetRootComponent()); Body && Body->IsSimulatingPhysics())
	{
		Body->SetPhysicsLinearVelocity(FVector::ZeroVector);
		Body->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	}
	if (UPawnMovementComponent* Movement = Player->GetMovementComponent())
	{
		Movement->StopMovementImmediately();
	}

	double Height = 0.0;
	if (HoldTime > 0.1f && (AFlat::IsInside(GetWorld(), Hold->GetLocation()) || FindSolidGround(MapPosition(Hold->GetLocation()), Height) || HoldTime > 20.f))
	{
		Hold.Reset();
	}
}

void AIslandMap::RescuePlayer(APawn* Player)
{
	if (AFlat::IsInside(GetWorld(), Player->GetActorLocation()))
	{
		return;  // the rooms of the flats are below their doors
	}
	const FVector Place = MapPosition(Player->GetActorLocation());

	// The sea goes on for ever, the map does not
	constexpr double Shore = 60.0;
	const double Low = Shore - Data->Border, High = Data->CellX(Data->Size - 1) - Shore;
	const bool bOffMap = Place.Z < Data->SeaLevel + 30.0 && (Place.X < Low || Place.X > High || Place.Y < Low || Place.Y > High);
	const bool bUnderGround = Place.Z < Data->GroundHeight(Place.X, Place.Y) - 12.0;
	if ((bOffMap || bUnderGround) && (PutOnRoad(Player, Place.X, Place.Y) || PutOnRoad(Player, Data->Start.X, Data->Start.Y)) && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(/*Key*/ 4714, 4.f, FColor::Cyan,
			bOffMap ? TEXT("Baden verboten! Gemeinde Schlieren") : TEXT("Zur\u00fcck auf die Strasse"), true, FVector2D(1.8f, 1.8f));
	}
}

void AIslandMap::UpdateCars()
{
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		AHasanCar* Car = *It;
		const FVector Place = MapPosition(Car->GetActorLocation());
		const int32 BlockX = Data->TileOf(Place.X) / FIslandData::BlockTiles;
		const int32 BlockY = Data->TileOf(Place.Y) / FIslandData::BlockTiles;
		const bool bGround = Blocks[BlockY * BlocksPerSide + BlockX].bWantNear;
		const bool bSleeps = SleepingCars.Contains(Car);
		if (!bGround && !bSleeps && !Car->HasDriver() && Car->Chassis->IsSimulatingPhysics())
		{
			Car->Chassis->SetSimulatePhysics(false);
			Car->SetActorTickEnabled(false);
			SleepingCars.Add(Car);
		}
		else if (bGround && bSleeps)
		{
			double Height = 0.0;
			if (FindSolidGround(Place, Height))
			{
				Car->Chassis->SetSimulatePhysics(true);
				Car->SetActorTickEnabled(true);
				SleepingCars.Remove(Car);
			}
		}
	}
}

FString AIslandMap::TownAt(const FVector& MapPlace) const
{
	FString Name;
	// The closest place counts, big places reach further
	double Best = TNumericLimits<double>::Max();
	for (const FIslandPlace& Place : Data->Places)
	{
		const double Share = FVector2D(Place.X - MapPlace.X, Place.Y - MapPlace.Y).Size() / Place.Radius;
		if (Share < Best)
		{
			Best = Share;
			Name = Place.Name;
		}
	}
	return Name;
}

void AIslandMap::FindPlaceName(const FVector& MapPlace)
{
	CurrentPlace = TownAt(MapPlace);
	CurrentRoad = Data->RoadName(MapPlace.X, MapPlace.Y);
}
