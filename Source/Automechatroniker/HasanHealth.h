// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HasanHealth.generated.h"

/** How much Hasan can still take. Half of it comes back by itself when nothing hurts him for a while. */
UCLASS()
class AUTOMECHATRONIKER_API UHasanHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHasanHealthComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** 100 = everything. */
	void Hurt(float Damage);
	/** Nothing hurts him for this long (seconds). */
	void Protect(float Seconds) { SafeTime = FMath::Max(SafeTime, Seconds); }
	/** Like new. */
	void Heal();

	bool IsDown() const { return Health <= 0.f; }
	/** 0..1 */
	float GetPart() const { return Health / 100.f; }
	/** The bar follows a moment later, so that you see how much it was. 0..1 */
	float GetPartBefore() const { return HealthBefore / 100.f; }
	/** 1 = this very moment, 0 = a while ago */
	float GetPain() const { return Pain; }

private:
	float Health = 100.f;
	float HealthBefore = 100.f;
	float SinceHurt = 100.f;
	float SafeTime = 0.f;
	float Pain = 0.f;
};
