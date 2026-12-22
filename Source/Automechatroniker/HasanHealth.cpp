// Grand Theft Automechatroniker

#include "HasanHealth.h"
#include "Automechatroniker.h"

namespace
{
	/** After this many seconds without pain he recovers, this fast (per second), up to here */
	constexpr float RestBeforeHealing = 7.f;
	constexpr float HealingSpeed = 5.f;
	constexpr float HealsUpTo = 50.f;
}

UHasanHealthComponent::UHasanHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UHasanHealthComponent::Hurt(float Damage)
{
	if (Damage <= 0.f || SafeTime > 0.f || IsDown())
	{
		return;
	}
	Health = FMath::Max(0.f, Health - Damage);
	SinceHurt = 0.f;
	Pain = FMath::Clamp(Pain + 0.25f + Damage / 50.f, 0.f, 1.f);
	UE_LOG(LogAuto, Log, TEXT("Hasan is hurt: -%d, %d left"), FMath::RoundToInt32(Damage), FMath::RoundToInt32(Health));
}

void UHasanHealthComponent::Heal()
{
	Health = 100.f;
	HealthBefore = 100.f;
	Pain = 0.f;
	SinceHurt = 100.f;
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
	HealthBefore = SinceHurt < 0.6f ? FMath::Max(HealthBefore, Health) : FMath::Max(Health, HealthBefore - 45.f * DeltaTime);
}
