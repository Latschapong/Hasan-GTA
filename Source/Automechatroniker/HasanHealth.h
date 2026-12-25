// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HasanHealth.generated.h"

/**
 * How much Hasan can still take, and how long he can still run.
 * A vest under the hoodie takes a part of it until it is worn out.
 * Half of his health comes back by itself when nothing hurts him for a while, his stamina comes back as soon as he takes it easy.
 */
UCLASS()
class AUTOMECHATRONIKER_API UHasanHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHasanHealthComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** 100 = everything. VestTakes: the part that the vest keeps off him, as long as he wears one (0..1). */
	void Hurt(float Damage, float VestTakes = 0.f);
	/** Nothing hurts him for this long (seconds). */
	void Protect(float Seconds) { SafeTime = FMath::Max(SafeTime, Seconds); }
	void PutOnVest() { Vest = 100.f; }
	void TakeOffVest() { Vest = 0.f; }
	bool HasVest() const { return Vest > 0.f; }
	/** 1 = new, 0 = none. */
	float GetVest() const { return Vest / 100.f; }
	/** As it was when the game was saved, 0..100 */
	void Restore(float NewHealth, float NewVest);
	/** Something to eat. 100 = everything */
	void Feed(float Amount) { Health = IsDown() ? Health : FMath::Min(100.f, Health + Amount); }
	/** Like new. */
	void Heal();

	bool IsDown() const { return Health <= 0.f; }
	/** 0..1 */
	float GetPart() const { return Health / 100.f; }
	/** The bar follows a moment later, so that you see how much it was. 0..1 */
	float GetPartBefore() const { return HealthBefore / 100.f; }
	/** 1 = this very moment, 0 = a while ago */
	float GetPain() const { return Pain; }

	/** Sprinting costs stamina all the time, a jump or a roll at once (100 = everything). */
	void SetRunning(bool bNewRunning, float NewEffort = 1.f)
	{
		bRunning = bNewRunning;
		Effort = NewEffort;
	}
	void UseStamina(float Amount);
	/** Out of breath: he only jogs until some of it is back. */
	bool IsExhausted() const { return bExhausted; }
	/** 0..1 */
	float GetStamina() const { return Stamina / 100.f; }

private:
	float Health = 100.f;
	float HealthBefore = 100.f;
	float Vest = 0.f;
	float SinceHurt = 100.f;
	float SafeTime = 0.f;
	float Pain = 0.f;
	float Stamina = 100.f;
	float SinceEffort = 100.f;
	bool bRunning = false;
	float Effort = 1.f;
	bool bExhausted = false;
};
