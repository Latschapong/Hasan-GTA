// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ListMenu.h"
#include "Flat.generated.h"

class AHasanCar;
class AHasanCharacter;
class AHasanHome;
class AMissions;
class UPointLightComponent;
class UProceduralMeshComponent;

/**
 * A door in a house, behind which is a flat that Hasan can buy: to sleep and save, with a fridge, a shower, a wardrobe, and a parking space of his own.
 * The car that stands there when the game is saved still stands there the next time, also a stolen one.
 * The room itself is far below the door, where nobody can look into it.
 */
UCLASS()
class AUTOMECHATRONIKER_API AFlat : public AActor
{
	GENERATED_BODY()

public:
	AFlat();

	virtual void Tick(float DeltaSeconds) override;

	/**
	 * Name: also for the saved game, so it should never change. Door: on the ground at the wall. Yaw: away from the house. Bay: the middle of the parking
	 * space on the ground, along the car. Level: 0 cheap, 1 normal, 2 expensive. bPainted: the house has a door already, and the parking space its lines
	 */
	static AFlat* Put(UWorld* World, const FString& Name, const FVector& Door, float Yaw, const FVector& Bay, float BayYaw, int32 Level, int32 Francs, bool bPainted);

	/** The flat in whose room this is, or null. For everybody who thinks that Hasan has fallen through the ground */
	static const AFlat* FindAround(const UWorld* World, const FVector& Place);
	static bool IsInside(const UWorld* World, const FVector& Place) { return FindAround(World, Place) != nullptr; }

	const FString& GetFlatName() const { return Name; }
	int32 GetFrancs() const { return Francs; }
	bool IsOwned() const { return bOwned; }
	void SetOwned(bool bNewOwned);
	/** In front of the door, where he comes out. Yaw: away from the house */
	FVector GetDoorstep() const;
	/** What stands on his parking space, but not his own car */
	AHasanCar* GetKeptCar() const { return Kept.Get(); }

private:
	/** What he can do here now */
	enum class EAct : uint8
	{
		None,
		LookAtIt,
		GoIn,
		GoOut
	};
	EAct FindAct(const AHasanCharacter& Hasan) const;
	FString GetHint(const AHasanCharacter& Hasan) const;
	bool Use(AHasanCharacter& Hasan);
	void OpenList(AHasanCharacter& Hasan);
	void UpdateList(AHasanCharacter& Hasan);
	/** Builds the room if there is none yet */
	void Furnish();
	void ShowRoom(bool bShow);
	void UpdateSky();
	void UpdateBay();
	void KeepCar(const FLinearColor& Color);
	bool IsInBay(const AHasanCar& Car) const;
	/** The caretaker has had a look at the cars. Only where one pays for a caretaker */
	void Morning();

	FVector ToRoom(const FVector& Place) const { return Room.InverseTransformPosition(Place); }

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> DoorMesh;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Sign;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> BayMesh;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> RoomMesh;

	/** Behind the window */
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Sky;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TArray<TObjectPtr<UPointLightComponent>> RoomLamps;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TArray<TObjectPtr<UPointLightComponent>> SkyLamps;

	/** As in AHasanHome: X to the wardrobe, Y to the window */
	FTransform Room;
	FTransform BayPlace;
	FString Name;
	int32 Level = 0;
	int32 Francs = 0;
	bool bOwned = false;
	bool bShown = false;
	bool bFurnished = false;

	TWeakObjectPtr<AMissions> Missions;
	TWeakObjectPtr<AHasanHome> Home;
	TWeakObjectPtr<AHasanCar> Kept;
	float BayPause = 0.f;
	float SkyPause = 0.f;

	FListMenu Menu;
	bool bListOpen = false;
	float ListTime = 0.f;
};
