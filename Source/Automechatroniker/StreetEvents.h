// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ListMenu.h"
#include "MissionTalk.h"
#include "StreetEvents.generated.h"

class ACitizen;
class AHasanCharacter;
class AMate;
class AMissions;
class AStreetEvents;
class AStreetPeople;
struct FMissionMarker;

enum class EStreetEvent : uint8
{
	/** Somebody's bag, and somebody else runs away with it */
	Bag,
	/** Two people, one table, no agreement */
	BarFight,
	/** Steam below the bonnet, and Hasan is nearly a mechanic */
	Breakdown,
	/** Stands at the road with a sign */
	Hitchhiker,
	Num
};

/** One thing that happens near Hasan without having anything to do with him. He can help, look away, or make it worse. */
class FStreetEvent
{
public:
	explicit FStreetEvent(AStreetEvents& InEvents) : Events(InEvents) {}
	virtual ~FStreetEvent() = default;

	/** Ground: on the pavement, X along it. On the road: the middle of a lane, X where the cars go. False: does not work here */
	virtual bool Begin(const FTransform& Ground) = 0;
	virtual void Tick(float DeltaSeconds) = 0;
	/** Far away, or over: whatever is left of it goes */
	virtual void End() = 0;
	virtual FVector GetPlace() const = 0;

	virtual FString GetHint(const AHasanCharacter& Hasan) const { return FString(); }
	virtual bool Use(AHasanCharacter& Hasan) { return false; }
	/** What the map shows meanwhile */
	virtual bool GetMarker(FMissionMarker& Out) const { return false; }

	/** Nothing more happens here */
	bool bOver = false;

protected:
	AStreetEvents& Events;
};

namespace StreetEvents
{
	TUniquePtr<FStreetEvent> MakeBag(AStreetEvents& Events);
	TUniquePtr<FStreetEvent> MakeBarFight(AStreetEvents& Events);
	TUniquePtr<FStreetEvent> MakeBreakdown(AStreetEvents& Events);
	TUniquePtr<FStreetEvent> MakeHitchhiker(AStreetEvents& Events);
}

/** Lets one of them begin somewhere near Hasan every few minutes, always one at a time. */
UCLASS()
class AUTOMECHATRONIKER_API AStreetEvents : public AActor
{
	GENERATED_BODY()

public:
	AStreetEvents();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	static AStreetEvents* Get(UWorld* World);
	static AStreetEvents* Find(const UWorld* World);

	/** Somewhere near him, now. False: there is no place for it */
	bool Start(EStreetEvent Kind);
	/** Right here */
	bool StartAt(EStreetEvent Kind, const FTransform& Ground);
	void Finish();
	FStreetEvent* GetNow() const { return Now.Get(); }
	bool GetMarker(FMissionMarker& Out) const;

	// ---- For the events ----
	AStreetPeople* GetStreet() const;
	AHasanCharacter* GetHasan() const;
	AMissions* GetStory() const;
	/** A conversation with subtitles. Who: the one whom Hasan talks to, may be null */
	void Talk(const TCHAR* Name, TArrayView<const FTalkLine> Lines, AMate* Who);
	/** One of these */
	void TalkOne(const TCHAR* Name, TArrayView<const FTalkLine> Lines, AMate* Who);
	/** Hasan stands still and chooses. The row, or -1 if he goes away */
	void Ask(const FString& Title, const TArray<FListRow>& Rows, const TArray<FString>& Texts, TFunction<void(int32 Row)>&& Chosen);
	bool IsAsking() const { return bAsks; }
	/** He has helped. That happens */
	void NoteGood(int32 Francs, const TCHAR* Text);

private:
	void UpdateMenu();
	bool IsFree() const;

	TUniquePtr<FStreetEvent> Now;
	EStreetEvent Last = EStreetEvent::Num;
	float NextPause = 75.f;

	FListMenu Menu;
	TArray<FString> RowTexts;
	TFunction<void(int32 Row)> WhenChosen;
	bool bAsks = false;
	float AskTime = 0.f;
};
