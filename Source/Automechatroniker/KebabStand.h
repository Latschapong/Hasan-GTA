// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ListMenu.h"
#include "KebabStand.generated.h"

class ACameraActor;
class AHasanCar;
class AHasanCharacter;
class AMate;
class AMissions;
class UPointLightComponent;
class UProceduralMeshComponent;

/**
 * A kebab stand with a drive-through. On foot he orders at the hatch in front, in a car at the window behind it: he only has to stop beside it.
 * Then he can watch how it is cut from the spit, and eats while he walks or drives on.
 * Needs a flat place of 10.5 x 12 m. Origin = the middle of the hut on the ground, X out of the hatch, Y to the right.
 * The lane is behind it, from X -590 to -190, and cars drive along Y.
 */
UCLASS()
class AUTOMECHATRONIKER_API AKebabStand : public AActor
{
	GENERATED_BODY()

public:
	AKebabStand();

	virtual void Tick(float DeltaSeconds) override;

	/** Name: of the place, for the map and the saved game, so it should never change. Without one the stand is not for sale */
	static AKebabStand* Put(UWorld* World, const FVector& Ground, float Yaw, const FString& Name = FString());

	const FString& GetStandName() const { return Name; }
	bool IsOwned() const { return bOwned; }
	/** What it has earned for him, in francs */
	int32 GetTill() const { return FMath::FloorToInt32(Till); }

	enum class EOrder : uint8
	{
		None,
		/** Reads the list */
		Dish,
		/** With everything? */
		Style,
		/** The cook is at the spit */
		Making,
		/** Comes back with it */
		Brings
	};
	EOrder GetOrder() const { return Order; }
	bool IsAtWindow() const { return Car.IsValid(); }

	FVector ToWorld(const FVector& Local) const { return GetActorTransform().TransformPosition(Local); }
	FVector ToLocal(const FVector& Spot) const { return GetActorTransform().InverseTransformPosition(Spot); }

protected:
	virtual void BeginPlay() override;

private:
	void UpdateCook(const AHasanCharacter& Hasan);
	bool HasCook() const;
	void SayOne(TArrayView<const TCHAR* const> Lines);
	/** Has he stopped beside the window, and the right way round? */
	void UpdateLane(AHasanCharacter& Hasan, float DeltaSeconds);
	void UpdateOrder(AHasanCharacter& Hasan, float DeltaSeconds);
	bool CanOrder(const AHasanCharacter& Hasan) const;
	bool Use(AHasanCharacter& Hasan);

	void OpenList(AHasanCharacter& Hasan, AHasanCar* NewCar);
	void Describe(const AHasanCharacter& Hasan);
	void Confirm(AHasanCharacter& Hasan);
	void Pay(AHasanCharacter& Hasan);
	void HandOver(AHasanCharacter& Hasan);
	/** He goes on, with or without something to eat */
	void EndOrder(AHasanCharacter& Hasan);
	void WatchSpit(bool bWatch);
	/** The row below the food: buying the stand, or taking what it has earned */
	bool HasBusiness() const { return !Car.IsValid() && !Name.IsEmpty(); }
	void DoBusiness(AHasanCharacter& Hasan);
	int32 GetPrice(int32 Which) const;
	/** The stand earns while the clock runs, also while he sleeps */
	void Earn();

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Hut;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Spit;

	/** On the roof */
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Sign;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPointLightComponent> Lamp;

	/** Under the roof in front and behind, at night */
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TArray<TObjectPtr<UPointLightComponent>> OutsideLamps;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;

	TWeakObjectPtr<AMissions> Missions;
	TWeakObjectPtr<AMate> Cook;

	FListMenu Menu;
	EOrder Order = EOrder::None;
	float OrderTime = 0.f;
	/** The car at the window, or null: he stands at the hatch */
	TWeakObjectPtr<AHasanCar> Car;
	int32 Dish = 0;
	int32 Style = 0;
	bool bSizzles = false;

	/** Seconds that he has been standing at the window */
	float WaitTime = 0.f;
	/** He has been asked already, and has to drive on before that happens again */
	bool bAsked = false;
	float LinePause = 0.f;
	int32 Topic = 0;
	double Turned = 0.0;

	FString Name;
	bool bOwned = false;
	float Till = 0.f;
	double LastHour = -1.0;
};
