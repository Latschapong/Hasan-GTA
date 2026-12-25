// Grand Theft Automechatroniker

#include "HasanInstinct.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanWeapons.h"

namespace
{
	/** Real seconds: how long the full bar lasts, and how long it takes to come back */
	constexpr float InstinctLasts = 7.f;
	constexpr float InstinctReturns = 32.f;
	/** Less than this is not worth it */
	constexpr float InstinctLeast = 0.15f;
	constexpr double InstinctFastKmh = 90.0;
}

UHasanInstinctComponent::UHasanInstinctComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UHasanInstinctComponent::Switch()
{
	const AHasanCharacter* Hasan = CastChecked<AHasanCharacter>(GetOwner());
	if (!bOn && (Part < InstinctLeast || Hasan->GetDownTime() >= 0.f || Hasan->GetOpenTrunk() || Hasan->Weapons->IsWheelOpen()))
	{
		return;
	}
	bOn = !bOn;
}

void UHasanInstinctComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AHasanCharacter* Hasan = CastChecked<AHasanCharacter>(GetOwner());
	const float RealSeconds = DeltaTime / FMath::Max(0.01f, Hasan->GetActorTimeDilation());
	if (Hasan->GetDownTime() >= 0.f)
	{
		bOn = false;
	}
	if (bOn && !Hasan->Weapons->IsWheelOpen())
	{
		Part = FMath::Max(0.f, Part - RealSeconds / InstinctLasts);
		bOn = Part > 0.f;
	}
	else if (!bOn)
	{
		const AHasanCar* Car = Cast<AHasanCar>(Hasan->GetAttachParentActor());
		const bool bFast = Car && FMath::Abs(Car->GetSpeedKmh()) > InstinctFastKmh;
		Part = FMath::Min(1.f, Part + (bFast ? 2.f : 1.f) * DeltaTime / InstinctReturns);
	}
	Shown = FMath::FInterpConstantTo(Shown, bOn ? 1.f : 0.f, RealSeconds, 4.f);
}
