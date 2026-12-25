// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ImpoundYard.generated.h"

class ACitizen;
class AHasanCar;
class AHasanCharacter;
class UBoxComponent;
class UPointLightComponent;
class UProceduralMeshComponent;

/**
 * The yard of the police. After an arrest Hasan's car stands here, with everything in its trunk.
 * By day he pays at the window and the gate opens. Or he picks the lock (quietly, if nobody is there), climbs over the fence,
 * or drives right through the gate: that is loud, and the alarm calls a patrol.
 */
UCLASS()
class AUTOMECHATRONIKER_API AImpoundYard : public AActor
{
	GENERATED_BODY()

public:
	AImpoundYard();

	virtual void Tick(float DeltaSeconds) override;

	/** Ground: the middle of a flat, free place of 26 x 21 m. Yaw: out through the gate, towards the road, which should be 5 m in front of it. */
	static AImpoundYard* Put(UWorld* World, const FVector& Ground, float Yaw);
	/** The nearest one, or null */
	static AImpoundYard* Find(const UWorld* World, const FVector& Near);

	/** His car is brought here. */
	void TakeIn(AHasanCar* Car);
	/** Is it still standing here? */
	bool Holds(const AHasanCar* Car) const { return Car && Held.Get() == Car; }

	/** Hasan presses the button for things like this. False: nothing here to do for him */
	bool Use(AHasanCharacter& Hasan);
	/** What he can do right where he stands, or empty */
	FString GetHint(const AHasanCharacter& Hasan) const;

	/** An explosion somewhere near the gate. Push: 0..1 */
	void TakeBlast(const FVector& Away, double Push);
	FVector GetGatePlace() const;

	/** 0..1 */
	float GetOpen() const { return Open; }
	bool IsGateBroken() const { return bGateBroken; }
	bool IsAlarmOn() const { return AlarmTime > 0.f; }
	/** 0..1: how far he is with the lock, or below 0 */
	float GetPicking() const { return Picking.IsValid() ? PickTime / PickLength : -1.f; }

	/** What the police want for it (CHF) */
	static constexpr int32 Fee = 380;

private:
	virtual void BeginPlay() override;
	void AddWall(const FVector& Middle, const FVector& Half);
	void UpdateGuard(const AHasanCharacter* Hasan);
	void UpdatePicking(float DeltaSeconds);
	void UpdateGate(float DeltaSeconds);
	void UpdateAlarm(float DeltaSeconds);
	void BreakGate(const FVector& Push);
	void StartAlarm();
	/** Somebody at the window who can see what happens at the gate */
	bool IsGuarded() const;
	FVector ToWorld(const FVector& Local) const { return GetActorTransform().TransformPosition(Local); }
	FVector ToLocal(const FVector& Place) const { return GetActorTransform().InverseTransformPosition(Place); }

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Yard;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Gate;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UBoxComponent> GateBox;

	/** The lamp of the yard at night, and the red one of the alarm */
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPointLightComponent> Lamp;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPointLightComponent> AlarmLight;

	TWeakObjectPtr<AHasanCar> Held;
	TWeakObjectPtr<ACitizen> Guard;
	/** The one of today is dead or has run away */
	bool bGuardGone = false;

	float Open = 0.f;
	bool bShallOpen = false;
	bool bGateBroken = false;
	bool bPaid = false;

	static constexpr float PickLength = 5.f;
	TWeakObjectPtr<AHasanCharacter> Picking;
	FVector PickPlace = FVector::ZeroVector;
	float PickTime = 0.f;
	float SparkPause = 0.f;

	float AlarmTime = 0.f;
	float BeepPause = 0.f;
	/** Until the patrol knows */
	float CallPause = -1.f;
};
