// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "Haul.generated.h"

class AHasanCar;
class AHasanCharacter;
enum class ELoot : uint8;

/**
 * Something large in Hasan's arms: other people's television. With it he can only walk, and it bumps into everything.
 * It goes into a car, and from there to Edi, who pays for it. Whoever drops it gets less.
 */
UCLASS()
class AUTOMECHATRONIKER_API UHaulComponent : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	UHaulComponent(const FObjectInitializer& Initializer);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	bool IsCarrying() const { return Carried >= 0; }
	/** Can take something large now */
	bool HasFreeHands() const;
	void Take(ELoot Kind, int32 Francs);
	/** Into the car if he stands behind one, otherwise on the ground in front of him */
	void PutDown();
	/** Falls out of his hands, and most of these things do not like that */
	void Drop();

	/** What he can do with it here, or empty */
	const TCHAR* GetHint() const;

	// ---- What is in his cars ----
	/** What Edi would get now, from his arms and from cars near this place */
	int32 GetValueNear(const FVector& Place, int32& OutNumber) const;
	/** Takes all of that away */
	void RemoveNear(const FVector& Place);
	int32 GetNumStowed() const { return Stowed.Num(); }

	/** So much fits into one car */
	static constexpr int32 MostPerCar = 4;

protected:
	virtual void BeginPlay() override;

private:
	struct FStowed
	{
		int32 Kind = 0;
		int32 Francs = 0;
		TWeakObjectPtr<AHasanCar> Car;
	};

	AHasanCar* FindCar() const;
	int32 CountIn(const AHasanCar& Car) const;
	void Forget();

	UPROPERTY(Transient)
	TObjectPtr<AHasanCharacter> Hasan;

	/** ELoot, or below 0 */
	int32 Carried = -1;
	int32 Worth = 0;
	TArray<FStowed> Stowed;

	/** On its way into this car, and since when */
	TWeakObjectPtr<AHasanCar> Into;
	float IntoTime = 0.f;
	/** How long it is in his hands, for the way up from where it stood */
	float Held = 0.f;
};
