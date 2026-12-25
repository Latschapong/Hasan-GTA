// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "LiveSound.h"
#include "PoliceCar.generated.h"

class AHasanCar;
class UCitizenBodyComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;

/** Who sits in it, and who gets out */
enum class EPoliceUnit : uint8
{
	Patrol,
	/** In black, from five stars on */
	Special,
	/** The army, for six */
	Army
};

/** A point of the livery: lies on one triangle of the bodywork and follows its dents. */
struct FLiveryPoint
{
	int32 Corners[3] = {};
	float Weights[3] = {};
};

/** Stripes and letters on one part of the car */
struct FLiveryPart
{
	UProceduralMeshComponent* Source = nullptr;
	int32 SourceSection = 0;
	UProceduralMeshComponent* Mesh = nullptr;
	/** One list per colour */
	TArray<FLiveryPoint> Points[2];
	TArray<int32> Triangles[2];
	double Side = -1.0;
};

/** Makes a patrol car out of a car: white with stripes, a light bar, the siren, and two in the front seats. */
UCLASS()
class AUTOMECHATRONIKER_API UPoliceCarComponent : public ULiveSoundComponent
{
	GENERATED_BODY()

public:
	/** Spawns one. Place: the middle of the car. */
	static AHasanCar* Make(UWorld* World, const FVector& Place, const FRotator& Turn, EPoliceUnit NewUnit);
	static UPoliceCarComponent* Of(const AHasanCar* Car);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void SetAlarm(bool bNewLights, bool bNewSiren);
	bool HasLights() const { return bLights; }
	/** Black instead of white, with four of the special unit */
	EPoliceUnit GetUnit() const { return Unit; }
	/** How many sit in it: they are really there, one can see them. */
	void SetCrew(int32 Num);
	int32 GetCrew() const { return Crew.Num(); }

protected:
	virtual double GetReach() const override { return 24000.0; }
	virtual bool HasSound() const override;
	virtual void MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume) override;

private:
	void Dress();
	void AddLivery(UProceduralMeshComponent* Source, int32 Section, double Side, double Low, bool bDoor);
	static void Refresh(FLiveryPart& Part);
	void MakeBar();
	void Blink(float DeltaSeconds);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UProceduralMeshComponent>> LiveryMeshes;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Bar;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UProceduralMeshComponent>> Shines;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Glow;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UCitizenBodyComponent>> Crew;

	TArray<FLiveryPart> Parts;
	FVector BarPlace = FVector::ZeroVector;
	FSoundLoop Loop;
	FRandomStream Dice;
	float BlinkTime = 0.f;
	float LastDamage = 0.f;
	EPoliceUnit Unit = EPoliceUnit::Patrol;
	bool bLights = false;
	bool bSiren = false;
	int32 ShownLamp = -1;
};
