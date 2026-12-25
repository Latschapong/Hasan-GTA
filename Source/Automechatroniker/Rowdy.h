// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Citizen.h"
#include "Rowdy.generated.h"

/** Somebody who has heard what Kevin says about them. Comes for Hasan and does not stop, whatever he holds in his hand. */
UCLASS()
class AUTOMECHATRONIKER_API ARowdy : public ACitizen
{
	GENERATED_BODY()

public:
	static ARowdy* Send(UWorld* World, const FVector& Ground, int32 Kind, int32 InGunSlot);

	/** It is over: from now on they are people like everybody else */
	void CalmDown();
	/** Lies there and does not come back */
	bool IsBeaten() const { return State == ECitizenState::Wounded || State == ECitizenState::Dead; }
	/** Cannot find the way to him */
	bool IsLost() const { return LostTime > 9.f; }

	virtual void Threaten(AActor* By) override;
	virtual void Hear(EStreetNoise Noise, const FVector& Place, AActor* By) override;
	virtual void FeelBullet(const FVector& From, AActor* By) override;
	virtual bool IsMarked() const override { return bAngry && !IsBeaten(); }

protected:
	virtual bool Act(float DeltaSeconds) override;
	virtual void SeeHasan(float DeltaSeconds) override;
	virtual void FleeFrom(const FVector& Place, float Seconds) override;
	virtual void React(AActor* By, bool bWithGun) override;

private:
	bool bAngry = true;
	float LostTime = 0.f;
	double Nearest = 1.0e9;
};
