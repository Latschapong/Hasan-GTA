// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Citizen.h"
#include "Brawler.generated.h"

/** Has had a few beers and an opinion. Fights somebody who has the other one, until one of them stays down or somebody steps in. */
UCLASS()
class AUTOMECHATRONIKER_API ABrawler : public ACitizen
{
	GENERATED_BODY()

public:
	static ABrawler* Send(UWorld* World, const FVector& Ground, float Yaw, int32 Kind, int32 Look, float Strength);

	void Brawl(ABrawler* NewRival);
	bool IsBrawling() const { return bBrawls; }
	/** Lets it be. bShakes: stands there and is ashamed for a moment */
	void Stop(bool bAshamed);
	/** Hits harder, and has forgotten why */
	void Provoke() { Fury = 1.6f; }
	/** Has a pistol after all, and uses it on this one */
	void DrawOn(ABrawler* Target);
	/** Lies there, and that was it for today */
	bool IsBeaten() const { return State == ECitizenState::Wounded || State == ECitizenState::Dead || Health < BeatenHealth; }
	float GetPart() const { return FMath::Clamp((Health - BeatenHealth) / (100.f - BeatenHealth), 0.f, 1.f); }
	/** Hasan, or a shot, has put an end to it */
	bool WasDisturbed() const { return bDisturbed; }

	virtual void Threaten(AActor* By) override;
	virtual void Hear(EStreetNoise Noise, const FVector& Place, AActor* By) override;
	virtual void FeelBullet(const FVector& From, AActor* By) override;

	static constexpr float BeatenHealth = 38.f;

protected:
	virtual bool Act(float DeltaSeconds) override;
	virtual void SeeHasan(float DeltaSeconds) override;
	virtual void React(AActor* By, bool bWithGun) override;

private:
	void Strike();

	TWeakObjectPtr<ABrawler> Rival;
	bool bBrawls = false;
	bool bDisturbed = false;
	float Fury = 1.f;
	float DrawTime = -1.f;
	int32 DrawShots = 0;
};
