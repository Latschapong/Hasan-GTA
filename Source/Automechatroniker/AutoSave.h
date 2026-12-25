// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "AutoSave.generated.h"

class AHasanCharacter;

/** Everything that is kept between two games. New things may be added at any time; old files then simply have the values from here. */
UCLASS()
class AUTOMECHATRONIKER_API UAutoSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	/** In which level, and when */
	UPROPERTY()
	FString Level;

	UPROPERTY()
	FDateTime When = FDateTime(0);

	UPROPERTY()
	FVector HasanPlace = FVector::ZeroVector;

	UPROPERTY()
	float HasanYaw = 0.f;

	UPROPERTY()
	float Health = 100.f;

	UPROPERTY()
	float Vest = 0.f;

	UPROPERTY()
	int32 Cash = 0;

	UPROPERTY()
	int32 Account = 0;

	UPROPERTY()
	int32 Unpaid = 0;

	/** For every weapon: is it in the trunk, and how much is in the magazine */
	UPROPERTY()
	TArray<bool> InTrunk;

	UPROPERTY()
	TArray<int32> Ammo;

	UPROPERTY()
	bool bHasCar = false;

	UPROPERTY()
	bool bCarImpounded = false;

	UPROPERTY()
	FTransform CarPlace;

	UPROPERTY()
	FLinearColor CarColor = FLinearColor::Black;

	/** Whatever other parts of the game want to keep, by name */
	UPROPERTY()
	TMap<FString, double> Numbers;

	UPROPERTY()
	TMap<FString, FString> Texts;
};

/** Saving anywhere (by phone) and by itself every few minutes. The newest file counts. */
namespace AutoSaves
{
	/** bAuto: goes into its own file, so that it never writes over what the player saved. False: not now, or the disk is full */
	bool Save(UWorld* World, bool bAuto);

	/** Puts Hasan and his car back to the last time. False if there is nothing for this level. */
	bool Load(UWorld* World);

	/** A quiet moment? Not in a chase, not in the air, not while somebody else decides what happens */
	bool CanSave(const UWorld* World);

	/** During missions and for pictures. Every call with true needs one with false. */
	void Forbid(bool bForbid);
	bool IsForbidden();

	/** More to keep: Write is asked when the game is saved, Read when it is loaded. Name: the same one replaces the old one. Hold actors only weakly. */
	void AddPart(const FString& Name, const TFunction<void(UAutoSaveGame&)>& Write, const TFunction<void(const UAutoSaveGame&)>& Read);

	/** The same way for everybody who sends him somewhere far away. Place: his middle */
	void PutThere(AHasanCharacter& Hasan, const FVector& Place, float Yaw);

	/** For big maps: puts him there, and holds him until there is ground. Without it he is just put there. */
	void SetArrival(const TFunction<bool(AHasanCharacter& Hasan, const FVector& Place, float Yaw)>& Arrival);
}
