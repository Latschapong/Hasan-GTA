// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HasanBelly.generated.h"

class AHasanCharacter;
class UProceduralMeshComponent;

enum class EFood : uint8
{
	Kebab,
	Durum,
	Fries,
	/** A cup. Goes down in half the time */
	Drink
};

/** One thing to eat, and what it does to him */
struct FMeal
{
	EFood Food = EFood::Kebab;
	/** Health, 100 = everything. Every bite brings a part of it */
	float Health = 0.f;
	/** What stays on his belly when all of it is eaten, 1 = the largest there is */
	float Fat = 0.f;
	/** How much of his stomach it needs, 1 = all of it */
	float Size = 0.f;
	/** He sees everything clearly now */
	bool bHot = false;
	/** Bottles of beer in it */
	float Beers = 0.f;
};

/**
 * What Hasan eats, and what he looks like afterwards. He eats while he walks or drives, bite by bite, and has to stop if he needs his hands.
 * Whoever eats too much gets a belly: everybody can see it, he gets slower and is out of breath sooner. Running and a few days without kebab help.
 */
UCLASS()
class AUTOMECHATRONIKER_API UHasanBellyComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHasanBellyComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** It is in his right hand from now on */
	void Eat(const FMeal& NewMeal);
	/** Whatever is left lands on the ground */
	void Drop();
	bool IsEating() const { return BitesLeft > 0; }
	/** Has he his hand at his mouth, or something else to do right now? */
	bool IsChewing() const;
	/** Eaten somewhere where nobody sees each bite */
	void AddFood(float Fat, float Size);

	/** 0 = as always, 1 = he does not see his shoes any more */
	float GetBelly() const { return Belly; }
	/** There is no room for another one */
	bool IsFull() const { return Stomach > 0.72f; }
	/** How much of his sprint is left, 0..1 */
	float GetPace() const { return 1.f - 0.13f * Belly - (IsFull() ? 0.05f : 0.f); }
	/** Running costs so much more breath, 1 = as always */
	float GetEffort() const { return 1.f + 0.5f * Belly + (IsFull() ? 0.25f : 0.f); }

protected:
	virtual void BeginPlay() override;

private:
	void Bite();
	void Digest(float DeltaTime);
	/** Mama is happy about it, Kevin less so */
	void HearOthers();

	UPROPERTY(Transient)
	TObjectPtr<AHasanCharacter> Hasan;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Food;

	FMeal Meal;
	int32 BitesLeft = 0;
	bool bAtMouth = false;

	float Belly = 0.f;
	/** What he has eaten and not digested yet, 0..1 */
	float Stomach = 0.f;
	/** The belly that is on the model */
	float ShownBelly = 0.f;
	/** How many of the messages about it he has got already */
	int32 NumHeard = 0;
	double LastHour = -1.0;
};
