// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StreetFire.generated.h"

class ACharacter;
class UFireSoundComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;

/**
 * Petrol and fire for the whole street together. A hit tank leaves a trail behind the car or a puddle under it. A spark is enough,
 * and the fire runs along the trail to wherever it leads. Whoever stands in it burns too.
 */
UCLASS()
class AUTOMECHATRONIKER_API AStreetFire : public AActor
{
	GENERATED_BODY()

public:
	AStreetFire();

	virtual void Tick(float DeltaSeconds) override;

	/** The one of this world. Made when it is needed for the first time. */
	static AStreetFire* Get(UWorld* World);
	/** The same, or null if nothing has happened yet. */
	static AStreetFire* Find(const UWorld* World);

	/** The tank of this car has a hole. Place: in the car's own space. */
	void AddLeak(AActor* Car, const FVector& Place);
	/** Petrol on the ground. */
	void Pour(const FVector& Place, float Radius);
	/** A spark or an explosion: lights the petrol around it. Returns true if something burns now. */
	bool Ignite(const FVector& Place, float Radius, AActor* By);
	/** Somebody catches fire. */
	void SetAlight(ACharacter* Who, float Seconds);

	bool IsBurning(const ACharacter* Who) const;
	/** Does the ground burn there? */
	bool IsBurningAt(const FVector& Place, double Radius) const;
	int32 CountBurning() const;
	int32 CountSpots() const;

protected:
	virtual void BeginPlay() override;

private:
	struct FSpot
	{
		FVector Place = FVector::ZeroVector;
		FVector Normal = FVector(0.0, 0.0, 1.0);
		/** 0 = not used */
		float Radius = 0.f;
		float Age = 0.f;
		/** Seconds it has burnt, negative = it does not burn */
		float Burnt = -1.f;
		float BurnsFor = 5.f;
		bool bSpread = false;
		/** Only soot is left */
		bool bSoot = false;
	};
	struct FLeak
	{
		TWeakObjectPtr<AActor> Car;
		FVector Place = FVector::ZeroVector;
		/** Seconds until the tank is empty */
		float Left = 50.f;
		int32 Puddle = -1;
		float Heat = 0.f;
	};
	struct FBurning
	{
		TWeakObjectPtr<ACharacter> Who;
		float Left = 0.f;
	};

	void UpdateLeaks(float DeltaSeconds);
	void UpdateSpots(float DeltaSeconds);
	void UpdatePeople(float DeltaSeconds);
	void DrawSpots();
	void DrawFlames(float DeltaSeconds);
	void AddFlame(const FVector& Place, float Size, int32 Seed);
	void Light(FSpot& Spot);
	int32 PourSpot(const FVector& Place, float Radius);

	UPROPERTY(VisibleAnywhere, Category = "Fire")
	TObjectPtr<UProceduralMeshComponent> SpotMesh;

	/** Outer flames, and the bright inside */
	UPROPERTY(VisibleAnywhere, Category = "Fire")
	TObjectPtr<UProceduralMeshComponent> FlameMesh;

	UPROPERTY(VisibleAnywhere, Category = "Fire")
	TObjectPtr<UPointLightComponent> Glow;

	UPROPERTY(VisibleAnywhere, Category = "Fire")
	TObjectPtr<UFireSoundComponent> Sound;

	TArray<FSpot> Spots;
	int32 NextSpot = 0;
	bool bSpotsChanged = false;
	TArray<FLeak> Leaks;
	TArray<FBurning> People;
	TWeakObjectPtr<AActor> Culprit;

	TArray<FVector> SpotPositions;
	TArray<FVector> SpotNormals;
	/** Of both flame sections, filled anew for every picture */
	TArray<FVector> FlamePositions[2];
	TArray<FVector> FlameNormals[2];
	int32 NumFlames = 0;
	FVector Eye = FVector::ZeroVector;
	FVector GlowPlace = FVector::ZeroVector;
	float Clock = 0.f;
	float CheckPause = 0.f;
	float SmokePause = 0.f;
};
