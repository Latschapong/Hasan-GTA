// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HasanHome.generated.h"

class AHasanCharacter;
class AMate;
class AMissions;
class ATiefgarage;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class UWaterSoundComponent;
struct FFurniture;
struct FMissionScene;
struct FSceneShot;

/**
 * Hasan's corner in the garage of number 14: a sofa to sit on, and to sleep on until the morning, which saves the game. A fridge, a shower made of a
 * garden hose, and a clothes line with four outfits. Now and then Kevin sits there already and has never heard of doorbells.
 */
UCLASS()
class AUTOMECHATRONIKER_API AHasanHome : public AActor
{
	GENERATED_BODY()

public:
	AHasanHome();

	virtual void Tick(float DeltaSeconds) override;

	static AHasanHome* Put(ATiefgarage* Garage);
	/** The same in a flat: everything stands where it stands in the garage. Room: like the garage around it. Level: 0 cheap to 2 expensive */
	static AHasanHome* Put(UWorld* World, const FTransform& NewRoom, int32 NewLevel);
	/** The one in the garage */
	static AHasanHome* Find(const UWorld* World);

	/** Kevin sits on the sofa, or he is gone */
	void Invite(bool bKevin);
	bool HasGuest() const { return Kevin.IsValid(); }

	/** He has slept here, and it is morning */
	TFunction<void()> OnMorning;

	/** When he would wake up if he lay down now, 0..24: in the evening at seven in the morning, otherwise after six hours */
	static int32 GetWakingHour(double Now);

protected:
	virtual void BeginPlay() override;

private:
	friend struct FFurniture;

	/** The piece in front of him that he can use now, or null */
	const FFurniture* FindPiece(const AHasanCharacter& Hasan) const;
	void SitDown();
	void Sleep();
	/** What is in the bag becomes money, with the marked notes in it */
	void CountMoney();
	void OpenFridge();
	void Snack(bool bDrink);
	void Shower();
	void ChangeClothes();

	FVector At(double X, double Y, double Z) const;
	float GetYaw(float Local) const;
	/** His legs belong to the scene, and no furniture pushes him away */
	void Place(const FVector& Local, float LocalYaw);
	/** And on his own feet again */
	void StandUp(const FVector& Local, float LocalYaw);
	void Play(FMissionScene&& Scene);
	void DrawWater(float DeltaSeconds);
	void UpdateGuest(const AHasanCharacter& Hasan);

	/** What the garage has as its transform */
	FTransform Room;
	bool bReady = false;
	/** Below 0: the garage */
	int32 Level = INDEX_NONE;
	TWeakObjectPtr<AMissions> Missions;
	TWeakObjectPtr<AMate> Kevin;
	/** Whether he comes has been decided for this visit */
	bool bDecided = true;
	bool bGreeted = false;
	int32 Topic = 0;

	bool bShowers = false;
	bool bSleeps = false;
	float WaterAge = 0.f;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Water;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Food;

	UPROPERTY(VisibleAnywhere, Category = "Sound")
	TObjectPtr<UWaterSoundComponent> WaterSound;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> WaterLook;
};
