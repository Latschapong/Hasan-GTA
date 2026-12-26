// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PetrolStation.generated.h"

class AHasanCharacter;
class ALaedeli;
class UBoxComponent;
class UPointLightComponent;
class UProceduralMeshComponent;
struct FAutoModel;

/**
 * A petrol station with four pumps and a shop. Nobody has to fill up in this game, but he can take a nozzle and pour petrol all over the place.
 * A pump that is shot at, driven over or stands in the fire burns for a moment, and then it goes up and takes the others with it.
 */
UCLASS()
class AUTOMECHATRONIKER_API APetrolStation : public AActor
{
	GENERATED_BODY()

public:
	APetrolStation();

	virtual void Tick(float DeltaSeconds) override;

	/** Ground: the middle below the roof. Yaw: where the road is. Needs a flat place from 1310 cm behind it to 570 cm in front, 700 cm to both sides. The shop comes with it */
	static APetrolStation* Put(UWorld* World, const FVector& Ground, float Yaw);

	/** A bullet, a wrench. Power: 1 = a rifle or so */
	void TakeHit(const FVector& Place, float Power, AActor* By);
	void TakeBlast(const FVector& Location, float Power);

	int32 CountPumps() const;
	/** 0..3. Null: there is only a wreck */
	const UProceduralMeshComponent* GetPump(int32 Index) const;

protected:
	virtual void BeginPlay() override;

private:
	static constexpr int32 NumPumps = 4;

	struct FPump
	{
		/** 1 = new, below 0 it burns */
		float Strength = 1.f;
		/** Seconds until it goes up, below 0 = it does not burn yet */
		float Fuse = -1.f;
		/** Seconds that the wreck still burns */
		float Burns = 0.f;
		bool bGone = false;
	};

	void Renew();
	void Light(int32 Index, float Fuse);
	void GoUp(int32 Index);
	void UpdatePumps(float DeltaSeconds, const AHasanCharacter* Hasan);
	void UpdateHose(float DeltaSeconds);
	void PutBack();
	/** The pump that he stands at, or -1 */
	int32 FindPump(const AHasanCharacter& Hasan) const;
	FVector GetPumpPlace(int32 Index) const;
	FString FindHint(const AHasanCharacter& Hasan) const;
	bool Use(AHasanCharacter& Hasan);
	void AddWall(const FVector& Middle, const FVector& Half);

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Place;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> PumpMeshes[NumPumps];

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UBoxComponent> PumpBoxes[NumPumps];

	/** What he has in his hand, and the hose behind it */
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> NozzleMesh;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> HoseMesh;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPointLightComponent> RoofLamps[2];

	FPump Pumps[NumPumps];
	/** Not when somebody else drives into them */
	bool bHisFault = true;
	/** The police know it already */
	bool bAlarm = false;
	TWeakObjectPtr<AActor> LastHitBy;
	TWeakObjectPtr<AHasanCharacter> Customer;
	int32 UsedPump = -1;
	/** Seconds until the next puddle */
	float PourPause = 0.f;
	float Poured = 0.f;
	float FlamePause = 0.f;
	/** Seconds until somebody has built new ones, while he is far away */
	float RenewTime = 0.f;
};
