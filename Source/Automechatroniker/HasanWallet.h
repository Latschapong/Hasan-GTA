// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "UObject/StrongObjectPtr.h"
#include "HasanWallet.generated.h"

class UTextureRenderTarget2D;

/** What Hasan gets no stars for, but a letter. */
enum class EOffence : uint8
{
	Speed,
	/** Through the closed barriers of a railway */
	LevelCrossing,
	RedLight,
	/** He took his car out of the yard of the police, and everybody has heard it */
	YardBreakIn,
	/** He drove over the speed camera, and its last picture shows him */
	CameraKilled,
	/** He has paid in more than an apprentice can have */
	DirtyMoney
};

/** One of these, as the authorities know it */
struct FOffence
{
	EOffence Kind = EOffence::Speed;
	/** Only for Speed */
	float Kmh = 0.f;
	float Limit = 50.f;
	/** Where. May be empty */
	FString Road;
	/** The picture of the speed camera, if there is one */
	TStrongObjectPtr<UTextureRenderTarget2D> Photo;
};

/** A letter with a window envelope */
struct FOfficialLetter
{
	FString Sender;
	FString Title;
	TArray<FString> Lines;
	/** What the last line says, in red if he cannot pay */
	FString Result;
	bool bUnpaid = false;
	/** CHF */
	int32 Amount = 0;
	/** Seconds until the postman brings it */
	float Due = 0.f;
	TStrongObjectPtr<UTextureRenderTarget2D> Photo;
};

/**
 * Hasan's money, in whole francs: the notes in his pocket and his wage account. And his post, because in Switzerland a fine comes by letter:
 * one or two minutes later, when he has a quiet moment. It is taken from the account. If that is empty, there are reminders, and they cost extra.
 */
UCLASS()
class AUTOMECHATRONIKER_API UHasanWalletComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHasanWalletComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	int32 GetCash() const { return Cash; }
	int32 GetAccount() const { return Account; }
	/** Fines that he could not pay yet */
	int32 GetUnpaid() const { return Unpaid; }

	void AddCash(int32 Francs);
	/** Wages and so on. Open fines are taken from it at once. */
	void AddToAccount(int32 Francs);
	/** Cash first, the rest with the card. False: not enough, and nothing happens. bAtTill: somebody may look at the numbers of the notes */
	bool Pay(int32 Francs, bool bAtTill = true);
	/** So much of his cash is on a list at the police. Whoever pays with it at a till gives them a hint */
	int32 GetMarkedCash() const { return MarkedCash; }
	void SetMarkedCash(int32 Francs) { MarkedCash = FMath::Clamp(Francs, 0, Cash); }
	/** From his pocket to the account, and back. False: not enough. Large sums make the bank curious, and marked notes the police */
	bool PayIn(int32 Francs);
	bool Withdraw(int32 Francs);
	/** Part: 0..1 of the notes in his pocket are gone */
	void LoseCash(float Part);

	/** What he still owes the bank for a small loan */
	int32 GetLoan() const { return Loan; }
	/** Francs in cash now, Back later: a tenth of it every day, from wherever he has it. False: he has one already */
	bool Borrow(int32 Francs, int32 Back);
	/** All of it at once. False: not enough */
	bool PayBackLoan();
	void RestoreLoan(int32 NewLoan, int32 NewRate) { Loan = FMath::Max(0, NewLoan); LoanRate = FMath::Max(0, NewRate); }
	int32 GetLoanRate() const { return LoanRate; }

	/** The open fines, or as much of them as he has: first from the account, then the notes */
	void PayFines();

	/** As it was when the game was saved */
	void Restore(int32 NewCash, int32 NewAccount, int32 NewUnpaid);

	/** Somebody official has seen it. The letter is on its way. */
	void Report(const FOffence& Offence);

	/** The postman is here already (for pictures) */
	void HurryPost();

	// ---- For the screen ----
	/** The last change of his money, and for how many seconds it is still shown */
	int32 GetChange() const { return Change; }
	float GetShowTime() const { return ShowTime; }
	/** The letter he is reading, or null. OutShown: 0..1, how far it is in the picture */
	const FOfficialLetter* GetLetter(float& OutShown) const;
	/** 1240 -> "CHF 1'240" */
	static FString ToText(int32 Francs);
	/** The official price list */
	static int32 GetFine(const FOffence& Offence);

	/** How long he reads one letter (seconds) */
	static constexpr float ReadingTime = 11.f;

private:
	void Show(int32 NewChange);
	void Open(FOfficialLetter& Letter);
	/** Nobody after him, both hands free: then he looks at his post */
	bool HasQuietMoment() const;
	void SendReminder();

	/** An apprentice in the middle of the month */
	int32 Cash = 85;
	int32 Account = 1240;
	int32 Unpaid = 0;
	int32 MarkedCash = 0;
	int32 Loan = 0;
	int32 LoanRate = 0;
	/** Hours since the last rate */
	double LoanHours = 0.0;
	double LastHour = -1.0;
	void UpdateLoan();
	/** Seconds until the police know about a marked note, and where that was */
	float HintTime = -1.f;
	FVector HintPlace = FVector::ZeroVector;
	/** What he has paid in lately. The bank forgets it slowly */
	float PaidIn = 0.f;
	void NoteMarked(int32 Marked);
	int32 Reminders = 0;
	float ReminderTime = 0.f;

	int32 Change = 0;
	float ShowTime = 6.f;

	TArray<FOfficialLetter> Post;
	/** Seconds since he opened the first one, or below 0 */
	float Reading = -1.f;
	float PostPause = 0.f;
};
