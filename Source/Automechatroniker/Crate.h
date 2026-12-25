// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Crate.generated.h"

class UBoxComponent;
class UProceduralMeshComponent;

/** One board of a crate: a box along the X, Y or Z axis. */
struct FCrateBoard
{
	TWeakObjectPtr<UProceduralMeshComponent> Mesh;
	FVector Middle = FVector::ZeroVector;
	FVector Half = FVector::ZeroVector;
	int32 LongAxis = 0;
	/** Which board of the picture, and where along it (0..1) */
	int32 Row = 0;
	double Shift = 0.0;
	/** 0..3 = the four sides, 4 = the lid */
	int32 Side = 0;
	float Hurt = 0.f;
	bool bGone = false;
};

/**
 * A wooden crate. It hides Hasan, but not for long: bullets break one board after the other, and what comes
 * through the hole goes on behind it. Without its boards, in an explosion or under a car it falls apart.
 */
UCLASS()
class AUTOMECHATRONIKER_API ACrate : public AActor
{
	GENERATED_BODY()

public:
	ACrate();

	virtual void Tick(float DeltaSeconds) override;

	/** Ground: the middle of its bottom. Another crate may be the ground. */
	static ACrate* Put(UWorld* World, const FVector& Ground, float Yaw);

	/** Everything a bullet can hit. */
	void GetVisibleMeshes(TArray<UProceduralMeshComponent*>& OutMeshes) const;

	/** Power: as in the guns' data, about 0.4 for a pistol. */
	void TakeBullet(const UProceduralMeshComponent* Mesh, const FVector& Point, const FVector& Way, float Power);

	/** All boards fly apart. Whatever stands on it comes down too. */
	void FallApart(const FVector& Push);

	/** Outside size (cm) */
	static constexpr double Height = 98.0;

private:
	void AddBoard(const FVector& Middle, const FVector& Half, int32 LongAxis, int32 Side);
	/** A piece of a board as a mesh. From, To: along it. Slant: how crooked it is broken there (cm). */
	void BuildPiece(UProceduralMeshComponent* Target, const FCrateBoard& Board, double From, double To, double SlantFrom, double SlantTo) const;
	/** Two pieces fly off. Where: along the board, from its middle. */
	void Break(FCrateBoard& Board, double Where, const FVector& Push);
	void Throw(const FCrateBoard& Board, double From, double To, double SlantFrom, double SlantTo, const FVector& Push);

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UBoxComponent> Box;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UProceduralMeshComponent>> Meshes;

	TArray<FCrateBoard> Boards;
	bool bApart = false;
};
