// Grand Theft Automechatroniker

#include "Trains.h"
#include "Automechatroniker.h"
#include "Citizen.h"
#include "Cow.h"
#include "GunSounds.h"
#include "HasanBalance.h"
#include "HasanBodyComponent.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanHealth.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "IslandMap.h"
#include "IslandMaterials.h"
#include "PersonHit.h"
#include "StreetPeople.h"
#include "Traffic.h"
#include "TrafficLines.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
	constexpr double TrainSight = 1100.0, TrainTouch = 260.0;   // metres
	constexpr double BarrierSight = 280.0;
	constexpr float BarrierSeconds = 3.f;
	constexpr double BogiePlace = 6.1;                          // metres from the middle of a car
	const FVector CarBox(875.0, 143.0, 172.0);                  // half, cm
	constexpr double CarBoxMiddle = 205.0;

	/** Triangles in the colours of a train, turned so that they are seen from outside. */
	struct FTrainBuilder
	{
		TArray<FVector> Vertices, Normals;
		TArray<int32> Triangles;
		TArray<FColor> Colors;

		static FColor Tint(uint32 Hex, uint8 Alpha = 255)
		{
			return FColor(static_cast<uint8>(Hex >> 16), static_cast<uint8>((Hex >> 8) & 0xff), static_cast<uint8>(Hex & 0xff), Alpha);
		}

		void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Outside, const FColor& Color)
		{
			FVector Normal = FVector::CrossProduct(D - B, C - A).GetSafeNormal();
			const bool bTurn = FVector::DotProduct(Normal, Outside) > 0.0;
			Normal = bTurn ? Normal : -Normal;
			const int32 First = Vertices.Num();
			Vertices.Append({ A, B, C, D });
			for (int32 Corner = 0; Corner < 4; ++Corner)
			{
				Normals.Add(Normal);
				Colors.Add(Color);
			}
			if (bTurn)
			{
				Triangles.Append({ First, First + 1, First + 2, First, First + 2, First + 3 });
			}
			else
			{
				Triangles.Append({ First, First + 2, First + 1, First, First + 3, First + 2 });
			}
		}

		void Box(const FVector& Middle, const FVector& Half, const FColor& Color)
		{
			for (int32 Axis = 0; Axis < 3; ++Axis)
			{
				for (const double Side : { -1.0, 1.0 })
				{
					FVector Out = FVector::ZeroVector, U = FVector::ZeroVector, V = FVector::ZeroVector;
					Out[Axis] = Side * Half[Axis];
					U[(Axis + 1) % 3] = Half[(Axis + 1) % 3];
					V[(Axis + 2) % 3] = Half[(Axis + 2) % 3];
					const FVector Face = Middle + Out;
					Quad(Face - U - V, Face + U - V, Face + U + V, Face - U + V, Out, Color);
				}
			}
		}

		void Fill(UProceduralMeshComponent& Mesh, int32 Section, UMaterialInterface* Material) const
		{
			Mesh.CreateMeshSection(Section, Vertices, Triangles, Normals, TArray<FVector2D>(), Colors, TArray<FProcMeshTangent>(), false);
			Mesh.SetMaterial(Section, Material);
		}
	};

	/** One car, looking to +X, standing on the rails at z = 0. With a cab the front is slanted. */
	void BuildTrainCar(FTrainBuilder& Out, bool bCab)
	{
		// The outline of one side from the skirt to the middle of the roof (cm), and how far the front leans back at each height
		constexpr int32 NumRows = 8;
		const double Wide[NumRows] = { 122.0, 138.0, 142.0, 142.0, 140.0, 130.0, 86.0, 0.0 };
		const double High[NumRows] = { 34.0, 92.0, 122.0, 205.0, 300.0, 338.0, 364.0, 372.0 };
		const double Lean[NumRows] = { 30.0, 4.0, 0.0, 22.0, 96.0, 132.0, 168.0, 180.0 };
		const FColor Skirt = FTrainBuilder::Tint(0x3A3F45), Stripe = FTrainBuilder::Tint(0xB3202A), White = FTrainBuilder::Tint(0xE4E4DF), Roof = FTrainBuilder::Tint(0x8D9296);
		const FColor Door = FTrainBuilder::Tint(0xA81C26), Dark = FTrainBuilder::Tint(0x1B2227);
		const FColor Bands[NumRows - 1] = { Skirt, Stripe, White, White, White, Roof, Roof };

		const double Half = FRailLines::CarLength * 50.0;
		// Where the look changes along the car: doors with panes, windows, and the wall between them
		enum class ECell : uint8 { Wall, Window, Door };
		TArray<double> Edges;
		TArray<ECell> Cells;
		const auto Add = [&](double Until, ECell Cell) { Edges.Add(Until); Cells.Add(Cell); };
		Edges.Add(-Half);
		Add(-Half + 70.0, ECell::Wall);
		for (int32 Part = 0; Part < 3; ++Part)
		{
			// Two windows, a door, and after the last door two more windows
			const double From = Edges.Last();
			const double End = bCab ? Half - 210.0 : Half - 70.0;
			const double Size = (End - From) / (3 - Part);
			Add(From + Size * 0.05, ECell::Wall);
			Add(From + Size * 0.33, ECell::Window);
			Add(From + Size * 0.38, ECell::Wall);
			Add(From + Size * 0.66, ECell::Window);
			Add(From + Size * 0.72, ECell::Wall);
			Add(From + Size * 0.95, Part < 2 ? ECell::Door : ECell::Window);
			Add(From + Size, ECell::Wall);
		}
		if (!bCab)
		{
			Add(Half, ECell::Wall);
		}

		const auto At = [&](double X, int32 Row, double Side) { return FVector(X, Wide[Row] * Side, High[Row]); };
		for (int32 Cell = 0; Cell < Cells.Num(); ++Cell)
		{
			const double X0 = Edges[Cell], X1 = Edges[Cell + 1];
			// Each window gets its light at its own time
			const FColor Glass = FTrainBuilder::Tint(0x20282E, static_cast<uint8>(30 + (Cell * 37) % 80));
			for (const double Side : { -1.0, 1.0 })
			{
				for (int32 Row = 0; Row + 1 < NumRows; ++Row)
				{
					FColor Color = Bands[Row];
					if (Row == 3 && Cells[Cell] != ECell::Wall)
					{
						Color = Glass;
					}
					else if (Row >= 1 && Row <= 2 && Cells[Cell] == ECell::Door)
					{
						Color = Door;
					}
					const FVector Outside(0.0, Side, Row >= 5 ? 1.5 : 0.0);
					Out.Quad(At(X0, Row, Side), At(X1, Row, Side), At(X1, Row + 1, Side), At(X0, Row + 1, Side), Outside, Color);
				}
			}
		}

		// ---- The ends ----
		const double Last = Edges.Last();
		const auto Nose = [&](int32 Row, double Side)
		{
			return bCab ? FVector(Half - Lean[Row], Wide[Row] * 0.86 * Side, High[Row]) : At(Last, Row, Side);
		};
		for (int32 Row = 0; Row + 1 < NumRows; ++Row)
		{
			if (bCab)
			{
				for (const double Side : { -1.0, 1.0 })
				{
					const FColor Color = Row == 3 ? Dark : Bands[Row];
					Out.Quad(At(Last, Row, Side), Nose(Row, Side), Nose(Row + 1, Side), At(Last, Row + 1, Side), FVector(0.3, Side, Row >= 5 ? 1.5 : 0.0), Color);
				}
			}
			const FColor Front = !bCab ? Dark : Row == 3 ? Dark : Row == 2 || Row == 1 ? Stripe : Bands[Row];
			Out.Quad(Nose(Row, -1.0), Nose(Row, 1.0), Nose(Row + 1, 1.0), Nose(Row + 1, -1.0), FVector(1.0, 0.0, bCab ? 0.4 : 0.0), Front);
			Out.Quad(At(-Half, Row, -1.0), At(-Half, Row, 1.0), At(-Half, Row + 1, 1.0), At(-Half, Row + 1, -1.0), FVector(-1.0, 0.0, 0.0), Dark);
		}
		if (bCab)
		{
			for (const double Side : { -1.0, 1.0 })
			{
				Out.Box(FVector(Half - 1.0, 88.0 * Side, 107.0), FVector(4.0, 17.0, 8.0), FTrainBuilder::Tint(0xF4F0DC, 0));
			}
			Out.Box(FVector(Half - 8.0, 0.0, 66.0), FVector(22.0, 14.0, 12.0), Dark);   // coupling
		}
		else
		{
			for (const double End : { -1.0, 1.0 })
			{
				Out.Box(FVector((Half + 17.0) * End, 0.0, 200.0), FVector(19.0, 92.0, 125.0), FTrainBuilder::Tint(0x25282B));   // the bellows to the next car
			}
		}

		// ---- Below and above ----
		Out.Quad(At(-Half, 0, -1.0), At(Last, 0, -1.0), At(Last, 0, 1.0), At(-Half, 0, 1.0), FVector(0.0, 0.0, -1.0), Skirt);
		for (const double Bogie : { -BogiePlace * 100.0, BogiePlace * 100.0 })
		{
			Out.Box(FVector(Bogie, 0.0, 45.0), FVector(165.0, 104.0, 14.0), Dark);
			for (const double Axle : { -95.0, 95.0 })
			{
				for (const double Side : { -72.0, 72.0 })
				{
					// Wheels with eight corners
					for (const double Turned : { 0.0, UE_DOUBLE_PI / 4.0 })
					{
						const FVector U(FMath::Cos(Turned) * 32.0, 0.0, FMath::Sin(Turned) * 32.0), V(-FMath::Sin(Turned) * 32.0, 0.0, FMath::Cos(Turned) * 32.0);
						const FVector Middle(Bogie + Axle, Side, 42.0);
						for (const double Face : { -6.0, 6.0 })
						{
							const FVector There = Middle + FVector(0.0, Face, 0.0);
							Out.Quad(There - U - V, There + U - V, There + U + V, There - U + V, FVector(0.0, Face, 0.0), FTrainBuilder::Tint(0x4A4643));
						}
					}
				}
			}
		}
		Out.Box(FVector(-150.0, 0.0, 380.0), FVector(210.0, 70.0, 13.0), FTrainBuilder::Tint(0x6E7377));   // cooling on the roof
	}
}

// ---- Sound ----

void URailSoundComponent::Set(float NewTrain, float NewPace, float NewBell)
{
	Train = NewTrain;
	Pace = NewPace;
	Bell = NewBell;
}

void URailSoundComponent::MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume)
{
	const float Step = 1.f / GunSounds::SampleRate;
	const float Share = FMath::Clamp(Pace / 17.f, 0.f, 1.f);
	Bytes.Reserve(Bytes.Num() + NumSamples * 2);
	for (int32 Index = 0; Index < NumSamples; ++Index)
	{
		Rumble += (Train * Share - Rumble) * 0.0001f;
		const float Noise = Dice.FRandRange(-1.f, 1.f);
		Deep += (Noise - Deep) * 0.02f;
		Hiss += (Noise - Hiss) * 0.25f;
		// Every wheel hits the joint: two and two
		Joint += Pace * Step;
		if (Joint > 9.0)
		{
			Joint -= 9.0;
			Clack = 1.f;
		}
		else if (Joint > 1.9 && Joint - Pace * Step <= 1.9)
		{
			Clack = 0.8f;
		}
		Clack *= 0.9988f;

		NextRing -= Step;
		if (NextRing <= 0.f)
		{
			NextRing = 0.42f;
			Ring = Bell;
		}
		Ring *= 0.99986f;
		Phase = FMath::Frac(Phase + 940.0 * Step);
		const double Angle = Phase * UE_DOUBLE_TWO_PI;
		const float Tone = static_cast<float>(FMath::Sin(Angle) + 0.45 * FMath::Sin(Angle * 2.0) + 0.3 * FMath::Sin(Angle * 5.0)) * Ring;

		const float Level = (Rumble * (Deep * 1.5f + Hiss * 0.13f + Clack * Deep * 2.2f) + Tone * 0.09f) * Volume;
		const int16 Sample = static_cast<int16>(FMath::Clamp(Level, -1.f, 1.f) * 32000.f);
		Bytes.Add(static_cast<uint8>(Sample & 0xff));
		Bytes.Add(static_cast<uint8>((Sample >> 8) & 0xff));
	}
}

// ---- Trains ----

ATrains::ATrains()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Sound = CreateDefaultSubobject<URailSoundComponent>(TEXT("Sound"));
}

ATrains* ATrains::Find(const UWorld* World)
{
	if (World)
	{
		for (TActorIterator<ATrains> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void ATrains::Setup(AIslandMap* InMap)
{
	Map = InMap;
	const FIslandData& Data = Map->GetData();
	Rails.Connect(Data);
	Trains.SetNum(Rails.Lines.Num());
	for (int32 Index = 0; Index < Rails.Gates.Num(); ++Index)
	{
		const int32 Thing = Rails.Gates[Index].Thing;
		FBarrier* Known = Barriers.FindByPredicate([Thing](const FBarrier& Barrier) { return Barrier.Thing == Thing; });
		FBarrier& Barrier = Known ? *Known : Barriers.AddDefaulted_GetRef();
		Barrier.Thing = Thing;
		Barrier.Gates.Add(Index);
	}
	// Barriers at tracks without a train stand open for ever
	for (int32 Index = 0; Index < Data.Things.Num(); ++Index)
	{
		if (Data.Things[Index].Kind == EIslandThing::Barrier && !Barriers.ContainsByPredicate([Index](const FBarrier& Barrier) { return Barrier.Thing == Index; }))
		{
			Barriers.AddDefaulted_GetRef().Thing = Index;
		}
	}
	Paint = Cast<UMaterialInstanceDynamic>(IslandMaterials::Get(EIslandLayer::Plain, this));
	Glow = Cast<UMaterialInstanceDynamic>(IslandMaterials::GetStars(this));
	if (Glow)
	{
		Glow->SetScalarParameterValue(TEXT("Shine"), 6.f);
	}
	UE_LOG(LogAuto, Log, TEXT("Trains: %d lines, %d barriers"), Rails.Lines.Num(), Barriers.Num());
}

UProceduralMeshComponent* ATrains::MakeMesh(bool bShadow)
{
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this);
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(bShadow);
	Mesh->RegisterComponent();
	return Mesh;
}

void ATrains::MakeTrain(FTrain& Train)
{
	for (int32 Number = 0; Number < FRailLines::NumCars; ++Number)
	{
		const bool bCab = Number != 1;
		FTrainBuilder Builder;
		BuildTrainCar(Builder, bCab);
		UProceduralMeshComponent* Body = MakeMesh(true);
		Builder.Fill(*Body, 0, Paint);
		Train.Cars[Number] = Body;

		UBoxComponent* Box = NewObject<UBoxComponent>(this);
		Box->SetupAttachment(RootComponent);
		Box->SetBoxExtent(CarBox);
		Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Box->SetGenerateOverlapEvents(false);
		Box->SetCanEverAffectNavigation(false);
		Box->RegisterComponent();
		Train.Boxes[Number] = Box;
	}
	Train.bShown = true;
}

void ATrains::ShowTrain(FTrain& Train, bool bShow, bool bTouch)
{
	if (bShow && !Train.Cars[0].IsValid())
	{
		MakeTrain(Train);
	}
	if (Train.bShown != bShow)
	{
		Train.bShown = bShow;
		for (const TWeakObjectPtr<UProceduralMeshComponent>& Body : Train.Cars)
		{
			if (Body.IsValid())
			{
				Body->SetVisibility(bShow);
			}
		}
	}
	if (Train.bTouches != bTouch)
	{
		Train.bTouches = bTouch;
		for (const TWeakObjectPtr<UBoxComponent>& Box : Train.Boxes)
		{
			if (Box.IsValid())
			{
				Box->SetCollisionEnabled(bTouch ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
			}
		}
	}
}

void ATrains::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	if (!Map || !Pawn || DeltaSeconds <= 0.f)
	{
		return;
	}
	Clock += DeltaSeconds;
	SinceHasan += DeltaSeconds;
	const FVector Viewer = Map->MapPosition(Pawn->GetActorLocation());

	float Loudest = 0.f, Pace = 0.f;
	for (int32 Index = 0; Index < Trains.Num(); ++Index)
	{
		const FRailLine& Line = Rails.Lines[Index];
		const FTrainNow Now = FRailLines::Find(Line, Clock);
		const double Far = FVector::Dist(Line.At(Now.Along), Viewer);
		FTrain& Train = Trains[Index];
		ShowTrain(Train, Far < TrainSight, Far < TrainTouch);
		if (!Train.bShown)
		{
			continue;
		}
		const float Loud = static_cast<float>(FMath::Square(FMath::Clamp(1.0 - (Far - 15.0) / 240.0, 0.0, 1.0)));
		if (Loud > Loudest)
		{
			Loudest = Loud;
			Pace = static_cast<float>(FMath::Abs(Now.Speed));
		}
		for (int32 Number = 0; Number < FRailLines::NumCars; ++Number)
		{
			// Each car stands on its two bogies
			const double Middle = Now.Along + (Number - 1) * (FRailLines::CarLength + FRailLines::CarGap);
			const FVector Front = Map->WorldPosition(Line.At(Middle + BogiePlace)), Back = Map->WorldPosition(Line.At(Middle - BogiePlace));
			// The last one looks the other way
			const FRotator Turn = (Number == 0 ? Back - Front : Front - Back).Rotation();
			const FVector Place = (Front + Back) * 0.5;
			if (UProceduralMeshComponent* Body = Train.Cars[Number].Get())
			{
				Body->SetWorldLocationAndRotation(Place, Turn);
			}
			if (UBoxComponent* Box = Train.Boxes[Number].Get(); Box && Train.bTouches)
			{
				Box->SetWorldLocationAndRotation(Place + Turn.RotateVector(FVector(0.0, 0.0, CarBoxMiddle)), Turn);
				if (FMath::Abs(Now.Speed) > 1.5)
				{
					HitPeople(*Box, (Front - Back).GetSafeNormal() * (Now.Speed * 100.0));
				}
			}
		}
	}

	float Bell = 0.f;
	UpdateBarriers(Viewer, DeltaSeconds, Bell);
	WatchHasan(DeltaSeconds);
	Sound->Set(Loudest, Pace, Bell);
}

void ATrains::HitPeople(const UBoxComponent& Box, const FVector& Speed)
{
	AStreetPeople* People = AStreetPeople::Find(GetWorld());
	if (!People)
	{
		return;
	}
	const FTransform Place = Box.GetComponentTransform();
	const auto IsHit = [&Place](const FVector& Middle, double Margin)
	{
		const FVector Local = Place.InverseTransformPositionNoScale(Middle);
		return FMath::Abs(Local.X) < CarBox.X + Margin && FMath::Abs(Local.Y) < CarBox.Y + Margin && FMath::Abs(Local.Z) < CarBox.Z + 25.0;
	};
	const auto BlowTo = [&](const FVector& Middle)
	{
		const FVector Side = (Middle - Place.GetLocation() - Speed.GetSafeNormal() * FVector::DotProduct(Middle - Place.GetLocation(), Speed.GetSafeNormal())).GetSafeNormal2D();
		FPersonHit Hit;
		Hit.Kind = EHitKind::Car;
		Hit.Point = Middle;
		Hit.Way = (Speed.GetSafeNormal() + Side * 0.5 + FVector(0.0, 0.0, 0.2)).GetSafeNormal();
		Hit.Damage = static_cast<float>(Speed.Size()) * 0.12f;
		Hit.Push = static_cast<float>(Speed.Size()) * 0.9f;
		Hit.bHeavy = true;
		return Hit;
	};
	for (const TObjectPtr<ACitizen>& Somebody : People->GetPeople())
	{
		if (IsValid(Somebody.Get()) && !Somebody->IsDead() && IsHit(Somebody->GetMiddle(), 28.0))
		{
			Somebody->TakeHit(BlowTo(Somebody->GetMiddle()));
		}
	}
	for (TActorIterator<ACow> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && IsHit(It->GetMiddle(), 40.0))
		{
			It->TakeHit(It->GetMiddle(), Speed.GetSafeNormal(), 1000.f);
		}
	}
	AHasanCharacter* Hasan = People->GetHasan();
	if (Hasan && !People->IsHasanDriving() && SinceHasan > 1.f && Hasan->GetDownTime() < 0.f && IsHit(Hasan->GetActorLocation(), 30.0)
		// On the roof he only rides along
		&& Hasan->GetActorLocation().Z < Place.GetLocation().Z + CarBox.Z)
	{
		SinceHasan = 0.f;
		const FPersonHit Hit = BlowTo(Hasan->GetActorLocation());
		Hasan->Balance->Fall(Hit.Way * Hit.Push + FVector(0.0, 0.0, 200.0));
		Hasan->Health->Hurt(Hit.Damage);
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Thud, Hit.Point, 1.f);
		Hasan->ShakeCamera(0.8f);
	}
}

// ---- Barriers ----

void ATrains::MakeBarrier(FBarrier& Barrier)
{
	const FIslandThing& Thing = Map->GetData().Things[Barrier.Thing];
	FTrainBuilder Bar;
	const double Size = Thing.Variant * 10.0;
	const int32 Stripes = FMath::Max(4, FMath::RoundToInt32(Size / 60.0));
	for (int32 Stripe = 0; Stripe < Stripes; ++Stripe)
	{
		const double Half = Size / Stripes * 0.5;
		Bar.Box(FVector(Half * (2 * Stripe + 1), 0.0, 0.0), FVector(Half, 3.5, 5.0), FTrainBuilder::Tint(Stripe % 2 ? 0xF0EFEA : 0xC2221D));
	}
	UProceduralMeshComponent* Arm = MakeMesh(true);
	Bar.Fill(*Arm, 0, Paint);
	Barrier.Arm = Arm;

	// Two red lamps in front of the dark ones on the post (IslandMesher), which shine in turn
	const double C = FMath::Cos(Thing.Yaw), S = FMath::Sin(Thing.Yaw);
	const FVector Side(C, S, 0.0), Back(-S, C, 0.0);
	const FVector Out = Map->WorldPosition(FVector(Thing.X, Thing.Y, Thing.Z) - Back) - Map->WorldPosition(FVector(Thing.X, Thing.Y, Thing.Z));
	for (int32 Number = 0; Number < 2; ++Number)
	{
		const FVector Middle = FVector(Thing.X, Thing.Y, Thing.Z + 2.03) - Back * 0.14 + Side * (Number ? 0.18 : -0.18);
		FTrainBuilder Lamp;
		const FVector Place = Map->WorldPosition(Middle);
		const FVector U = (Map->WorldPosition(Middle + Side * 0.075) - Place), V(0.0, 0.0, 7.5);
		Lamp.Quad(-U - V, U - V, U + V, V - U, Out, FTrainBuilder::Tint(0xFF1408));
		UProceduralMeshComponent* Mesh = MakeMesh(false);
		Lamp.Fill(*Mesh, 0, Glow);
		Mesh->SetWorldLocationAndRotation(Place, FRotator::ZeroRotator);
		Mesh->SetVisibility(false);
		Barrier.Lamps[Number] = Mesh;
	}
}

void ATrains::UpdateBarriers(const FVector& Viewer, float DeltaSeconds, float& OutBell)
{
	NextLook -= DeltaSeconds;
	const bool bLook = NextLook <= 0.f;
	NextLook = bLook ? 0.25f : NextLook;
	const TArray<FIslandThing>& Things = Map->GetData().Things;
	for (FBarrier& Barrier : Barriers)
	{
		const FIslandThing& Thing = Things[Barrier.Thing];
		const FVector Foot(Thing.X, Thing.Y, Thing.Z);
		const double Far = FVector::Dist(Foot, Viewer);
		if (Far > BarrierSight)
		{
			if (Barrier.Arm.IsValid() && Far > BarrierSight + 40.0)
			{
				for (const TWeakObjectPtr<UProceduralMeshComponent>& Part : { Barrier.Arm, Barrier.Lamps[0], Barrier.Lamps[1] })
				{
					if (Part.IsValid())
					{
						Part->DestroyComponent();
					}
				}
				Barrier.Arm.Reset();
			}
			Barrier.bWanted = false;
			continue;
		}
		const bool bNew = !Barrier.Arm.IsValid();
		if (bNew)
		{
			MakeBarrier(Barrier);
		}
		if (bLook || bNew)
		{
			Barrier.bWanted = false;
			for (const int32 Gate : Barrier.Gates)
			{
				Barrier.bWanted |= Rails.IsClosed(Rails.Gates[Gate], Clock);
			}
		}
		const float Before = Barrier.Closed;
		const float Goal = Barrier.bWanted ? 1.f : 0.f;
		Barrier.Closed = bNew ? Goal : FMath::FInterpConstantTo(Barrier.Closed, Goal, DeltaSeconds, 1.f / BarrierSeconds);
		if (bNew || Before != Barrier.Closed)
		{
			// Seen by a driver who waits, the post stands on the right and the bar comes down to the left
			const double C = FMath::Cos(Thing.Yaw), S = FMath::Sin(Thing.Yaw);
			const FVector Hinge = Map->WorldPosition(Foot + FVector(-S * 0.32, C * 0.32, 1.0));
			const FVector Way = Map->WorldPosition(Foot - FVector(C, S, 0.0)) - Map->WorldPosition(Foot);
			const double Eased = Barrier.Closed * Barrier.Closed * (3.0 - 2.0 * Barrier.Closed);
			Barrier.Arm->SetWorldLocationAndRotation(Hinge, FRotator(88.0 * (1.0 - Eased), Way.Rotation().Yaw, 0.0));
		}
		const bool bWarns = Barrier.bWanted || Barrier.Closed > 0.5f;
		for (int32 Number = 0; Number < 2; ++Number)
		{
			const bool bOn = bWarns && (FMath::Fmod(Clock, 1.0) < 0.5) == (Number == 0);
			if (UProceduralMeshComponent* Lamp = Barrier.Lamps[Number].Get(); Lamp && Lamp->IsVisible() != bOn)
			{
				Lamp->SetVisibility(bOn);
			}
		}
		if (Barrier.bWanted)
		{
			OutBell = FMath::Max(OutBell, static_cast<float>(FMath::Square(FMath::Clamp(1.0 - Far / 90.0, 0.0, 1.0))));
		}
	}
}

void ATrains::WatchHasan(float DeltaSeconds)
{
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	const AHasanCar* Car = Controller ? Cast<AHasanCar>(Controller->GetPawn()) : nullptr;
	SinceOffence += DeltaSeconds;
	if (!Car || !Car->IsOwnedByHasan())
	{
		CarPlace = FVector::ZeroVector;
		return;
	}
	const FVector Before = CarPlace, Now = Map->MapPosition(Car->GetActorLocation());
	CarPlace = Now;
	// Not after he was put somewhere else
	if (SinceOffence < 20.f || Before.IsZero() || FVector::DistSquared(Before, Now) > 100.0)
	{
		return;
	}
	for (const FBarrier& Barrier : Barriers)
	{
		if (!Barrier.bWanted || Barrier.Closed < 0.6f)
		{
			continue;
		}
		const FIslandThing& Thing = Map->GetData().Things[Barrier.Thing];
		const double C = FMath::Cos(Thing.Yaw), S = FMath::Sin(Thing.Yaw);
		// Past the bar towards the tracks, or past its end on the wrong side of the road. Whoever drives out does nothing wrong
		const double Was = (Thing.X - Before.X) * -S + (Thing.Y - Before.Y) * C, Is = (Thing.X - Now.X) * -S + (Thing.Y - Now.Y) * C;
		const double Aside = (Thing.X - Now.X) * C + (Thing.Y - Now.Y) * S;
		if (Was <= 0.0 || Is > 0.0 || Aside < -0.5 || Aside > 2.0 + Thing.Variant / 4.0 || FMath::Abs(Now.Z - Thing.Z) > 4.0)
		{
			continue;
		}
		SinceOffence = 0.f;
		FOffence Offence;
		Offence.Kind = EOffence::LevelCrossing;
		float Limit = 0.f;
		for (TActorIterator<ATraffic> Traffic(GetWorld()); Traffic; ++Traffic)
		{
			Traffic->FindLimit(Car->GetActorLocation(), Car->GetActorForwardVector(), Limit, Offence.Road);
		}
		for (TActorIterator<AHasanCharacter> Him(GetWorld()); Him; ++Him)
		{
			if (Car->IsDrivenBy(*Him))
			{
				Him->Wallet->Report(Offence);
			}
		}
		return;
	}
}

void ATrains::ShowNight(float Darkness, float Sun)
{
	if (Paint)
	{
		Paint->SetScalarParameterValue(TEXT("Lit"), Darkness);
		Paint->SetScalarParameterValue(TEXT("Shine"), Sun * 0.06f);
	}
}

void ATrains::AddGates(TArray<FTrafficThing>& Things) const
{
	for (const FBarrier& Barrier : Barriers)
	{
		if (!Barrier.bWanted)
		{
			continue;
		}
		const FIslandThing& Thing = Map->GetData().Things[Barrier.Thing];
		const double C = FMath::Cos(Thing.Yaw), S = FMath::Sin(Thing.Yaw);
		// The bar is as long as nine tenths of half the road, and the post stands 75 cm beside it
		const double Aside = 0.75 + Thing.Variant / 18.0;
		FTrafficThing& Gate = Things.AddDefaulted_GetRef();
		Gate.Place = FVector(Thing.X - C * Aside, Thing.Y - S * Aside, Thing.Z);
		Gate.Way = FVector2D(-S, C);
		Gate.bGate = true;
	}
}
