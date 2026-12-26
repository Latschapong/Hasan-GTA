// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Citizen.h"
#include "Pickpocket.generated.h"

/**
 * Walks up behind somebody, has a hand in their pocket, and runs. Whoever turns round in time and looks at them scares them off.
 * After that one has to be faster: a push, a blow or a gun, and the wallet lies on the road.
 */
UCLASS()
class AUTOMECHATRONIKER_API APickpocket : public ACitizen
{
	GENERATED_BODY()

public:
	/** Victim: Hasan, or somebody on the street */
	static APickpocket* Send(UWorld* World, const FVector& Ground, AActor* Victim);

	/** Has something, and is still running with it */
	bool HasLoot() const { return Step == EStep::Runs && Purse > 0; }
	bool IsBusy() const { return Step == EStep::Sneaks || HasLoot(); }

protected:
	virtual bool Act(float DeltaSeconds) override;
	virtual void SeeHasan(float DeltaSeconds) override;
	virtual void React(AActor* By, bool bWithGun) override;
	virtual bool IsMarked() const override { return HasLoot(); }

private:
	enum class EStep : uint8
	{
		Sneaks,
		Runs,
		/** Only somebody who walks around, and has never done anything */
		Innocent
	};

	void Sneak(float DeltaSeconds);
	void Steal();
	void Run(float DeltaSeconds);

	TWeakObjectPtr<AActor> Victim;
	EStep Step = EStep::Sneaks;
	float StepTime = 0.f;
	/** Seconds that Hasan has looked at them from the front */
	float Watched = 0.f;
};
