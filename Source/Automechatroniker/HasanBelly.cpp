// Grand Theft Automechatroniker

#include "HasanBelly.h"
#include "AutoModel.h"
#include "AutoSave.h"
#include "GameClock.h"
#include "GunSounds.h"
#include "HasanBodyComponent.h"
#include "HasanCharacter.h"
#include "HasanDrunk.h"
#include "HasanHealth.h"
#include "HasanInstinct.h"
#include "HasanMelee.h"
#include "HasanPhone.h"
#include "HasanSkills.h"
#include "HasanStyle.h"
#include "HasanWeapons.h"
#include "Haul.h"
#include "PersonActing.h"

#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/FoodCup.inl"
#include "ModelData/FoodDurum.inl"
#include "ModelData/FoodFries.inl"
#include "ModelData/FoodKebab.inl"

namespace
{
	constexpr int32 MealBites = 6;
	constexpr int32 DrinkBites = 3;
	/** Hours until a full stomach is empty again */
	constexpr float StomachHours = 7.f;
	/** What one day takes off his belly, and one second of sprinting */
	constexpr float DietPerDay = 0.1f;
	constexpr float DietPerSprint = 1.f / 700.f;

	struct FBellyWord
	{
		float From;
		EContact Who;
		const TCHAR* Text;
	};
	/** In this order, each of them once. Whoever gets thin in between hears it again */
	const FBellyWord BellyWords[] = {
		{ 0.3f, EContact::Mama, TEXT("I saw the photo. Finally! A little belly! Now you look like a man with a job. Papa cried a bit.") },
		{ 0.55f, EContact::Kevin, TEXT("Brüetsch. Heidi hät di hüt nöd erchännt. Und Heidi isch e Geiss, die erchännt ALLES.") },
		{ 0.85f, EContact::Mama, TEXT("Zemi, I say this with love: you may stop now. The chair called. It is afraid.") } };

	const FAutoModel& GetFoodModel(EFood Food)
	{
		switch (Food)
		{
		case EFood::Kebab: return AutoData_FoodKebab::Model;
		case EFood::Durum: return AutoData_FoodDurum::Model;
		case EFood::Fries: return AutoData_FoodFries::Model;
		default: return AutoData_FoodCup::Model;
		}
	}
}

UHasanBellyComponent::UHasanBellyComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork; // the hand has moved by then
}

void UHasanBellyComponent::BeginPlay()
{
	Super::BeginPlay();
	Hasan = CastChecked<AHasanCharacter>(GetOwner());
	Food = NewObject<UProceduralMeshComponent>(Hasan);
	Food->SetupAttachment(Hasan->Body);
	Food->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Food->SetVisibility(false);
	Food->RegisterComponent();

	const TWeakObjectPtr<UHasanBellyComponent> Self(this);
	AutoSaves::AddPart(TEXT("Belly"),
		[Self](UAutoSaveGame& Game)
		{
			if (Self.IsValid())
			{
				Game.Numbers.Add(TEXT("Belly.Size"), Self->Belly);
				Game.Numbers.Add(TEXT("Belly.Stomach"), Self->Stomach);
				Game.Numbers.Add(TEXT("Belly.Heard"), Self->NumHeard);
			}
		},
		[Self](const UAutoSaveGame& Game)
		{
			if (Self.IsValid())
			{
				Self->Belly = FMath::Clamp(static_cast<float>(Game.Numbers.FindRef(TEXT("Belly.Size"))), 0.f, 1.f);
				Self->Stomach = FMath::Clamp(static_cast<float>(Game.Numbers.FindRef(TEXT("Belly.Stomach"))), 0.f, 1.f);
				Self->NumHeard = FMath::RoundToInt32(Game.Numbers.FindRef(TEXT("Belly.Heard")));
				Self->LastHour = -1.0;
			}
		});
}

// ---------------------------------------------------------------------------------------------
// Bite by bite
// ---------------------------------------------------------------------------------------------

void UHasanBellyComponent::Eat(const FMeal& NewMeal)
{
	if (!Hasan)
	{
		return;
	}
	Meal = NewMeal;
	BitesLeft = Meal.Food == EFood::Drink ? DrinkBites : MealBites;
	bAtMouth = true; // not before he has had it down once
	AutoModels::Build(Food, GetFoodModel(Meal.Food));
	Food->SetRelativeScale3D(FVector::OneVector);
}

void UHasanBellyComponent::Drop()
{
	if (!IsEating())
	{
		return;
	}
	BitesLeft = 0;
	Food->SetVisibility(false);
	Hasan->Weapons->Say(Meal.Food == EFood::Drink ? TEXT("The rest is for the pigeons") : TEXT("There goes the rest. The pigeons say thank you"));
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Splat, Hasan->GetActorLocation() - FVector(0.0, 0.0, 80.0), 0.25f);
}

bool UHasanBellyComponent::IsChewing() const
{
	const bool bDoor = Hasan->Body->IsBusyWithCar() && !Hasan->Body->IsSitting();
	return IsEating() && !bDoor && !Hasan->IsFrozen() && !Hasan->Phone->IsOpen() && !Hasan->Weapons->IsShootingFromCar();
}

void UHasanBellyComponent::Bite()
{
	const float All = Meal.Food == EFood::Drink ? DrinkBites : MealBites;
	--BitesLeft;
	Hasan->Health->Feed(Meal.Health / All);
	AddFood(Meal.Fat / All, Meal.Size / All);
	if (Meal.Beers > 0.f)
	{
		Hasan->Drunk->Drink(Meal.Beers / All);
	}
	else if (Meal.Food == EFood::Drink)
	{
		Hasan->Health->UseStamina(-100.f / All);
	}
	if (Meal.Food != EFood::Drink)
	{
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Bite, Hasan->Body->GetRightPalm(), 0.6f);
	}
	const double Left = BitesLeft / static_cast<double>(All);
	Food->SetRelativeScale3D(Meal.Food == EFood::Drink ? FVector::OneVector : Meal.Food == EFood::Durum ? FVector(1.0, 1.0, 0.5 + 0.5 * Left) : FVector(0.9 + 0.1 * Left, 0.55 + 0.45 * Left, 0.7 + 0.3 * Left));
	if (BitesLeft > 0)
	{
		return;
	}
	Food->SetVisibility(false);
	if (Meal.Food != EFood::Drink)
	{
		Hasan->Skills->Count(EHasanCount::Kebabs);
	}
	else if (Meal.Beers > 0.f)
	{
		Hasan->Skills->Count(EHasanCount::Beers);
	}
	if (Meal.bHot)
	{
		Hasan->Instinct->Fill();
		Hasan->Weapons->Say(TEXT("He can hear colours now"));
	}
	else if (IsFull())
	{
		Hasan->Weapons->Say(TEXT("Uff. The top button is open"));
	}
}

void UHasanBellyComponent::AddFood(float Fat, float Size)
{
	Belly = FMath::Min(1.f, Belly + Fat);
	Stomach = FMath::Min(1.f, Stomach + Size);
}

// ---------------------------------------------------------------------------------------------
// And afterwards
// ---------------------------------------------------------------------------------------------

void UHasanBellyComponent::Digest(float DeltaTime)
{
	const double Hour = GameClock::GetHour(GetWorld());
	if (LastHour >= 0.0)
	{
		const float Passed = static_cast<float>(FMath::Fmod(Hour - LastHour + 24.0, 24.0));
		Stomach = FMath::Max(0.f, Stomach - Passed / StomachHours);
		Belly = FMath::Max(0.f, Belly - DietPerDay * Passed / 24.f);
	}
	LastHour = Hour;
	if (Hasan->GetController() && !Hasan->Body->IsSitting() && Hasan->GetVelocity().Size2D() > 480.0 && Hasan->GetDownTime() < 0.f)
	{
		Belly = FMath::Max(0.f, Belly - DietPerSprint * DeltaTime);
	}
}

void UHasanBellyComponent::HearOthers()
{
	constexpr int32 NumWords = static_cast<int32>(UE_ARRAY_COUNT(BellyWords));
	if (NumHeard > 0 && Belly < BellyWords[FMath::Min(NumHeard, NumWords) - 1].From - 0.2f)
	{
		--NumHeard;
	}
	else if (NumHeard < NumWords && Belly >= BellyWords[NumHeard].From && !IsEating() && !Hasan->IsFrozen())
	{
		Hasan->Phone->Bring(BellyWords[NumHeard].Who, BellyWords[NumHeard].Text);
		++NumHeard;
	}
}

void UHasanBellyComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Hasan)
	{
		return;
	}
	Digest(DeltaTime);
	HearOthers();
	if (FMath::Abs(Belly - ShownBelly) > 0.02f || (Belly <= 0.f && ShownBelly > 0.f))
	{
		ShownBelly = Belly;
		Hasan->Style->Refresh();
	}
	if (!IsEating())
	{
		return;
	}
	if (Hasan->GetDownTime() >= 0.f || Hasan->IsHelpless() || Hasan->IsRolling() || Hasan->IsClimbing() || Hasan->Haul->IsCarrying() || Hasan->Melee->IsCarrying() || Hasan->GetOpenTrunk())
	{
		Drop();
		return;
	}
	const bool bChews = IsChewing() && Hasan->Body->Acting->GetAct() == EPersonAct::Eat;
	Food->SetVisibility(bChews);
	if (!bChews)
	{
		return;
	}
	// ---- It stands in his fist, and tips over at his mouth ----
	const double Up = FPersonActing::GetMouthPart(Hasan->Body->Acting->GetActTime());
	const FVector Palm = Hasan->Body->GetComponentTransform().InverseTransformPosition(Hasan->Body->GetRightPalm());
	Food->SetRelativeLocationAndRotation(Palm + FVector(1.5, 0.0, 3.0), FRotator(50.0 * Up, 41.0 * Up, 0.0));
	const bool bNow = Up > 0.9;
	if (bNow && !bAtMouth)
	{
		Bite();
	}
	bAtMouth = bNow;
}
