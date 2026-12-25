// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StreetLife.generated.h"

class ACashMachine;
class ACitizen;
class AHasanCharacter;
class APickpocket;
class AStreetPeople;

/**
 * What goes on in the streets besides walking: two people who talk about a third one, customers in front of the cash machine, and those who are after their money, or after Hasan's.
 */
UCLASS()
class AUTOMECHATRONIKER_API AStreetLife : public AActor
{
	GENERATED_BODY()

public:
	AStreetLife();

	virtual void Tick(float DeltaSeconds) override;

	static AStreetLife* Get(UWorld* World);
	static AStreetLife* Find(const UWorld* World);

	/** Hasan has picked up what belongs to somebody else */
	void NoteFound(ACitizen* From, int32 Francs);

	// ---- For tests and pictures ----
	/** Two people stand there now and talk. Tip: what they know is worth something */
	bool StartChat(const FVector& Ground, float Yaw, bool bTip);
	APickpocket* SendThief(bool bAfterHasan);
	/** Somebody goes to this machine */
	ACitizen* SendCustomer(const ACashMachine& Machine);

private:
	void UpdateChat(float DeltaSeconds);
	void EndChat();
	void UpdateThief(float DeltaSeconds);
	void UpdateCustomer(float DeltaSeconds);
	bool GiveBack(AHasanCharacter& Hasan);
	FString FindHint(const AHasanCharacter& Hasan) const;
	/** Walks around, and has nothing else to do */
	bool IsFree(const AHasanCharacter& Hasan) const;

	AStreetPeople* Street = nullptr;

	// ---- Talking ----
	TWeakObjectPtr<ACitizen> Talkers[2];
	int32 Topic = 0;
	bool bTipTopic = false;
	int32 ChatLine = 0;
	float ChatPause = 0.f;
	/** Until two others begin somewhere */
	float NextChat = 12.f;
	/** Has Hasan heard it from the first word on? */
	bool bHeardAll = false;
	float TooClose = 0.f;
	/** They have noticed him, and wait until he goes away */
	bool bHushed = false;

	// ---- Thieves ----
	TWeakObjectPtr<APickpocket> Thief;
	/** Seconds on foot in the street until somebody has an eye on his pocket */
	float NextThief = 260.f;

	// ---- The cash machine ----
	TWeakObjectPtr<ACitizen> Customer;
	float NextCustomer = 6.f;

	// ---- Honest finder ----
	TWeakObjectPtr<ACitizen> Loser;
	int32 FoundFrancs = 0;
	float FoundTime = 0.f;
};
