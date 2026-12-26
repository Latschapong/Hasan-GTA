// Grand Theft Automechatroniker

#include "Crate.h"
#include "AutoMaterials.h"
#include "AutoModel.h"
#include "CrashEffects.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanWeapons.h"
#include "LoosePart.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
	const TCHAR* const PlankPicture = TEXT("T_Planks.jpg");
	constexpr int32 PlankRows = 8;
	/** One picture is so long (cm) */
	constexpr double PlankPictureLength = 184.0;
	/** Half of the crate (cm), and half a board's thickness */
	const FVector CrateHalf(50.0, 42.0, 49.0);
	constexpr double BoardHalfThick = 1.1;
	/** Three pistol bullets, or two of the rifle */
	constexpr float BoardHolds = 0.8f;
	/** So many boards of its sides may be gone before it gives way */
	constexpr int32 MostBoardsGone = 7;
	constexpr int32 LidSide = 4;
	constexpr int32 FrameSide = 5;
	const FLinearColor SplinterColor(0.42f, 0.27f, 0.13f);
}

ACrate::ACrate()
{
	PrimaryActorTick.bCanEverTick = true;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->InitBoxExtent(CrateHalf);
	Box->SetCollisionProfileName(TEXT("BlockAll"));
	// Cars go right through it, and it breaks: see Tick
	Box->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Box->SetGenerateOverlapEvents(false);
	Box->SetCanEverAffectNavigation(false);
	RootComponent = Box;
}

ACrate* ACrate::Put(UWorld* World, const FVector& Ground, float Yaw)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACrate* Crate = World->SpawnActor<ACrate>(ACrate::StaticClass(), Ground + FVector(0.0, 0.0, CrateHalf.Z), FRotator(0.0, Yaw, 0.0), Params);
	if (!Crate)
	{
		return nullptr;
	}
	const FVector& Half = CrateHalf;
	const double Thick = BoardHalfThick;
	const double Bottom = -Half.Z;
	for (int32 Level = 0; Level < 4; ++Level)
	{
		const double Up = Bottom + 12.0 + 24.0 * Level;
		for (const double Side : { -1.0, 1.0 })
		{
			Crate->AddBoard(FVector(0.0, Side * (Half.Y - 3.0 * Thick), Up), FVector(Half.X, Thick, 11.5), 0, Side < 0.0 ? 0 : 1);
			Crate->AddBoard(FVector(Side * (Half.X - Thick), 0.0, Up), FVector(Thick, Half.Y - 4.0 * Thick, 11.5), 1, Side < 0.0 ? 2 : 3);
		}
	}
	for (int32 Next = 0; Next < 4; ++Next)
	{
		Crate->AddBoard(FVector(0.0, (Next - 1.5) * Half.Y * 0.5, Half.Z - Thick), FVector(Half.X, Half.Y * 0.25 - 0.4, Thick), 0, LidSide);
	}
	// The frame: upright boards outside, on the two long sides
	for (const double Across : { -1.0, 1.0 })
	{
		for (const double Side : { -1.0, 1.0 })
		{
			Crate->AddBoard(FVector(Across * (Half.X - 7.0), Side * (Half.Y - Thick), -Thick), FVector(5.5, Thick, Half.Z - Thick), 2, FrameSide);
		}
	}
	return Crate;
}

void ACrate::AddBoard(const FVector& Middle, const FVector& Half, int32 LongAxis, int32 Side)
{
	FCrateBoard& Board = Boards.AddDefaulted_GetRef();
	Board.Middle = Middle;
	Board.Half = Half;
	Board.LongAxis = LongAxis;
	Board.Side = Side;
	Board.Row = FMath::RandRange(0, PlankRows - 1);
	Board.Shift = FMath::FRandRange(0.0, 0.99 - 2.0 * Half[LongAxis] / PlankPictureLength);

	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this);
	Mesh->SetupAttachment(RootComponent);
	Mesh->RegisterComponent();
	BuildPiece(Mesh, Board, -Half[LongAxis], Half[LongAxis], 0.0, 0.0);
	Board.Mesh = Mesh;
	Meshes.Add(Mesh);
}

void ACrate::BuildPiece(UProceduralMeshComponent* Target, const FCrateBoard& Board, double From, double To, double SlantFrom, double SlantTo) const
{
	const int32 Long = Board.LongAxis;
	int32 Wide = (Long + 1) % 3;
	if (Board.Half[(Long + 2) % 3] > Board.Half[Wide])
	{
		Wide = (Long + 2) % 3;
	}
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<int32> Triangles;
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		for (const double End : { -1.0, 1.0 })
		{
			FVector Normal = FVector::ZeroVector;
			FVector Across = FVector::ZeroVector;
			Normal[Axis] = End;
			Across[(Axis + 1) % 3] = 1.0;
			const FVector Upwards = FVector::CrossProduct(Normal, Across);
			const int32 First = Positions.Num();
			for (const FVector2D& Corner : { FVector2D(-1.0, -1.0), FVector2D(1.0, -1.0), FVector2D(1.0, 1.0), FVector2D(-1.0, 1.0) })
			{
				const FVector Unit = Normal + Across * Corner.X + Upwards * Corner.Y;
				FVector Place = Unit * Board.Half;
				Place[Long] = Unit[Long] < 0.0 ? From + SlantFrom * Unit[Wide] : To + SlantTo * Unit[Wide];
				// The narrow faces show a strip of the same board
				const double Up = Axis == Wide ? 0.40 * Unit[Wide] + 0.07 * Unit[3 - Long - Wide] : 0.46 * Unit[Wide];
				const double Aside = Axis == Long ? 0.012 * Unit[3 - Long - Wide] : 0.0;
				Positions.Add(Board.Middle + Place);
				Normals.Add(Normal);
				UVs.Add(FVector2D(FMath::Clamp(Board.Shift + (Place[Long] + Board.Half[Long]) / PlankPictureLength + Aside, 0.0, 1.0), (Board.Row + 0.5 + Up) / PlankRows));
			}
			for (const int32 Step : { 0, 2, 1, 0, 3, 2 })
			{
				Triangles.Add(First + Step);
			}
		}
	}
	Target->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Target->SetGenerateOverlapEvents(false);
	Target->SetCanEverAffectNavigation(false);
	Target->CreateMeshSection(0, Positions, Triangles, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
	if (UMaterialInterface* Wood = AutoMaterials::Textured(Target, PlankPicture))
	{
		Target->SetMaterial(0, Wood);
	}
	else
	{
		AutoModels::Paint(Target, 0, SplinterColor);
	}
}

void ACrate::GetVisibleMeshes(TArray<UProceduralMeshComponent*>& OutMeshes) const
{
	OutMeshes.Reset();
	for (const FCrateBoard& Board : Boards)
	{
		if (!Board.bGone && Board.Mesh.IsValid())
		{
			OutMeshes.Add(Board.Mesh.Get());
		}
	}
}

void ACrate::Throw(const FCrateBoard& Board, double From, double To, double SlantFrom, double SlantTo, const FVector& Push)
{
	// Built where it was, and then handed over to the physics
	UProceduralMeshComponent* Piece = NewObject<UProceduralMeshComponent>(this);
	Piece->SetupAttachment(RootComponent);
	Piece->RegisterComponent();
	BuildPiece(Piece, Board, From, To, SlantFrom, SlantTo);
	const FVector Velocity = Push * FMath::FRandRange(0.6, 1.2) + FMath::VRand() * 60.0 + FVector(0.0, 0.0, FMath::FRandRange(40.0, 130.0));
	ALoosePart::BreakOff(Piece, Velocity, FMath::VRand() * FMath::FRandRange(2.0, 7.0), 1.6);
	Piece->DestroyComponent();
}

void ACrate::Break(FCrateBoard& Board, double Where, const FVector& Push)
{
	if (Board.bGone)
	{
		return;
	}
	Board.bGone = true;
	if (Board.Mesh.IsValid())
	{
		Board.Mesh->SetVisibility(false, /*bPropagateToChildren*/ true); // the holes in it too
	}
	const double Half = Board.Half[Board.LongAxis];
	const double Snap = FMath::Clamp(Where, -0.6 * Half, 0.6 * Half);
	const double Slant = FMath::FRandRange(3.0, 9.0) * (FMath::FRand() < 0.5f ? -1.0 : 1.0);
	Throw(Board, -Half, Snap - 1.0, 0.0, Slant, Push);
	Throw(Board, Snap + 1.0, Half, Slant, 0.0, Push);
	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		FVector Place = Board.Middle;
		Place[Board.LongAxis] = Snap;
		Effects->AddChips(GetActorTransform().TransformPosition(Place), Push.GetSafeNormal() + FVector(0.0, 0.0, 0.4), FVector::ZeroVector, SplinterColor, 9, 2.4f);
	}
}

void ACrate::TakeBullet(const UProceduralMeshComponent* Mesh, const FVector& Point, const FVector& Way, float Power)
{
	if (bApart)
	{
		return;
	}
	FCrateBoard* Board = Boards.FindByPredicate([Mesh](const FCrateBoard& Each) { return !Each.bGone && Each.Mesh.Get() == Mesh; });
	if (!Board)
	{
		return;
	}
	Board->Hurt += Power * (Board->Side == FrameSide ? 0.4f : 1.f);
	if (Board->Hurt < BoardHolds)
	{
		return;
	}
	const FVector Local = GetActorTransform().InverseTransformPosition(Point);
	Break(*Board, Local[Board->LongAxis], Way * 170.0);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitWood, Point, 1.f);

	int32 Gone[6] = {};
	for (const FCrateBoard& Each : Boards)
	{
		Gone[Each.Side] += Each.bGone ? 1 : 0;
	}
	const int32 Sides = Gone[0] + Gone[1] + Gone[2] + Gone[3];
	if (Sides >= MostBoardsGone || Gone[0] == 4 || Gone[1] == 4 || Gone[2] == 4 || Gone[3] == 4 || Gone[FrameSide] > 1)
	{
		FallApart(Way * 110.0);
	}
}

void ACrate::FallApart(const FVector& Push)
{
	if (bApart)
	{
		return;
	}
	bApart = true;
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetActorTickEnabled(false);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitWood, GetActorLocation(), 1.f);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitWood, GetActorLocation() + FVector(0.0, 0.0, 30.0), 0.8f);
	int32 Count = 0;
	for (FCrateBoard& Board : Boards)
	{
		if (Board.bGone)
		{
			continue;
		}
		const FVector Out = GetActorTransform().TransformVectorNoScale(Board.Middle).GetSafeNormal();
		if (++Count % 3 == 0)
		{
			Break(Board, FMath::FRandRange(-30.0, 30.0), Push + Out * 60.0);
			continue;
		}
		// Most of them stay in one piece
		Board.bGone = true;
		if (Board.Mesh.IsValid())
		{
			Board.Mesh->SetVisibility(false, /*bPropagateToChildren*/ true);
		}
		Throw(Board, -Board.Half[Board.LongAxis], Board.Half[Board.LongAxis], 0.0, 0.0, Push + Out * 60.0);
	}
	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		Effects->AddDust(GetActorLocation(), FVector(0.0, 0.0, 1.0), 45.f);
	}
	// The one on top of it has nothing to stand on any more
	const FVector Here = GetActorLocation();
	TArray<ACrate*> Above;
	for (TActorIterator<ACrate> It(GetWorld()); It; ++It)
	{
		const FVector Way = It->GetActorLocation() - Here;
		if (*It != this && !It->bApart && Way.Size2D() < 75.0 && Way.Z > 0.5 * Height && Way.Z < 1.5 * Height)
		{
			Above.Add(*It);
		}
	}
	for (ACrate* Crate : Above)
	{
		Crate->FallApart(Push * 0.5);
	}
	SetLifeSpan(3.f);
}

void ACrate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bApart)
	{
		return;
	}
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		const FVector ToCrate = GetActorLocation() - It->GetActorLocation();
		if (ToCrate.SizeSquared2D() > FMath::Square(420.0) || FMath::Abs(ToCrate.Z) > 190.0)
		{
			continue;
		}
		const FVector Speed = It->GetVelocity();
		const FVector Local = It->GetActorTransform().InverseTransformVectorNoScale(ToCrate - Speed * (0.5 * DeltaSeconds));
		if (Speed.Size() > 45.0 && FMath::Abs(Local.X) < HasanCarShape::BodyExtent.X + 42.0 && FMath::Abs(Local.Y) < HasanCarShape::BodyExtent.Y + 40.0)
		{
			It->Chassis->SetPhysicsLinearVelocity(Speed * 0.94);
			FallApart(Speed * 0.75);
			return;
		}
	}
}
