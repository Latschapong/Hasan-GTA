// Grand Theft Automechatroniker

#include "HasanDrunk.h"
#include "AutoSave.h"
#include "GameClock.h"
#include "GunSounds.h"
#include "HasanBalance.h"
#include "HasanBodyComponent.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanSkills.h"
#include "HasanSwim.h"
#include "HasanWeapons.h"
#include "Police.h"
#include "StreetPeople.h"

#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	/** From so many beers on one sees it, and more than so many make no difference */
	constexpr float DrunkFrom = 1.6f;
	constexpr float DrunkMost = 7.f;
	/** Beers that his liver manages in one hour of the game */
	constexpr float LiverPerHour = 1.1f;
	/** Kerbs are between these heights (cm) */
	constexpr double KerbLow = 6.0;
	constexpr double KerbHigh = 34.0;

	const TCHAR* const DrunkThoughts[] = {
		TEXT("I'm not drunk. The pavement is."),
		TEXT("Hey. HEY. Street lamp. You're my best friend."),
		TEXT("If I walk slowly, nobody notices."),
		TEXT("Papa would be so proud. Papa would be so angry. Papa is two people."),
		TEXT("Who put this kerb here? Whose is it?"),
		TEXT("I'll write to her. No. Yes. No. I'll write to Mr Bünzli.") };
	const TCHAR* const StumbleThoughts[] = {
		TEXT("It came out of nowhere!"),
		TEXT("Everybody saw that. Everybody."),
		TEXT("I meant to do that.") };
}

UHasanDrunkComponent::UHasanDrunkComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UHasanDrunkComponent::BeginPlay()
{
	Super::BeginPlay();
	Hasan = CastChecked<AHasanCharacter>(GetOwner());
	const TWeakObjectPtr<UHasanDrunkComponent> Self(this);
	AutoSaves::AddPart(TEXT("Drunk"),
		[Self](UAutoSaveGame& Game)
		{
			if (Self.IsValid())
			{
				Game.Numbers.Add(TEXT("Drunk.Beers"), Self->Beers + Self->Swallowed);
			}
		},
		[Self](const UAutoSaveGame& Game)
		{
			if (Self.IsValid())
			{
				Self->Beers = FMath::Clamp(static_cast<float>(Game.Numbers.FindRef(TEXT("Drunk.Beers"))), 0.f, DrunkMost);
				Self->Swallowed = 0.f;
				Self->LastHour = -1.0;
			}
		});
}

void UHasanDrunkComponent::Drink(float NumBeers)
{
	const float Before = Beers + Swallowed;
	Swallowed = FMath::Min(Swallowed + NumBeers, DrunkMost + 1.f - Beers);
	const float After = Beers + Swallowed;
	if (Before < DrunkFrom && After >= DrunkFrom)
	{
		Hasan->Weapons->Say(TEXT("Warm in the stomach. Everybody is so nice today"));
	}
	else if (Before < 4.f && After >= 4.f)
	{
		Hasan->Weapons->Say(TEXT("That was the one that was too many"));
	}
}

FVector UHasanDrunkComponent::BendWay(const FVector& Stick) const
{
	if (Level <= 0.01f || Stick.IsNearlyZero())
	{
		return Stick;
	}
	// Three slow waves that never fit together: he does not know the way either
	const float Turn = Level * (24.f * FMath::Sin(Time * 0.83f) + 17.f * FMath::Sin(Time * 1.47f + 1.3f) + 9.f * FMath::Sin(Time * 2.9f + 0.4f));
	return Stick.RotateAngleAxis(Turn, FVector::UpVector) * (1.0 - 0.18 * Level);
}

float UHasanDrunkComponent::GetSteerError() const
{
	return Level * (0.23f * FMath::Sin(Time * 0.9f) + 0.15f * FMath::Sin(Time * 1.7f + 2.f) + 0.08f * FMath::Sin(Time * 3.3f));
}

FRotator UHasanDrunkComponent::GetSway(float Much) const
{
	const float Big = Much * Level;
	return FRotator(2.4f * Big * FMath::Sin(Time * 0.71f + 0.9f), 2.f * Big * FMath::Sin(Time * 0.57f), 6.5f * Big * FMath::Sin(Time * 0.94f + 0.3f));
}

void UHasanDrunkComponent::WatchFeet(float DeltaTime)
{
	const double Height = Hasan->GetActorLocation().Z;
	const bool bWalks = Hasan->GetController() && Hasan->GetCharacterMovement()->IsMovingOnGround() && !Hasan->Balance->IsBusy() && !Hasan->IsHelpless();
	if (!bWalks)
	{
		LastHeight = Height;
		Climbed = 0.0;
		return;
	}
	// What he has gone up or down within about a fifth of a second. A slope is slower than that
	Climbed = Climbed * FMath::Exp(-7.0 * DeltaTime) + Height - LastHeight;
	LastHeight = Height;
	const FVector Going = Hasan->GetVelocity();
	const double Step = FMath::Abs(Climbed);
	if (StumblePause > 0.f || Level < 0.25f || Step < KerbLow || Step > KerbHigh || Going.Size2D() < 90.0)
	{
		return;
	}
	StumblePause = 1.5f;
	Climbed = 0.0;
	const bool bRuns = Going.Size2D() > 330.0;
	if (FMath::FRand() > 0.25f + 0.65f * Level + (bRuns ? 0.2f : 0.f))
	{
		return; // this one he has seen
	}
	StumblePause = 6.f;
	const FVector Ahead = Going.GetSafeNormal2D();
	if (bRuns || FMath::FRand() < 0.55f * Level)
	{
		Hasan->Balance->Fall(Ahead * FMath::Max(260.0, Going.Size2D()) + FVector(0.0, 0.0, 60.0));
	}
	else
	{
		Hasan->Balance->Push(Ahead * 190.0);
	}
	Hasan->Weapons->Say(StumbleThoughts[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(StumbleThoughts)) - 1)]);
}

void UHasanDrunkComponent::WatchRoad(float DeltaTime)
{
	const AHasanCar* Car = Hasan->GetCar();
	if (Level < 0.3f || !Car || !Car->IsDrivenBy(Hasan.Get()) || Car->IsRidingAlong() || Car->GetVelocity().Size() < 700.0)
	{
		return;
	}
	SeenPause -= DeltaTime;
	if (SeenPause > 0.f)
	{
		return;
	}
	SeenPause = FMath::FRandRange(9.f, 18.f);
	if (APolice* Police = APolice::Get(GetWorld()))
	{
		Police->NoteCrime(ECrime::Drunk, Car->GetActorLocation(), nullptr);
	}
}

void UHasanDrunkComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Hasan)
	{
		return;
	}
	const double Hour = GameClock::GetHour(GetWorld());
	if (LastHour >= 0.0)
	{
		Beers = FMath::Max(0.f, Beers - LiverPerHour * static_cast<float>(FMath::Fmod(Hour - LastHour + 24.0, 24.0)));
	}
	LastHour = Hour;
	const float Now = FMath::Min(Swallowed, 0.12f * DeltaTime);
	Swallowed -= Now;
	Beers += Now;
	if (Hasan->GetDownTime() >= 0.f)
	{
		Beers = Swallowed = 0.f; // a cold floor helps
	}
	Level = FMath::FInterpTo(Level, FMath::Clamp((Beers - DrunkFrom) / (DrunkMost - DrunkFrom - 1.f), 0.f, 1.f), DeltaTime, 1.2f);
	StumblePause = FMath::Max(0.f, StumblePause - DeltaTime);
	Hasan->Body->SetSway(Level < 0.01f ? 0.f : Level, Time);
	if (Level < 0.01f)
	{
		Time = 0.f;
		LastHeight = Hasan->GetActorLocation().Z;
		return;
	}
	Time += DeltaTime;
	WatchFeet(DeltaTime);
	WatchRoad(DeltaTime);
	TalkPause -= DeltaTime;
	if (TalkPause <= 0.f && Level > 0.2f && !Hasan->IsFrozen() && !Hasan->Balance->IsBusy())
	{
		TalkPause = FMath::FRandRange(22.f, 45.f);
		Hasan->Weapons->Say(DrunkThoughts[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(DrunkThoughts)) - 1)]);
	}
}
