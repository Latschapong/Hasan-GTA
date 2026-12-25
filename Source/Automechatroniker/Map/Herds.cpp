// Grand Theft Automechatroniker

#include "Herds.h"
#include "Automechatroniker.h"
#include "Cow.h"
#include "GunSounds.h"
#include "IslandMap.h"
#include "Meadows.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace
{
	TAutoConsoleVariable<int32> CVarHerds(TEXT("auto.Herds"), 1, TEXT("Cows and goats on the meadows. 0 = none"));

	constexpr double HerdSight = 270.0, HerdForget = 330.0;   // metres
	constexpr int32 MaxHerds = 4;

	// A bell is not in tune with itself
	constexpr float BellTones[] = { 1.f, 2.32f, 3.55f, 5.15f, 6.8f };
	constexpr float BellShares[] = { 0.5f, 0.32f, 0.22f, 0.13f, 0.08f };
	constexpr float BellFade[] = { 0.42f, 0.28f, 0.2f, 0.12f, 0.07f };   // seconds
}

// ---- Bells ----

void UBellSoundComponent::SetHerd(const TArray<float>& NewSwings, bool bNewGoats)
{
	Swings = NewSwings;
	if (Swings.Num() > NumBells)
	{
		Swings.SetNum(NumBells);
	}
	if (!bReady || bGoats != bNewGoats)
	{
		bReady = true;
		bGoats = bNewGoats;
		for (FBell& Bell : Bells)
		{
			Bell.Pitch = bGoats ? Dice.FRandRange(980.f, 1500.f) : Dice.FRandRange(330.f, 620.f);
			Bell.Next = Dice.FRandRange(0.f, 2.f);
		}
	}
}

void UBellSoundComponent::MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume)
{
	const float Step = 1.f / GunSounds::SampleRate;
	float Fade[NumTones];
	for (int32 Tone = 0; Tone < NumTones; ++Tone)
	{
		Fade[Tone] = FMath::Exp(-Step / (BellFade[Tone] * (bGoats ? 0.7f : 1.f)));
	}
	Bytes.Reserve(Bytes.Num() + NumSamples * 2);
	float Loudest = 0.f;
	for (int32 Index = 0; Index < NumSamples; ++Index)
	{
		float Level = 0.f;
		for (int32 Number = 0; Number < NumBells; ++Number)
		{
			FBell& Bell = Bells[Number];
			Bell.Next -= Step;
			if (Bell.Next <= 0.f)
			{
				const float Swing = Swings.IsValidIndex(Number) ? Swings[Number] : 0.f;
				Bell.Next = FMath::Lerp(3.2f, 0.3f, FMath::Sqrt(Swing)) * Dice.FRandRange(0.5f, 1.6f);
				const float Hard = Swing > 0.01f ? (0.25f + 0.75f * Swing) * Dice.FRandRange(0.5f, 1.f) : 0.f;
				for (int32 Tone = 0; Tone < NumTones; ++Tone)
				{
					Bell.Level[Tone] = FMath::Max(Bell.Level[Tone], Hard * BellShares[Tone]);
				}
			}
			if (Bell.Level[0] + Bell.Level[1] < 0.0004f)
			{
				continue;
			}
			for (int32 Tone = 0; Tone < NumTones; ++Tone)
			{
				Bell.Phase[Tone] = FMath::Frac(Bell.Phase[Tone] + Bell.Pitch * BellTones[Tone] * Step);
				Level += FMath::Sin(Bell.Phase[Tone] * UE_TWO_PI) * Bell.Level[Tone];
				Bell.Level[Tone] *= Fade[Tone];
			}
		}
		Loudest = FMath::Max(Loudest, FMath::Abs(Level));
		const int16 Sample = static_cast<int16>(FMath::Clamp(Level * 0.16f * Volume * Volume, -1.f, 1.f) * 32000.f);
		Bytes.Add(static_cast<uint8>(Sample & 0xff));
		Bytes.Add(static_cast<uint8>((Sample >> 8) & 0xff));
	}
	Loud = Loudest;
}

// ---- Herds ----

AHerds::AHerds()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Bells = CreateDefaultSubobject<UBellSoundComponent>(TEXT("Bells"));
}

void AHerds::Setup(AIslandMap* InMap)
{
	Map = InMap;
}

bool AHerds::FindMeadow(const FIntPoint& Square, FHerd& Out) const
{
	Meadows::FHerdPlace Place;
	if (!Meadows::FindHerd(Map->GetData(), Square.X, Square.Y, Place))
	{
		return false;
	}
	Out.Square = Square;
	Out.Middle = FVector(Place.X, Place.Y, 0.0);
	Out.Wanted = Place.Num;
	Out.bGoats = Place.bGoats;
	return true;
}

void AHerds::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	if (!Map || !Map->IsLoaded() || !Pawn)
	{
		return;
	}
	const FVector Viewer = Map->MapPosition(Pawn->GetActorLocation());

	// ---- Those far behind go home ----
	const bool bNone = CVarHerds.GetValueOnGameThread() == 0;
	for (int32 Index = Herds.Num() - 1; Index >= 0; --Index)
	{
		if (bNone || FVector::Dist2D(Herds[Index].Middle, Viewer) > HerdForget)
		{
			for (const TWeakObjectPtr<ACow>& Animal : Herds[Index].Animals)
			{
				if (ACow* Cow = Animal.Get())
				{
					Cow->Destroy();
				}
			}
			Herds.RemoveAt(Index);
		}
	}

	// ---- One animal after the other ----
	Pause -= DeltaSeconds;
	if (Pause <= 0.f && !bNone)
	{
		Pause = 0.1f;
		FHerd* Waiting = Herds.FindByPredicate([](const FHerd& Herd) { return Herd.Animals.Num() < Herd.Wanted && Herd.Tries < 60; });
		if (Waiting)
		{
			AddAnimal(*Waiting);
		}
		else if (Herds.Num() < MaxHerds)
		{
			const double Border = Map->GetData().Border;
			const FIntPoint Middle(FMath::FloorToInt32((Viewer.X + Border) / Meadows::Square), FMath::FloorToInt32((Viewer.Y + Border) / Meadows::Square));
			for (int32 Number = 0; Number < 25; ++Number)
			{
				const FIntPoint Square(Middle.X + Number % 5 - 2, Middle.Y + Number / 5 - 2);
				if (Empty.Contains(Square) || Herds.ContainsByPredicate([&Square](const FHerd& Herd) { return Herd.Square == Square; }))
				{
					continue;
				}
				FHerd Herd;
				if (!FindMeadow(Square, Herd))
				{
					Empty.Add(Square);
				}
				else if (FVector::Dist2D(Herd.Middle, Viewer) < HerdSight)
				{
					Herds.Add(Herd);
					break;
				}
			}
		}
	}

	// ---- Bells of the nearest herd ----
	BellPause -= DeltaSeconds;
	if (BellPause <= 0.f)
	{
		BellPause = 0.25f;
		const FHerd* Nearest = nullptr;
		for (const FHerd& Herd : Herds)
		{
			Nearest = !Nearest || FVector::Dist2D(Herd.Middle, Viewer) < FVector::Dist2D(Nearest->Middle, Viewer) ? &Herd : Nearest;
		}
		TArray<float> Swings;
		FVector Middle = FVector::ZeroVector;
		if (Nearest)
		{
			for (const TWeakObjectPtr<ACow>& Animal : Nearest->Animals)
			{
				if (const ACow* Cow = Animal.Get())
				{
					Middle = (Middle * Swings.Num() + Cow->GetMiddle()) / (Swings.Num() + 1);
					Swings.Add(Cow->GetBell());
				}
			}
		}
		if (Swings.Num() > 0)
		{
			SetActorLocation(Middle);
		}
		Bells->SetHerd(Swings, Nearest && Nearest->bGoats);
	}
}

void AHerds::AddAnimal(FHerd& Herd)
{
	++Herd.Tries;
	// The same place always gets the same animals
	const int32 Seed = Herd.Square.X * 9176 + Herd.Square.Y * 131 + Herd.Tries * 7;
	FRandomStream Dice(Seed);
	const float Angle = Dice.FRandRange(0.f, UE_TWO_PI);
	const float Range = Herd.bGoats ? 12.f : 17.f;
	const float Far = Range * FMath::Sqrt(Dice.FRand());
	FVector Place = Herd.Middle + FVector(FMath::Cos(Angle) * Far, FMath::Sin(Angle) * Far, 0.0);
	if (!Meadows::IsFree(Map->GetData(), Place.X, Place.Y))
	{
		return;
	}
	for (const TWeakObjectPtr<ACow>& Other : Herd.Animals)
	{
		if (Other.IsValid() && FVector::Dist2D(Map->MapPosition(Other->GetActorLocation()), Place) < (Herd.bGoats ? 1.8 : 3.2))
		{
			return;
		}
	}
	Place.Z = Map->GetData().GroundHeight(Place.X, Place.Y);
	const FVector Foot = Map->WorldPosition(Place);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator Turn(0.0, Dice.FRandRange(0.f, 360.f), 0.0);
	ACow* Cow = GetWorld()->SpawnActor<ACow>(ACow::StaticClass(), Foot + FVector(0.0, 0.0, Herd.bGoats ? 35.5 : 71.0), Turn, Params);
	if (!Cow)
	{
		return;
	}
	// One breed for each herd, now and then a stranger among them
	const int32 NumLooks = Herd.bGoats ? 2 : 3;
	const int32 Breed = (Herd.Square.X * 7 + Herd.Square.Y * 13) % NumLooks;
	Cow->Setup(Map, Herd.bGoats, Dice.FRand() < 0.85f ? Breed : Dice.RandRange(0, NumLooks - 1), Herd.Middle, Range, Seed);
	Herd.Animals.Add(Cow);
	if (Herd.Animals.Num() == Herd.Wanted)
	{
		UE_LOG(LogAuto, Log, TEXT("Herd of %d %s at (%.0f, %.0f)"), Herd.Wanted, Herd.bGoats ? TEXT("goats") : TEXT("cows"), Herd.Middle.X, Herd.Middle.Y);
	}
}

void AHerds::Startle(UWorld* World, const FVector& Place)
{
	for (TActorIterator<ACow> It(World); It; ++It)
	{
		if ((It->GetActorLocation() - Place).Size() < 9000.0)
		{
			It->Startle(Place);
		}
	}
}

void AHerds::ReportBlast(UWorld* World, const FVector& Location, float Power, double Radius)
{
	for (TActorIterator<ACow> It(World); It; ++It)
	{
		It->TakeBlast(Location, Power, Radius);
	}
	Startle(World, Location);
}
