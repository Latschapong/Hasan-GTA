// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "ListMenu.h"
#include "ShopHouse.h"
#include "Gym.generated.h"

class ACameraActor;

/**
 * "Muckibude Limmat": a bench with a bar, a treadmill, and Kevin's own protein shake at the counter.
 * Both machines want the button in rhythm. Too much weight, or too many beats missed, and the bar lands on his chest.
 */
UCLASS()
class AUTOMECHATRONIKER_API AGym : public AShopHouse
{
	GENERATED_BODY()

public:
	AGym();

	/** Needs a flat place of 11.6 x 12.8 m. Yaw: where the door looks */
	static AGym* Put(UWorld* World, const FVector& Ground, float Yaw);

	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	bool IsBusy() const { return Step != EStep::Free; }

protected:
	virtual void Live(AHasanCharacter& Hasan, float DeltaSeconds) override;
	virtual void Greet() override;

private:
	enum class ECorner : uint8
	{
		None,
		Bench,
		Belt,
		Counter
	};
	enum class EStep : uint8
	{
		Free,
		/** The list is open */
		Chooses,
		Trains,
		/** It is over: a look at what is left of him */
		Ends
	};

	ECorner FindCorner(const AHasanCharacter& Hasan) const;
	FString FindHint(const AHasanCharacter& Hasan) const;
	void OpenList(AHasanCharacter& Hasan, ECorner NewCorner);
	void FillList(const AHasanCharacter& Hasan);
	void Choose(AHasanCharacter& Hasan);
	void Begin(AHasanCharacter& Hasan);
	void Train(AHasanCharacter& Hasan, float DeltaSeconds);
	void Hit(AHasanCharacter& Hasan, bool bPerfect);
	void Miss(AHasanCharacter& Hasan);
	void Finish(AHasanCharacter& Hasan, bool bFailed);
	void Leave(AHasanCharacter& Hasan);
	void MoveBar(const AHasanCharacter& Hasan);
	/** Shows as many plates as the weight has */
	void LoadBar(int32 Kilos);
	void SetCamera(const AHasanCharacter& Hasan, const FVector& Eye, const FVector& Look, float FieldOfView);
	bool HasTicket() const;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Bar;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UProceduralMeshComponent>> Plates;
	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;

	FListMenu Menu;
	EStep Step = EStep::Free;
	ECorner Corner = ECorner::None;
	float StepTime = 0.f;
	/** Kilos on the bar, or km/h of the belt */
	int32 Load = 0;
	float Interval = 1.f;
	int32 NumHits = 0;
	int32 NumPerfect = 0;
	int32 NumMissed = 0;
	bool bDropped = false;
	/** 1 = the last press went well, 0 = the bar stops halfway */
	float Push = 0.f;
	float SincePress = 10.f;
	/** A shake is in him, for the next exercise */
	bool bShake = false;
	/** How tired his muscles still are, 0..1: training all day does not help */
	float Sore = 0.f;
	double LastHour = -1.0;
	/** The hour until which his ticket is good, counted from the first day of the game */
	double TicketEnds = -1.0;
	double HoursPassed = 0.0;
};
