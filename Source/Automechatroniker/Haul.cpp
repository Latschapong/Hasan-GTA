// Grand Theft Automechatroniker

#include "Haul.h"
#include "AutoSave.h"
#include "GunSounds.h"
#include "HasanBodyComponent.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanHealth.h"
#include "HasanMelee.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "Loot.h"

#include "EngineUtils.h"

namespace
{
	/** Below the thing, on the standing model: where his hands are (cm) */
	const FVector HaulHands(29.0, 0.0, 85.0);
	constexpr float HaulIntoSeconds = 0.7f;
	constexpr double HaulCarReach = 165.0;
	/** What is left of it after a fall */
	constexpr float HaulBroken = 0.35f;
}

UHaulComponent::UHaulComponent(const FObjectInitializer& Initializer)
	: Super(Initializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetVisibility(false);
}

void UHaulComponent::BeginPlay()
{
	Super::BeginPlay();
	Hasan = Cast<AHasanCharacter>(GetOwner());
	if (!Hasan)
	{
		return;
	}
	AddTickPrerequisiteComponent(Hasan->Body);

	const TWeakObjectPtr<UHaulComponent> Self(this);
	AutoSaves::AddPart(TEXT("Haul"),
		[Self](UAutoSaveGame& Game)
		{
			// Only his own car is still there tomorrow
			int32 Number = 0;
			for (int32 Index = 0; Self.IsValid() && Index < Self->Stowed.Num(); ++Index)
			{
				const FStowed& Each = Self->Stowed[Index];
				if (Each.Car.IsValid() && Each.Car->IsOwnedByHasan())
				{
					Game.Numbers.Add(FString::Printf(TEXT("Haul.Kind%d"), Number), Each.Kind);
					Game.Numbers.Add(FString::Printf(TEXT("Haul.Francs%d"), Number), Each.Francs);
					++Number;
				}
			}
			Game.Numbers.Add(TEXT("Haul.Num"), Number);
		},
		[Self](const UAutoSaveGame& Game)
		{
			if (!Self.IsValid())
			{
				return;
			}
			Self->Forget();
			Self->Stowed.Reset();
			AHasanCar* His = nullptr;
			for (TActorIterator<AHasanCar> It(Self->GetWorld()); It && !His; ++It)
			{
				His = It->IsOwnedByHasan() ? *It : nullptr;
			}
			const int32 Number = FMath::Clamp(FMath::RoundToInt32(Game.Numbers.FindRef(TEXT("Haul.Num"))), 0, MostPerCar);
			for (int32 Index = 0; His && Index < Number; ++Index)
			{
				FStowed Each;
				Each.Kind = FMath::Clamp(FMath::RoundToInt32(Game.Numbers.FindRef(FString::Printf(TEXT("Haul.Kind%d"), Index))), 0, static_cast<int32>(ELoot::Num) - 1);
				Each.Francs = FMath::RoundToInt32(Game.Numbers.FindRef(FString::Printf(TEXT("Haul.Francs%d"), Index)));
				Each.Car = His;
				Self->Stowed.Add(Each);
			}
		});
}

bool UHaulComponent::HasFreeHands() const
{
	return Hasan && !IsCarrying() && !Hasan->Melee->IsCarrying() && !Hasan->Melee->IsHolding() && !Hasan->Melee->HasThing() && !Hasan->Body->IsBusyWithCar() && !Hasan->Body->IsTumbling();
}

void UHaulComponent::Take(ELoot Kind, int32 Francs)
{
	if (!HasFreeHands())
	{
		return;
	}
	Carried = static_cast<int32>(Kind);
	Worth = Francs;
	Held = 0.f;
	Into = nullptr;
	ALoot::Build(this, Kind);
	Hasan->Weapons->Say(*FString::Printf(TEXT("The %s, %s. Bring it to the car"), ALoot::GetInfo(Kind).Name, *UHasanWalletComponent::ToText(Francs)));
}

void UHaulComponent::Forget()
{
	Carried = -1;
	Worth = 0;
	Into = nullptr;
	SetVisibility(false);
}

AHasanCar* UHaulComponent::FindCar() const
{
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		// Also one that he has only borrowed
		if (It->HasKey() && !It->IsWrecked() && !It->HasDriver() && FMath::Abs(It->GetSpeedKmh()) < 2.f && (It->GetTrunkPlace() - Hasan->GetActorLocation()).Size2D() < HaulCarReach)
		{
			return *It;
		}
	}
	return nullptr;
}

int32 UHaulComponent::CountIn(const AHasanCar& Car) const
{
	int32 Number = 0;
	for (const FStowed& Each : Stowed)
	{
		Number += Each.Car.Get() == &Car ? 1 : 0;
	}
	return Number;
}

const TCHAR* UHaulComponent::GetHint() const
{
	if (!IsCarrying() || Into.IsValid())
	{
		return nullptr;
	}
	const AHasanCar* Car = FindCar();
	return !Car ? TEXT("E / D-pad right: put it down") : CountIn(*Car) >= MostPerCar ? TEXT("The car is full") : TEXT("E / D-pad right: into the car");
}

void UHaulComponent::PutDown()
{
	if (!IsCarrying() || Into.IsValid())
	{
		return;
	}
	AHasanCar* Car = FindCar();
	if (Car && CountIn(*Car) < MostPerCar)
	{
		Into = Car;
		IntoTime = 0.f;
		Car->OpenTrunk(true);
		return;
	}
	const FVector Ahead = Hasan->GetActorLocation() + Hasan->GetActorForwardVector() * 55.0;
	ALoot::PutDown(GetWorld(), static_cast<ELoot>(Carried), Ahead, static_cast<float>(Hasan->GetActorRotation().Yaw), Worth);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitWood, Ahead, 0.25f);
	Forget();
}

void UHaulComponent::Drop()
{
	if (!IsCarrying())
	{
		return;
	}
	const FVector Ahead = Hasan->GetActorLocation() + Hasan->GetActorForwardVector() * 45.0;
	ALoot::PutDown(GetWorld(), static_cast<ELoot>(Carried), Ahead, static_cast<float>(Hasan->GetActorRotation().Yaw) + 25.f, FMath::RoundToInt32(HaulBroken * Worth));
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitGlass, Ahead, 0.8f);
	Hasan->Weapons->Say(TEXT("That was in one piece a moment ago"));
	Forget();
}

int32 UHaulComponent::GetValueNear(const FVector& Place, int32& OutNumber) const
{
	OutNumber = IsCarrying() ? 1 : 0;
	int32 Francs = IsCarrying() ? Worth : 0;
	for (const FStowed& Each : Stowed)
	{
		if (Each.Car.IsValid() && (Each.Car->GetActorLocation() - Place).Size2D() < 1500.0)
		{
			++OutNumber;
			Francs += Each.Francs;
		}
	}
	return Francs;
}

void UHaulComponent::RemoveNear(const FVector& Place)
{
	Forget();
	Stowed.RemoveAll([&Place](const FStowed& Each) { return Each.Car.IsValid() && (Each.Car->GetActorLocation() - Place).Size2D() < 1500.0; });
}

void UHaulComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Hasan)
	{
		return;
	}
	// A car that is gone or burnt out takes everything with it
	Stowed.RemoveAll([](const FStowed& Each) { return !Each.Car.IsValid() || Each.Car->IsWrecked(); });
	if (!IsCarrying())
	{
		return;
	}
	if (Hasan->GetDownTime() >= 0.f || Hasan->Body->IsTumbling() || Hasan->Health->GetPain() > 0.75f)
	{
		Drop();
		return;
	}
	if (Hasan->Body->IsBusyWithCar() || Hasan->HasSurrendered())
	{
		Into = nullptr;
		PutDown();
		// It has to stay outside, also if he stands right behind the car
		Into = nullptr;
		if (IsCarrying())
		{
			ALoot::PutDown(GetWorld(), static_cast<ELoot>(Carried), Hasan->GetActorLocation(), static_cast<float>(Hasan->GetActorRotation().Yaw), Worth);
			Forget();
		}
		return;
	}

	SetVisibility(Hasan->Body->IsVisible());
	Held += DeltaTime;
	const double Low = ALoot::GetInfo(static_cast<ELoot>(Carried)).Low;
	const FTransform& Chest = Hasan->Body->GetChestMove();
	const float Lifted = FMath::SmoothStep(0.f, 1.f, Held / 0.35f);
	const FVector Place = Chest.TransformPosition(HaulHands + FVector(0.0, 0.0, Low - 30.0 * (1.f - Lifted)));
	const FQuat Turned = FQuat::Slerp(FQuat::Identity, Chest.GetRotation(), 0.6);
	SetRelativeLocationAndRotation(Place, Turned);

	if (AHasanCar* Car = Into.Get())
	{
		IntoTime += DeltaTime;
		const float Part = FMath::Clamp(IntoTime / HaulIntoSeconds, 0.f, 1.f);
		const FVector Goal = Car->GetActorTransform().TransformPosition(FVector(-175.0, 0.0, 20.0));
		const FVector Now = GetComponentLocation();
		SetWorldLocation(FMath::Lerp(Now, Goal, static_cast<double>(FMath::SmoothStep(0.f, 1.f, Part))) + FVector(0.0, 0.0, 26.0 * FMath::Sin(UE_PI * Part)));
		if (Part >= 1.f)
		{
			Car->OpenTrunk(false);
			FStowed In;
			In.Kind = Carried;
			In.Francs = Worth;
			In.Car = Car;
			Stowed.Add(In);
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Thud, Goal, 0.35f);
			Hasan->Weapons->Say(TEXT("It is in the car. Edi pays for such things"));
			Forget();
		}
	}
}
