// Grand Theft Automechatroniker

#include "TyreMarks.h"
#include "AutoMaterials.h"
#include "AutoModel.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
	constexpr int32 MarkBlocks = 12;
	constexpr int32 QuadsPerBlock = 100;
	/** A new piece every so many cm */
	constexpr double MarkStep = 14.0;
}

ATyreMarks::ATyreMarks()
{
	PrimaryActorTick.bCanEverTick = false;
	Lines = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Lines"));
	RootComponent = Lines;
	Lines->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Lines->SetCanEverAffectNavigation(false);
	Lines->SetCastShadow(false);
}

ATyreMarks* ATyreMarks::Get(UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ATyreMarks> It(World); It; ++It)
	{
		return *It;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<ATyreMarks>(ATyreMarks::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
}

void ATyreMarks::BeginPlay()
{
	Super::BeginPlay();

	// The soft puff, pulled long: black in the middle of the line, soft at its sides
	UMaterialInstanceDynamic* Rubber = nullptr;
	if (UMaterialInterface* Puff = AutoMaterials::SoftPuff())
	{
		Rubber = UMaterialInstanceDynamic::Create(Puff, this);
		Rubber->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.006f, 0.006f, 0.007f, 0.75f));
	}
	Blocks.SetNum(MarkBlocks);
	for (int32 Index = 0; Index < MarkBlocks; ++Index)
	{
		FBlock& Block = Blocks[Index];
		Block.Positions.Init(FVector::ZeroVector, QuadsPerBlock * 4);
		Block.Normals.Init(FVector(0.0, 0.0, 1.0), QuadsPerBlock * 4);
		Block.UVs.Init(FVector2D(0.0, 0.0), QuadsPerBlock * 4);
		TArray<int32> Triangles;
		for (int32 Quad = 0; Quad < QuadsPerBlock; ++Quad)
		{
			const int32 First = Quad * 4;
			Triangles.Append({ First, First + 2, First + 1, First, First + 3, First + 2 });
		}
		Lines->CreateMeshSection(Index, Block.Positions, Triangles, Block.Normals, Block.UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
		if (Rubber)
		{
			Lines->SetMaterial(Index, Rubber);
		}
		else
		{
			AutoModels::Paint(Lines, Index, FLinearColor(0.01f, 0.01f, 0.01f));
		}
	}
}

void ATyreMarks::Extend(FTyreTrack& Track, const FVector& Place, const FVector& Normal, const FVector& Across, float HalfWidth, float Strength)
{
	if (Strength <= 0.05f)
	{
		Track.bDrawing = false;
		return;
	}
	// A hair above the road, and every piece a hair higher than the one before: two lines that cross do not flicker
	const FVector Middle = Place + Normal * (0.9 + 0.0006 * NextQuad);
	const FVector Left = Middle - Across * HalfWidth;
	const FVector Right = Middle + Across * HalfWidth;
	const double Gone = ((Left + Right) * 0.5 - (Track.Left + Track.Right) * 0.5).Size();
	if (Track.bDrawing && Gone < MarkStep)
	{
		return;
	}
	if (Track.bDrawing && Gone < 400.0)
	{
		FBlock& Block = Blocks[NextQuad / QuadsPerBlock];
		const int32 First = (NextQuad % QuadsPerBlock) * 4;
		const FVector Corners[4] = { Track.Left, Track.Right, Right, Left };
		// Away from the middle of the picture it is fainter
		const double Before = 0.5 + 0.46 * (1.0 - Track.Strength);
		const double Now = 0.5 + 0.46 * (1.0 - FMath::Min(1.f, Strength));
		const FVector2D Places[4] = { FVector2D(Before, 0.0), FVector2D(Before, 1.0), FVector2D(Now, 1.0), FVector2D(Now, 0.0) };
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			Block.Positions[First + Corner] = Corners[Corner];
			Block.Normals[First + Corner] = Normal;
			Block.UVs[First + Corner] = Places[Corner];
		}
		Lines->UpdateMeshSection(NextQuad / QuadsPerBlock, Block.Positions, Block.Normals, Block.UVs, TArray<FColor>(), TArray<FProcMeshTangent>());
		NextQuad = (NextQuad + 1) % (MarkBlocks * QuadsPerBlock);
	}
	Track.Left = Left;
	Track.Right = Right;
	Track.Strength = FMath::Min(1.f, Strength);
	Track.bDrawing = true;
}
