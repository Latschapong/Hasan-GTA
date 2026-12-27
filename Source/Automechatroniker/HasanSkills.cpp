// Grand Theft Automechatroniker

#include "HasanSkills.h"
#include "AutoSave.h"
#include "HasanBalance.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanStyle.h"
#include "HasanSwim.h"
#include "HasanVelo.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	const TCHAR* const SkillNames[UHasanSkillsComponent::NumSkills] = { TEXT("Driving"), TEXT("Shooting"), TEXT("Stamina"), TEXT("Lungs"), TEXT("Strength") };
	/** Names in the saved game: do not change them */
	const TCHAR* const SkillKeys[UHasanSkillsComponent::NumSkills] = { TEXT("Skill.Driving"), TEXT("Skill.Shooting"), TEXT("Skill.Stamina"), TEXT("Skill.Lungs"), TEXT("Skill.Strength") };
	const TCHAR* const SkillWords[UHasanSkillsComponent::NumSkills][2] = {
		{ TEXT("Driving: he brakes like somebody with a licence"), TEXT("Driving: even the Migros car park is no longer safe") },
		{ TEXT("Shooting: calmer hands"), TEXT("Shooting: he hits what he looks at. He looks at a lot") },
		{ TEXT("Stamina: he can run further before his lungs file a complaint"), TEXT("Stamina: the bus stop holds no more fear for him") },
		{ TEXT("Lungs: more air under water"), TEXT("Lungs: the fish are getting used to him") },
		{ TEXT("Strength: his punches have got heavier"), TEXT("Strength: the hoodie is getting tight. In the good places") } };

	/** A beginner learns everything there is in about so many metres and seconds */
	constexpr float DriveToLearn = 60000.f;
	constexpr float RunToLearn = 1500.f;
	constexpr float DiveToLearn = 420.f;
}

UHasanSkillsComponent::UHasanSkillsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

const TCHAR* UHasanSkillsComponent::GetName(ESkill Skill)
{
	return SkillNames[static_cast<int32>(Skill)];
}

void UHasanSkillsComponent::CountFor(const UWorld* World, EHasanCount What, double Much)
{
	for (TActorIterator<AHasanCharacter> It(World); It; ++It)
	{
		It->Skills->Count(What, Much);
		return;
	}
}

void UHasanSkillsComponent::BeginPlay()
{
	Super::BeginPlay();
	Hasan = CastChecked<AHasanCharacter>(GetOwner());

	const TWeakObjectPtr<UHasanSkillsComponent> Self(this);
	AutoSaves::AddPart(TEXT("Skills"),
		[Self](UAutoSaveGame& Game)
		{
			if (Self.IsValid())
			{
				for (int32 Index = 0; Index < NumSkills; ++Index)
				{
					Game.Numbers.Add(SkillKeys[Index], Self->Skills[Index]);
				}
				for (int32 Index = 0; Index < NumCounts; ++Index)
				{
					Game.Numbers.Add(*FString::Printf(TEXT("Count.%d"), Index), Self->Counts[Index]);
				}
			}
		},
		[Self](const UAutoSaveGame& Game)
		{
			if (Self.IsValid())
			{
				for (int32 Index = 0; Index < NumSkills; ++Index)
				{
					Self->Skills[Index] = FMath::Clamp(static_cast<float>(Game.Numbers.FindRef(SkillKeys[Index])), 0.f, 1.f);
					Self->Told[Index] = FMath::FloorToInt32(Self->Skills[Index] * 10.f);
				}
				for (int32 Index = 0; Index < NumCounts; ++Index)
				{
					Self->Counts[Index] = Game.Numbers.FindRef(*FString::Printf(TEXT("Count.%d"), Index));
				}
				Self->LastCash = -1;
				Self->Hasan->Style->Refresh(); // his arms
			}
		});
}

void UHasanSkillsComponent::Practise(ESkill Skill, float Amount)
{
	const int32 Index = static_cast<int32>(Skill);
	// The first steps are easy. Nobody ever knows everything, but he comes close
	Skills[Index] = FMath::Clamp(Skills[Index] + Amount * (1.05f - Skills[Index]), 0.f, 1.f);
	const int32 Step = FMath::FloorToInt32(Skills[Index] * 10.f);
	if (Step <= Told[Index])
	{
		return;
	}
	Told[Index] = Step;
	if (Hasan)
	{
		if (Step % 2 == 0)
		{
			Hasan->Weapons->Say(SkillWords[Index][Step >= 6 ? 1 : 0]);
		}
		if (Skill == ESkill::Strength)
		{
			Hasan->Style->Refresh();
		}
	}
}

void UHasanSkillsComponent::Measure(float DeltaTime)
{
	const AHasanCar* Car = Hasan->GetCar();
	if (Car && Car->IsDrivenBy(Hasan.Get()))
	{
		const double Speed = Car->GetVelocity().Size();
		const double Metres = 0.01 * Speed * DeltaTime;
		Count(EHasanCount::MetresDriven, Metres);
		NoteBest(EHasanCount::TopSpeed, 0.036 * Speed);
		// Only whoever does not hit everything learns something. A crash is a jump in the speed
		CleanTime = LastSpeed - Speed > 260.0 ? -8.f : CleanTime + DeltaTime;
		LastSpeed = Speed;
		if (!Car->IsRidingAlong() && Speed > 900.0 && CleanTime > 0.f)
		{
			Practise(ESkill::Driving, static_cast<float>(Metres) / DriveToLearn * (Speed > 2200.0 ? 1.6f : 1.f));
		}
		return;
	}
	LastSpeed = 0.0;
	if (!Hasan->GetController())
	{
		return;
	}
	const double Metres = 0.01 * Hasan->GetVelocity().Size2D() * DeltaTime;
	if (Hasan->Swim->IsSwimming())
	{
		Count(EHasanCount::MetresSwum, Metres);
		Practise(ESkill::Stamina, static_cast<float>(Metres) / RunToLearn);
		if (Hasan->Swim->GetAir() < 0.999f && Hasan->Swim->IsDiving())
		{
			Practise(ESkill::Lungs, DeltaTime / DiveToLearn);
		}
	}
	else if (Hasan->GetCharacterMovement()->IsMovingOnGround() && !Hasan->Balance->IsFallen() && !Hasan->Velo->IsRiding())
	{
		Count(EHasanCount::MetresWalked, Metres);
		if (Hasan->IsSprinting() && Hasan->GetVelocity().Size2D() > 400.0)
		{
			Practise(ESkill::Stamina, static_cast<float>(Metres) / RunToLearn);
		}
	}
}

void UHasanSkillsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Hasan)
	{
		return;
	}
	Measure(DeltaTime);

	const bool bFallen = Hasan->Balance->IsFallen();
	if (bFallen && !bWasFallen)
	{
		Count(EHasanCount::Falls);
	}
	bWasFallen = bFallen;
	const bool bDown = Hasan->GetDownTime() >= 0.f;
	if (bDown && !bWasDown)
	{
		Count(Hasan->WasArrested() ? EHasanCount::Arrests : EHasanCount::Knockouts);
	}
	bWasDown = bDown;
	const int32 Cash = Hasan->Wallet->GetCash() + Hasan->Wallet->GetAccount();
	if (LastCash >= 0 && Cash > LastCash)
	{
		Count(EHasanCount::CashEarned, Cash - LastCash);
	}
	LastCash = Cash;
}
