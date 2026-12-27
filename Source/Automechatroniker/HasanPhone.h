// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PhoneLines.h"
#include "HasanPhone.generated.h"

class AHasanCar;
class AHasanCharacter;
class AHUD;
class UAutoSaveGame;
class UProceduralMeshComponent;

enum class EPhoneApp : uint8
{
	Home,
	/** Everybody he can write to */
	Messages,
	Chat,
	/** The feed of Tsüri Live, one post at a time */
	Live,
	/** Somebody shows him live right now */
	Stream,
	Map,
	Bank,
	Save,
	Settings,
	/** What a car is worth, and what is inside it that somebody should know */
	CarCheck,
	/** What he can do, and what he has done */
	Fit
};

struct FPhoneMessage
{
	FString Text;
	/** 14:32 */
	FString Hour;
	bool bMine = false;
	/** Seconds of a voice note, or 0 */
	int32 Voice = 0;
	EKevinPhoto Photo = EKevinPhoto::None;
};

struct FPhoneChat
{
	/** The oldest one first */
	TArray<FPhoneMessage> Messages;
	int32 Unread = 0;
	/** They wait for an answer */
	bool bOpen = false;
};

/** Draws the map into a part of the screen (pixels) with Hasan in the middle. False if there is no map. */
using FPhoneMapDrawer = TFunction<bool(AHUD& Hud, const FBox2D& Area, double MetersWide)>;

/**
 * Hasan's phone with the cracked screen. He holds it in his hand and can only walk slowly while he looks at it.
 * Mama, Kevin and the others write about what he does. Whoever does not answer Mama gets more and more messages from her.
 * On it are also Tsüri Live, the map, his bank, and saving.
 */
UCLASS()
class AUTOMECHATRONIKER_API UHasanPhoneComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHasanPhoneComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Hasan did something, or something happened to him. Tsüri Live and everybody he knows hear of it. */
	static void Report(const UWorld* World, EDeed Deed, const FVector& Place);
	/** Somebody writes this right now, because of the story. Voice: seconds of a voice note */
	void Bring(EContact Who, const TCHAR* Text, int32 Voice = 0);
	/** The people he knows have heard of it: one or two of them will write. */
	void Hear(EDeed Deed);

	// ---- In his hand ----
	bool IsOpen() const { return bOpen; }
	/** 0..1: how far it is in the picture */
	float GetShown() const { return Shown; }
	/** False: he has no hand or no time for it now */
	bool Open();
	void Close();
	/** 1 = down, -1 = up */
	void Step(int32 Way);
	void Confirm();
	/** One screen back, and from the first one into his pocket */
	void GoBack();

	/** cm/s: nobody runs while he reads */
	static constexpr float WalkSpeed = 105.f;

	// ---- For the screen ----
	EPhoneApp GetApp() const { return App; }
	int32 GetRow() const { return Row; }
	static constexpr int32 NumHomeRows = 8;
	/** Which app is in this row of the first screen */
	static EPhoneApp GetHomeApp(int32 Index);
	const FPhoneChat& GetChat(EContact Who) const { return Chats[static_cast<int32>(Who)]; }
	EContact GetPartner() const { return Partner; }
	/** What he can answer to this person: two texts */
	void GetReplies(EContact Who, TArray<const FPhoneReply*>& Out) const;
	int32 CountUnread() const;
	/** The family has joined Mama's chat */
	bool IsFamilyIn() const;
	/** The last thing the bank or the save app has said */
	const FString& GetAnswer() const { return Answer; }
	/** The car he points the phone at, or null, and how much of it is read (0..1) */
	const AHasanCar* GetChecked() const { return Checked.Get(); }
	float GetCheckPart() const { return FMath::Min(1.f, CheckTime / CheckLength); }
	/** Edi's little box that says it is the key */
	bool HasCloner() const { return bCloner; }
	/** He would have needed it: now Edi has one for sale */
	void OfferCloner();
	/** Metres across the screen of the map */
	double GetMapWidth() const;
	/** A new message, for a few seconds. Null if there is none. */
	const FPhoneMessage* GetNews(EContact& OutWho, float& OutShown) const;

	// ---- What others know better ----
	static void SetMapDrawer(const FPhoneMapDrawer& Drawer);
	static const FPhoneMapDrawer& GetMapDrawer();
	/** The name of a place in the world. May answer with an empty text. */
	static void SetPlaceFinder(const TFunction<FString(const UWorld* World, const FVector& Place)>& Finder);
	static FString FindPlaceName(const UWorld* World, const FVector& Place);
	/** 14:32 */
	static FString GetHourText(const UWorld* World);

	void Write(UAutoSaveGame& Game) const;
	void Read(const UAutoSaveGame& Game);

private:
	/** A line that will arrive in a moment */
	struct FComing
	{
		EContact Who = EContact::Mama;
		int32 Line = INDEX_NONE;
		/** Instead of a line */
		FString Text;
		float Due = 0.f;
	};

	/** A line of this person about it that he has not got yet, or INDEX_NONE */
	int32 PickLine(EContact Who, EDeed About);
	void Send(EContact Who, EDeed About, float Wait);
	void Arrive(EContact Who, const FPhoneMessage& Message, bool bWantsAnswer);
	void UpdateMama(float DeltaTime);
	void UpdateModel();
	void UpdateCheck(float DeltaTime);
	bool CanHold() const;
	void Enter(EPhoneApp NewApp);
	int32 CountRows() const;
	void ReplyTo(int32 Index);
	/** Business with Edi: his list, and the box if he has offered it */
	void AddEdiReplies(EContact Who, TArray<const FPhoneReply*>& Out) const;
	/** Who can be asked for a ride */
	void AddRideReplies(EContact Who, TArray<const FPhoneReply*>& Out) const;
	AHasanCharacter* GetHasan() const;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Model;

	bool bOpen = false;
	float Shown = 0.f;
	EPhoneApp App = EPhoneApp::Home;
	int32 Row = 0;
	EContact Partner = EContact::Mama;
	FString Answer;
	int32 MapZoom = 1;
	bool bCloner = false;
	bool bClonerOffered = false;
	/** The last list of Edi that he has read, see AEdiDeals::GetListNumber */
	int32 ListRead = INDEX_NONE;

	/** Seconds until the phone knows everything about a car */
	static constexpr float CheckLength = 1.1f;
	TWeakObjectPtr<AHasanCar> Checked;
	float CheckTime = 0.f;

	FPhoneChat Chats[PhoneLines::NumContacts];
	TArray<FComing> Coming;
	/** Which lines he has got already */
	TArray<int32> Used;
	float DeedTimes[PhoneLines::NumDeeds];
	/** Seconds until somebody writes without a reason */
	float IdlePause = 0.f;
	/** Not two at the same time */
	float ArrivePause = 0.f;

	/** How often Mama has asked again, and for how long she waits already */
	int32 MamaStep = 0;
	float MamaTime = 0.f;

	EContact NewsFrom = EContact::Mama;
	float NewsTime = 0.f;
	float LastHealth = 1.f;
};
