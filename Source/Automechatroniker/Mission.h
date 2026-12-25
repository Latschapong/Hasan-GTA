// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MissionTalk.h"
#include "Mission.generated.h"

class ACameraActor;
class AHasanCar;
class AHasanCharacter;
class AMissions;
class APlayerController;

/** One picture of a scene: the camera glides from one place to the other while they talk. All in the world. */
struct FSceneShot
{
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	/** What it looks at, at the beginning and at the end */
	FVector Look = FVector::ZeroVector;
	FVector LookTo = FVector::ZeroVector;
	float FieldOfView = 50.f;
	/** At least this long, and until everything is said */
	float Seconds = 2.f;
	TArray<FTalkLine> Lines;
	/** For the recordings, if the same scene can have other words. Empty: the name of the scene and the number of the shot */
	FString Voice;
	/** Happens when it begins, also if the player skips the scene */
	TFunction<void()> Begin;
	/** Every frame while one sees it */
	TFunction<void(float Time)> Run;
	/** Two ways to go on, and the player chooses after the last word. Empty: goes on by itself */
	FString Options[2];
	/** May add more shots with AMissions::AddShots */
	TFunction<void(int32 Choice)> Chosen;
};

struct FMissionScene
{
	/** For the recordings of the voices */
	FString Name;
	TArray<FSceneShot> Shots;
	/** While the picture is black: before the first shot, and after the last one, which may have been skipped */
	TFunction<void()> Begin;
	TFunction<void()> End;
};

/** A place that the player should see, in the world and on the map */
struct FMissionMarker
{
	FVector Place = FVector::ZeroVector;
	FString Name;
	/** A mission begins there. Otherwise it is where he has to go now */
	bool bStart = false;
	/** Only a job at the garage, or a place that he owns: no need to see it from far away */
	bool bJob = false;
};

/**
 * One story of the game, in a few parts. Every part begins at a place where it can begin again, so nobody has to play everything twice.
 */
class FMission
{
public:
	virtual ~FMission() = default;

	/** For the saved game: never changes */
	virtual const TCHAR* GetName() const = 0;
	virtual const TCHAR* GetTitle() const = 0;
	virtual int32 GetNumParts() const = 0;
	/** Work at the garage: can be done again and again, and goes to the wage account */
	virtual bool IsJob() const { return false; }
	/** Stays where it is, also when it is done */
	virtual bool MayRepeat() const { return IsJob(); }
	/** What stands in large letters when it is done */
	virtual const TCHAR* GetPassedHead() const { return TEXT("UFTRAG ERLEDIGT"); }
	/** Does this world have everything it needs? OutPlace: where it begins */
	virtual bool FindStart(UWorld& World, FVector& OutPlace) const = 0;

	/** A part begins. bFresh: nothing is there yet, or everything went wrong: puts everybody where they belong. Otherwise the last part just goes on. */
	virtual void Enter(int32 Part, bool bFresh) = 0;
	virtual void Tick(float DeltaSeconds) = 0;
	/** A shot or an explosion somewhere */
	virtual void HearBang(const FVector& Place) {}
	/** Everybody goes home. bPassed: the story is told, otherwise nothing of it should remain. */
	virtual void CleanUp(bool bPassed) = 0;

	AMissions* Missions = nullptr;
};

enum class EMissionPhase : uint8
{
	/** Drives around, and may start one */
	Free,
	Running,
	/** Went wrong: again, or not? */
	Failed
};

/**
 * All missions: where they begin, what Hasan has to do now, scenes, what happens when it goes wrong, and what he has decided so far.
 * After three failures in the same part one may skip it.
 */
UCLASS()
class AUTOMECHATRONIKER_API AMissions : public AActor
{
	GENERATED_BODY()

public:
	AMissions();

	virtual void Tick(float DeltaSeconds) override;

	static AMissions* Get(UWorld* World);
	static AMissions* Find(const UWorld* World);

	// ---- For the player ----
	bool StartMission(int32 Index);
	EMissionPhase GetPhase() const { return Phase; }
	/** Goes on with the row that is marked in the picture after a failure, or in a choice */
	void Choose();
	void StepChoice(int32 Way);
	/** Begins the same part again, or the next one */
	void TryAgain(bool bSkip);
	void GiveUp();
	/** A shot or an explosion somewhere */
	void HearBang(const FVector& Place);
	bool IsDone(const FString& Name) const { return Done.Contains(Name); }

	// ---- For the missions ----
	FMissionTalk Talk;
	void PlayScene(FMissionScene&& NewScene);
	/** Black, this, and back. Hasan stands still meanwhile. False: something else is going on */
	bool FadeThrough(TFunction<void()>&& What);
	/** Only during a scene: after the shots that are still to come */
	void AddShots(TArray<FSceneShot>&& NewShots);
	bool IsInScene() const { return bInScene; }
	void EnterPart(int32 NewPart);
	void Fail(const TCHAR* NewReason);
	void Pass(int32 Francs, const TCHAR* Extra = nullptr);
	/** It ends without a reward and without a question, a lost bet for example */
	void Leave();
	/** One huge word for a moment: 3, 2, 1 */
	void Shout(const FString& Text, float Seconds);
	/** Large letters across the picture for something that is no mission: a jump, a race */
	void Announce(const TCHAR* Head, const FString& Title, const FString& Text);
	/** What he has to do now. Same text = nothing new */
	void SetGoal(const FString& Text);
	void SetGoal(const FString& Text, const FVector& Place);
	/** 0..1, or below 0: not shown */
	void SetNoise(float NewNoise, const TCHAR* const* Words = nullptr) { Noise = NewNoise; NoiseWords = Words; }
	/** Three texts, from fast asleep to nearly awake, or null: Frau Hufschmid */
	const TCHAR* const* GetNoiseWords() const { return NoiseWords; }
	/** Seconds that are left, or below 0 */
	void SetClock(float Seconds) { Clock = Seconds; }
	/** What the player has decided, for later missions */
	void Decide(const FString& Name, int32 Value) { Decisions.Add(Name, Value); }
	int32 GetDecision(const FString& Name) const { return Decisions.FindRef(Name); }
	/** The next time he sits in a car, he hears this on the radio */
	void SetNews(const TCHAR* Name, TArray<FTalkLine>&& Lines);
	AHasanCharacter* GetHasan() const;
	/** The car he drives, or null */
	AHasanCar* GetHisCar() const;
	/** The button for things (E or D-pad right) is down right now */
	bool IsUseHeld() const;
	/** The ground below this place */
	FVector FindGround(const FVector& Place) const;
	/** Puts him there on his feet, also out of a car */
	void PutHasan(const FVector& Ground, float Yaw);

	// ---- For the screen ----
	const FString& GetGoal() const { return Goal; }
	/** 1 = just now, 0 = a while ago */
	float GetGoalNew() const { return GoalNew; }
	float GetNoise() const { return Noise; }
	float GetClock() const { return Clock; }
	/** 0..1: how black the picture is */
	float GetFade() const { return Fade; }
	/** 0..1: black bars above and below */
	float GetBars() const { return Bars; }
	/** The two ways, or null: nothing to choose now */
	const FString* GetOptions() const;
	int32 GetChoice() const { return Choice; }
	/** One more press skips the scene */
	bool IsSkipAsked() const { return SkipTime > 0.f; }
	const FString& GetReason() const { return Reason; }
	bool MaySkipPart() const;
	/** Rows after a failure */
	int32 GetNumRows() const { return MaySkipPart() ? 3 : 2; }
	/** Seconds since a mission is done, or below 0 */
	float GetPassedTime() const { return PassedTime; }
	const FString& GetPassedTitle() const { return PassedTitle; }
	const FString& GetPassedText() const { return PassedText; }
	const FString& GetShout() const { return ShoutText; }
	/** 1 = just now, 0 = over */
	float GetShoutPart() const { return ShoutTime > 0.f ? ShoutTime / ShoutLength : 0.f; }
	const FString& GetPassedHead() const { return PassedHead; }
	const TCHAR* GetTitle() const;
	void GetMarkers(TArray<FMissionMarker>& OutMarkers) const;

	/** How often one has to fail before one may skip */
	static constexpr int32 FailuresToSkip = 3;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void UpdateScene(float DeltaSeconds);
	void UpdateButtons();
	void NextShot();
	void ShowShot();
	void EndScene();
	void SkipScene();
	/** Waits until the picture is black and does this then */
	void WhenBlack(TFunction<void()>&& What);
	APlayerController* GetPlayer() const;
	int32 FindStartHere(const AHasanCharacter& Hasan) const;
	void Finish(bool bPassed);

	TArray<TSharedRef<FMission>> All;
	/** The one that runs, or INDEX_NONE */
	int32 Current = INDEX_NONE;
	EMissionPhase Phase = EMissionPhase::Free;
	int32 Part = 0;
	int32 Failures = 0;
	FString Reason;
	TArray<FString> Done;
	TMap<FString, int32> Decisions;

	FString Goal;
	bool bHasPlace = false;
	FVector GoalPlace = FVector::ZeroVector;
	float GoalNew = 0.f;
	float Noise = -1.f;
	const TCHAR* const* NoiseWords = nullptr;
	float Clock = -1.f;

	FMissionScene Scene;
	bool bInScene = false;
	int32 Shot = 0;
	float ShotTime = 0.f;
	float SceneTime = 0.f;
	float SkipTime = 0.f;
	int32 Choice = 0;
	float Fade = 0.f;
	float Bars = 0.f;
	TFunction<void()> InTheDark;
	/** Stays black for a moment, so that nobody sees how things are put in place */
	float DarkTime = 0.f;

	float PassedTime = -1.f;
	FString ShoutText;
	float ShoutTime = 0.f;
	float ShoutLength = 1.f;
	FString PassedHead;
	FString PassedTitle;
	FString PassedText;

	FString NewsName;
	TArray<FTalkLine> News;
	float NewsPause = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;
};
