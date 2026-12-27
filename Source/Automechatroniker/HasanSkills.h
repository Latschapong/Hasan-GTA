// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HasanSkills.generated.h"

class AHasanCar;
class AHasanCharacter;

/** What Hasan gets better at by doing it */
enum class ESkill : uint8
{
	Driving,
	Shooting,
	Stamina,
	Lungs,
	Strength,
	Num
};

/** What the phone counts */
enum class EHasanCount : uint8
{
	MetresDriven,
	MetresWalked,
	MetresSwum,
	MetresPedalled,
	TopSpeed,
	CarsStolen,
	Windows,
	Bins,
	Bullets,
	Hits,
	KnockedDown,
	Kebabs,
	Beers,
	Falls,
	Arrests,
	Knockouts,
	Escapes,
	CashEarned,
	/** Metres, over a ramp */
	LongestJump,
	/** With a parachute */
	ChuteJumps,
	/** Has helped somebody */
	GoodDeeds,
	Num
};

/**
 * What Hasan can do, and what he has done. Every skill grows a little whenever he uses it, slower and slower towards the end.
 * The phone shows both, in the app HasanFit.
 */
UCLASS()
class AUTOMECHATRONIKER_API UHasanSkillsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHasanSkillsComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	static constexpr int32 NumSkills = static_cast<int32>(ESkill::Num);
	static constexpr int32 NumCounts = static_cast<int32>(EHasanCount::Num);

	/** 0 = like on the first day, 1 = there is nothing left to learn */
	float Get(ESkill Skill) const { return Skills[static_cast<int32>(Skill)]; }
	/** Amount: how much a beginner learns from it, 1 = everything */
	void Practise(ESkill Skill, float Amount);

	double GetCount(EHasanCount What) const { return Counts[static_cast<int32>(What)]; }
	void Count(EHasanCount What, double Much = 1.0) { Counts[static_cast<int32>(What)] += Much; }
	/** For numbers that only remember the best */
	void NoteBest(EHasanCount What, double Much) { Counts[static_cast<int32>(What)] = FMath::Max(GetCount(What), Much); }
	/** For whoever does not know Hasan */
	static void CountFor(const UWorld* World, EHasanCount What, double Much = 1.0);

	static const TCHAR* GetName(ESkill Skill);

	// ---- What it helps ----
	/** So much of the breath that running costs a beginner */
	float GetEffort() const { return 1.f / (1.f + 0.7f * Get(ESkill::Stamina)); }
	/** The air lasts so much longer */
	float GetAir() const { return 1.f + 0.9f * Get(ESkill::Lungs); }
	/** How far the bullets spread */
	float GetSpread() const { return 1.f - 0.35f * Get(ESkill::Shooting); }
	float GetReload() const { return 1.f - 0.22f * Get(ESkill::Shooting); }
	/** His fists and tools */
	float GetBlow() const { return 1.f + 0.45f * Get(ESkill::Strength); }
	/** He brakes better and knows how to fill the bottle. The steering stays as it is */
	float GetBraking() const { return 1.f + 0.12f * Get(ESkill::Driving); }

protected:
	virtual void BeginPlay() override;

private:
	/** Metres since the last picture, on foot or in the car */
	void Measure(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<AHasanCharacter> Hasan;

	float Skills[NumSkills] = {};
	/** The last step of ten that he was told about */
	int32 Told[NumSkills] = {};
	double Counts[NumCounts] = {};
	bool bWasFallen = false;
	bool bWasDown = false;
	/** He has not hit anything for so long (seconds) */
	float CleanTime = 0.f;
	double LastSpeed = 0.0;
	int32 LastCash = -1;
};
