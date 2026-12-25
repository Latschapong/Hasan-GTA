// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Throwable.generated.h"

class UHasanBodyComponent;
class UProceduralMeshComponent;

enum class EThrowable : uint8
{
	Bottle,
	Brick,
	Cone,
	Num
};

/** Something that lies around on the street and can be picked up and thrown: by Hasan, and by people who have had enough of him. */
UCLASS()
class AUTOMECHATRONIKER_API AThrowable : public AActor
{
	GENERATED_BODY()

public:
	AThrowable();

	virtual void Tick(float DeltaSeconds) override;

	/** Puts one on the ground. */
	static AThrowable* Place(UWorld* World, EThrowable Kind, const FVector& Ground, float Yaw);
	/** The nearest one that lies on the ground within this distance, or null. */
	static AThrowable* FindNear(UWorld* World, const FVector& Location, double Distance);

	/** Into the right hand of somebody: it follows this component until it is thrown. */
	void PickUp(USceneComponent* Hand);
	/** Leaves the hand at this speed (cm/s). */
	void Throw(const FVector& Velocity, AActor* By);
	/** Falls down where it is. */
	void Drop();

	bool IsLying() const { return State == EState::Lying; }
	bool IsHeld() const { return State == EState::Held; }
	UProceduralMeshComponent* GetMesh() const { return Mesh; }
	EThrowable GetKind() const { return Kind; }

private:
	enum class EState : uint8 { Lying, Held, Flying };

	void Fly(float DeltaSeconds);
	void Break(const FVector& Way);

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Mesh;

	TWeakObjectPtr<AActor> ThrownBy;
	EThrowable Kind = EThrowable::Bottle;
	EState State = EState::Lying;
	FVector Speed = FVector::ZeroVector;
	FVector SpinAxis = FVector(0.0, 1.0, 0.0);
	float Spin = 0.f;
	bool bDangerous = false;
};
