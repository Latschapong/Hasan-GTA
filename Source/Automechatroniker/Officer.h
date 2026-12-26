// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Citizen.h"
#include "Officer.generated.h"

class AHasanCar;
class APolice;
enum class EPoliceUnit : uint8;

/** Police on foot: runs after Hasan, searches for him, arrests him, or shoots when it gets serious. APolice knows how things stand. */
UCLASS()
class AUTOMECHATRONIKER_API AOfficer : public ACitizen
{
	GENERATED_BODY()

public:
	/** Gets out of this car. Seat: 0 = behind the wheel, 1 = beside it, 2 and 3 in the back */
	static AOfficer* StepOut(AHasanCar* FromCar, int32 Seat, EPoliceUnit Unit);

	/** Stands beside this car, for a roadblock. Place: measured from its middle */
	static AOfficer* Post(AHasanCar* AtCar, const FVector& Place, EPoliceUnit Unit);

	virtual bool IsOfficer() const override { return true; }
	/** On the feet and able to do something */
	bool IsFit() const { return IsUpright() && GetState() != ECitizenState::Held; }
	/** Has Hasan in view right now */
	bool HasHimInView() const { return bInView; }
	/** Back to the car and in. False: does not have one any more, or it is too far away */
	bool SendBack();
	/** Sits in the car again: APolice takes them away then */
	bool IsBack() const { return bIsBack; }
	/** Hasan drags them out himself: see AHasanCar::SeatDriver */
	void StaySeated() { OutTime = -1.f; }
	AHasanCar* GetCar() const { return Car.Get(); }

	virtual void Threaten(AActor* By) override;
	virtual void Hear(EStreetNoise Noise, const FVector& Place, AActor* By) override {}
	virtual void FeelBullet(const FVector& From, AActor* By) override {}

protected:
	virtual bool Act(float DeltaSeconds) override;
	virtual void SeeHasan(float DeltaSeconds) override {}
	virtual void FleeFrom(const FVector& Place, float Seconds) override;
	virtual void React(AActor* By, bool bWithGun) override;
	virtual FVector FindShotTarget(const FVector& Him) override;

private:
	static AOfficer* Make(AHasanCar* ForCar, const FVector& Place, int32 Seat, EPoliceUnit Unit);
	void ClimbOut(float DeltaSeconds);
	void WalkBack();
	void ComeCloser(APolice& Police, AHasanCharacter& Hasan, const FVector& Him, float DeltaSeconds);
	void Search(APolice& Police, float DeltaSeconds);
	void Shout(const TCHAR* Text, float Seconds = 2.4f);

	TWeakObjectPtr<AHasanCar> Car;
	float DoorSide = -1.f;
	float DoorBack = 0.f;
	/** Seconds since they began to get out, negative = is out */
	float OutTime = -1.f;
	float LookPause = 0.f;
	float ShoutPause = 0.f;
	float BackTime = 0.f;
	/** Where to look next, and for how long already */
	FVector Spot = FVector::ZeroVector;
	float SpotTime = 0.f;
	int32 SpotsSeen = 0;
	bool bInView = false;
	bool bGoesBack = false;
	bool bIsBack = false;
	/** Belongs to a roadblock and stays there until he is near */
	bool bPosted = false;
	/** Has other things to say */
	bool bSoldier = false;
};
