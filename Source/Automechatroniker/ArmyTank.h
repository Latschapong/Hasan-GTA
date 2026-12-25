// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ArmyTank.generated.h"

class AHasanCar;
class APolice;
class UBoxComponent;
class UProceduralMeshComponent;
class UTankSoundComponent;

/**
 * A tank of the army. It comes when Hasan has six stars, drives along the roads and over everything that stands there, and shoots at him with the big gun.
 * Bullets do nothing. Three rockets or bombs do.
 */
UCLASS(NotPlaceable, Transient)
class AUTOMECHATRONIKER_API AArmyTank : public AActor
{
	GENERATED_BODY()

public:
	AArmyTank();

	virtual void Tick(float DeltaSeconds) override;

	/** Road: a place on the ground */
	static AArmyTank* Send(UWorld* World, const FVector& Road, float Yaw);

	/** Nothing to do any more: drives away. APolice takes it when nobody looks. */
	void SendHome();
	bool IsFit() const { return Strength > 0.f; }
	/** The gunner has him in view */
	bool SeesHim() const { return bSeesHim; }
	FVector GetEye() const;
	/** APolice has noticed that it is a wreck */
	bool bCounted = false;
	FVector GetGunWay() const;

	/** Power: as in AExplosive::Explode */
	void TakeBlast(const FVector& Location, float Power, double Radius);

protected:
	virtual void BeginPlay() override;

private:
	static constexpr int32 WheelsPerSide = 7;

	struct FShell
	{
		FVector At = FVector::ZeroVector;
		FVector Way = FVector::ForwardVector;
		float Age = 0.f;
	};
	/** A car below or in front of it */
	struct FCrushed
	{
		TWeakObjectPtr<AHasanCar> Car;
		float Pause = 0.f;
	};

	void Drive(APolice* Police, float DeltaSeconds);
	/** Stands and lies as the ground does */
	void Settle(float DeltaSeconds, bool bAtOnce);
	bool FindGround(const FVector& Place, double& OutHeight) const;
	void Aim(const APolice* Police, float DeltaSeconds);
	void Fire(const FVector& Target);
	void UpdateShells(float DeltaSeconds);
	void Crush(float DeltaSeconds);
	void BuildTracks();
	void UpdateTracks();
	void BlowUp();
	void UpdateWreck(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere, Category = "Tank")
	TObjectPtr<UBoxComponent> Hull;

	UPROPERTY(VisibleAnywhere, Category = "Tank")
	TObjectPtr<UProceduralMeshComponent> HullMesh;

	UPROPERTY(VisibleAnywhere, Category = "Tank")
	TObjectPtr<UProceduralMeshComponent> Turret;

	UPROPERTY(VisibleAnywhere, Category = "Tank")
	TObjectPtr<UBoxComponent> TurretBox;

	UPROPERTY(VisibleAnywhere, Category = "Tank")
	TObjectPtr<UProceduralMeshComponent> Gun;

	UPROPERTY(VisibleAnywhere, Category = "Tank")
	TObjectPtr<UProceduralMeshComponent> Wheels[WheelsPerSide * 2];

	/** 0 = left */
	UPROPERTY(VisibleAnywhere, Category = "Tank")
	TObjectPtr<UProceduralMeshComponent> Tracks[2];

	UPROPERTY(VisibleAnywhere, Category = "Tank")
	TObjectPtr<UTankSoundComponent> Sound;

	// ---- Driving ----
	TArray<FVector> Points;
	int32 Next = 0;
	float RoutePause = 0.f;
	/** Goes round the block, because he is not where he was */
	float SearchTime = 0.f;
	double Pace = 0.0;
	double TurnPace = 0.0;
	double Yaw = 0.0;
	/** Something solid is in front: seconds that it still goes back */
	float BackTime = 0.f;
	/** How far each track has run (cm) */
	double Run[2] = {};
	TArray<FCrushed> Crushed;

	// ---- The gun ----
	double TurretYaw = 0.0;
	double GunPitch = 0.0;
	double Recoil = 0.0;
	float LoadTime = 4.f;
	float LookPause = 0.f;
	float SinceSeen = 100.f;
	int32 Shots = 0;
	/** So much it aims beside him */
	FVector Miss = FVector::ZeroVector;
	TArray<FShell> Shells;
	bool bSeesHim = false;
	bool bGoesHome = false;

	/** 1 = new */
	float Strength = 1.f;
	float WreckTime = 0.f;
	float FlamePause = 0.f;
	/** The turret flies off and lies somewhere */
	FVector TurretSpeed = FVector::ZeroVector;
	bool bTurretFlies = false;
};
