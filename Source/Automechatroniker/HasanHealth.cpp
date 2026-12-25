// Grand Theft Automechatroniker

#include "HasanHealth.h"
#include "Automechatroniker.h"

namespace
{
	/** After this many seconds without pain he recovers, this fast (per second), up to here */
	constexpr float RestBeforeHealing = 7.f;
	constexpr float HealingSpeed = 5.f;
	constexpr float HealsUpTo = 50.f;

	/** A full bar is enough for this many seconds of sprinting, and it takes this long to fill up again */
	constexpr float SprintSeconds = 18.f;
	constexpr float RecoverSeconds = 9.f;
	constexpr float RestBeforeRecovery = 0.8f;
	/** After running himself empty he sprints again from here on */
	constexpr float FreshAgain = 30.f;
}

UHasanHealthComponent::UHasanHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UHasanHealthComponent::Hurt(float Damage, float VestTakes)
{
	if (Damage <= 0.f || SafeTime > 0.f || IsDown())
	{
		return;
	}
	if (Vest > 0.f && VestTakes > 0.f)
	{
		const float Taken = FMath::Min(Vest, Damage * VestTakes);
		Vest = Vest - Taken < 0.5f ? 0.f : Vest - Taken;
		Damage -= Taken;
		UE_LOG(LogAuto, Log, TEXT("The vest takes %.1f, %d left"), Taken, FMath::RoundToInt32(Vest));
	}
	Health = FMath::Max(0.f, Health - Damage);
	SinceHurt = 0.f;
	Pain = FMath::Clamp(Pain + 0.25f + Damage / 50.f, 0.f, 1.f);
	UE_LOG(LogAuto, Log, TEXT("Hasan is hurt: -%d, %d left"), FMath::RoundToInt32(Damage), FMath::RoundToInt32(Health));
}

void UHasanHealthComponent::Restore(float NewHealth, float NewVest)
{
	Heal();
	Health = HealthBefore = FMath::Clamp(NewHealth, 10.f, 100.f);
	Vest = FMath::Clamp(NewVest, 0.f, 100.f);
}

void UHasanHealthComponent::Heal()
{
	Health = 100.f;
	HealthBefore = 100.f;
	Pain = 0.f;
	SinceHurt = 100.f;
	Stamina = 100.f;
	bExhausted = false;
}

void UHasanHealthComponent::UseStamina(float Amount)
{
	Stamina = FMath::Clamp(Stamina - Amount, 0.f, 100.f); // less than nothing: something to drink
	SinceEffort = Amount > 0.f ? 0.f : SinceEffort;
	bExhausted = Stamina <= 0.f || (bExhausted && Amount > 0.f);
}

void UHasanHealthComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	SafeTime = FMath::Max(0.f, SafeTime - DeltaTime);
	SinceHurt += DeltaTime;
	Pain = FMath::Max(0.f, Pain - DeltaTime * 1.6f);
	if (!IsDown() && SinceHurt > RestBeforeHealing && Health < HealsUpTo)
	{
		Health = FMath::Min(HealsUpTo, Health + HealingSpeed * DeltaTime);
	}

	SinceEffort += DeltaTime;
	if (bRunning)
	{
		UseStamina(100.f / SprintSeconds * Effort * DeltaTime);
	}
	else if (SinceEffort > RestBeforeRecovery)
	{
		Stamina = FMath::Min(100.f, Stamina + 100.f / RecoverSeconds * DeltaTime);
		bExhausted &= Stamina < FreshAgain;
	}

	HealthBefore = SinceHurt < 0.6f ? FMath::Max(HealthBefore, Health) : FMath::Max(Health, HealthBefore - 45.f * DeltaTime);
}
