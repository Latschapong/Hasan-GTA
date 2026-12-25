// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ListMenu.h"
#include "GunCounter.generated.h"

class ACameraActor;
class ACarWash;
class AHasanCharacter;
class AMissions;
class UProceduralMeshComponent;

/**
 * What Edi has below his table: guns, and parts for them. What is chosen lies on a stand in front of the camera, with the part that one looks at.
 * Hasan stands there and does nothing until he goes away again.
 */
UCLASS()
class AUTOMECHATRONIKER_API AGunCounter : public AActor
{
	GENERATED_BODY()

public:
	AGunCounter();

	virtual void Tick(float DeltaSeconds) override;

	static AGunCounter* Put(ACarWash* Wash);
	static AGunCounter* Find(const UWorld* World);

	/** Mood: what Edi thinks of him, -1 to 1 */
	void Open(AMissions* NewMissions, int32 NewMood);
	void Close();
	/** Also while the picture gets black before and after it */
	bool IsOpen() const { return bOpen || bShown || Fade > 0.f; }

	// ---- The list ----
	void Step(int32 Way);
	void Confirm();
	void GoBack();

	/** Francs for one of them, for a friend a bit less */
	int32 GetPrice(int32 Slot, int32 Part = INDEX_NONE) const;

private:
	static constexpr int32 FirstRowWithoutGun = 8;

	/** Everything he has that the police look for, and what he gets for it */
	int32 GetDirty() const;
	int32 GetWashed() const;
	/** In the row that has no gun */
	bool IsAtWash() const { return PartsOf == 0 && Menu.Row >= FirstRowWithoutGun; }
	void Describe();
	/** The gun in the row he looks at */
	int32 GetSlot() const;
	void ShowGun();
	void ReadButtons();
	void UpdateLens(float DeltaSeconds);
	AHasanCharacter* GetHasan() const;
	FVector At(double X, double Y, double Z) const;
	void Enter();
	void Leave();

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Stand;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Gun;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;

	TWeakObjectPtr<ACarWash> Wash;
	TWeakObjectPtr<AMissions> Missions;
	/** The parts of this gun, or 0: all guns */
	int32 PartsOf = 0;
	int32 GunRow = 0;
	FListMenu Menu;
	int32 Mood = 0;
	int32 Topic = 0;
	int32 ShownSlot = 0;
	bool bOpen = false;
	/** The camera is there */
	bool bShown = false;
	/** 0..1: how black the picture is */
	float Fade = 0.f;
	float Health = 1.f;
	/** Of what lies there (cm), and how far the camera has zoomed (degrees) */
	double Length = 60.0;
	float Lens = 40.f;
};
