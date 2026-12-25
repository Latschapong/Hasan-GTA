// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PeopleShow.generated.h"

class ACameraActor;
class ACitizen;
class AHasanCar;
class AHasanCharacter;

/**
 * Plays a few short scenes with people, fists and guns by itself, takes a picture of each one and writes the results into the log.
 * For checking a new version without anybody at the keyboard: console command auto.Show, or "auto.Show quit" to close the game at the end.
 */
UCLASS(NotPlaceable, Transient)
class AUTOMECHATRONIKER_API APeopleShow : public AActor
{
	GENERATED_BODY()

public:
	APeopleShow();

	virtual void Tick(float DeltaSeconds) override;

	bool bQuitAtTheEnd = false;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	struct FStep
	{
		float Time;
		TFunction<void()> What;
	};

	void Plan();
	/** Does this so many seconds after the last step. */
	void Then(float Pause, TFunction<void()> What);
	void Picture(float Pause, const TCHAR* Name);
	/** Puts Hasan back to his place, everybody else away, and the camera beside them (seen from his place, cm). */
	void Scene(const TCHAR* Name, const FVector& Eye, const FVector& Look);
	ACitizen* Somebody(double Ahead, double Side, float Yaw, int32 Kind, int32 Temper, int32 GunSlot = 0);
	void Note(const TCHAR* What) const;
	/** Hasan's place is the middle of the show, Ahead is in front of it. */
	void ShowFromHere() const;
	void PutCar(double Ahead, double Side, float Yaw);
	/** A block of concrete on the ground in front of him */
	void PutBlock(double Ahead, const FVector& HalfSize);
	void StartClimbing();

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;

	TWeakObjectPtr<AHasanCharacter> Hasan;
	TArray<TWeakObjectPtr<ACitizen>> Folks;
	TWeakObjectPtr<AHasanCar> Car;
	TWeakObjectPtr<AActor> Block;
	TArray<FStep> Steps;
	FTransform Home;
	float Clock = 0.f;
	float PlanTime = 0.f;
	int32 NextStep = 0;
	const TCHAR* SceneName = TEXT("");
	/** For the average time of a picture */
	float SlowestPicture = 0.f;
	float PicturesTime = 0.f;
	int32 Pictures = 0;
};
