// Grand Theft Automechatroniker

#include "HasanWallet.h"
#include "Automechatroniker.h"
#include "GameClock.h"
#include "HasanCharacter.h"
#include "HasanPhone.h"
#include "HasanWeapons.h"
#include "Police.h"

#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"

namespace
{
	constexpr float MoneyShowTime = 6.f;
	/** So much cash paid in within a day or so, and the bank writes a letter (CHF) */
	constexpr float CuriousSum = 3000.f;
	constexpr int32 BankReminder = 60;
	constexpr float CuriousForget = 2.f;
	constexpr int32 MostLetters = 6;
	constexpr int32 MostReminders = 3;
	constexpr int32 ReminderFee = 20;
	constexpr float ReminderPause = 280.f;

	/** The real Swiss fines for driving too fast, per step of 5 km/h. After the last one there is a report instead */
	constexpr int32 FinesInTown[] = { 40, 120, 250 };
	constexpr int32 FinesInCountry[] = { 40, 100, 160, 240 };
	constexpr int32 FinesOnMotorway[] = { 20, 60, 120, 180, 260 };

	int32 GetSpeedFine(float Kmh, float Limit)
	{
		const int32 Over = FMath::Max(1, FMath::FloorToInt32(Kmh - Limit));
		const int32 Step = (Over - 1) / 5;
		const int32* Fines = Limit > 90.f ? FinesOnMotorway : Limit > 60.f ? FinesInCountry : FinesInTown;
		const int32 Num = Limit > 90.f ? UE_ARRAY_COUNT(FinesOnMotorway) : Limit > 60.f ? UE_ARRAY_COUNT(FinesInCountry) : UE_ARRAY_COUNT(FinesInTown);
		// Reported: at least 400, and more the faster he was
		return Step < Num ? Fines[Step] : FMath::Min(2500, 400 + 10 * (Over - 5 * Num));
	}

	/** So fast that the law has a word for it */
	bool IsRaser(float Kmh, float Limit)
	{
		const float Over = Kmh - Limit;
		return Over >= (Limit <= 30.f ? 40.f : Limit <= 50.f ? 50.f : Limit <= 80.f ? 60.f : 80.f);
	}
}

UHasanWalletComponent::UHasanWalletComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

FString UHasanWalletComponent::ToText(int32 Francs)
{
	const int32 Size = FMath::Abs(Francs);
	const TCHAR* Sign = Francs < 0 ? TEXT("-") : TEXT("");
	return Size >= 1000 ? FString::Printf(TEXT("CHF %s%d'%03d"), Sign, Size / 1000, Size % 1000) : FString::Printf(TEXT("CHF %s%d"), Sign, Size);
}

int32 UHasanWalletComponent::GetFine(const FOffence& Offence)
{
	switch (Offence.Kind)
	{
	case EOffence::Speed:
		return GetSpeedFine(Offence.Kmh, Offence.Limit);
	case EOffence::CameraKilled:
		return 1800;
	case EOffence::YardBreakIn:
		return 760;
	case EOffence::DirtyMoney:
		return 450;
	default:
		return 250;
	}
}

void UHasanWalletComponent::Show(int32 NewChange)
{
	// Several at once are added up
	Change = ShowTime > 0.f ? Change + NewChange : NewChange;
	ShowTime = MoneyShowTime;
}

void UHasanWalletComponent::AddCash(int32 Francs)
{
	Cash = FMath::Max(0, Cash + Francs);
	MarkedCash = FMath::Min(MarkedCash, Cash);
	Show(Francs);
}

void UHasanWalletComponent::AddToAccount(int32 Francs)
{
	Account = FMath::Max(0, Account + Francs);
	Show(Francs);
	if (Unpaid > 0 && Account >= Unpaid)
	{
		Account -= Unpaid;
		Show(-Unpaid);
		Unpaid = 0;
		Reminders = 0;
	}
}

bool UHasanWalletComponent::Pay(int32 Francs, bool bAtTill)
{
	if (Francs > Cash + Account)
	{
		return false;
	}
	const int32 FromPocket = FMath::Min(Cash, Francs);
	// Nobody sorts his notes: the marked ones go out with the others
	const int32 Marked = Cash > 0 ? FMath::CeilToInt32(static_cast<float>(FromPocket) * MarkedCash / Cash) : 0;
	MarkedCash = FMath::Max(0, MarkedCash - Marked);
	if (bAtTill)
	{
		NoteMarked(Marked);
	}
	Cash -= FromPocket;
	Account -= Francs - FromPocket;
	Show(-Francs);
	return true;
}

void UHasanWalletComponent::NoteMarked(int32 Marked)
{
	if (Marked > 0 && HintTime < 0.f && FMath::FRand() < FMath::Clamp(0.25f + Marked / 250.f, 0.f, 0.9f))
	{
		HintTime = FMath::FRandRange(12.f, 26.f);
		HintPlace = GetOwner()->GetActorLocation();
	}
}

bool UHasanWalletComponent::PayIn(int32 Francs)
{
	if (Francs <= 0 || Francs > Cash)
	{
		return false;
	}
	const int32 Marked = FMath::CeilToInt32(static_cast<float>(Francs) * MarkedCash / Cash);
	MarkedCash = FMath::Max(0, MarkedCash - Marked);
	Cash -= Francs;
	NoteMarked(Marked);
	AddToAccount(Francs);
	// ---- An apprentice with so many notes: somebody at the bank has a course about that on Tuesdays ----
	const bool bCuriousBefore = PaidIn > CuriousSum;
	PaidIn += Francs;
	if (PaidIn > CuriousSum && !bCuriousBefore)
	{
		Report({ EOffence::DirtyMoney, 0.f, 50.f, FString() });
	}
	return true;
}

bool UHasanWalletComponent::Withdraw(int32 Francs)
{
	if (Francs <= 0 || Francs > Account)
	{
		return false;
	}
	Account -= Francs;
	Cash += Francs;
	Show(0);
	return true;
}

bool UHasanWalletComponent::Borrow(int32 Francs, int32 Back)
{
	if (Loan > 0)
	{
		return false;
	}
	Loan = Back;
	LoanRate = FMath::CeilToInt32(0.1f * Back);
	LoanHours = 0.0;
	AddCash(Francs);
	return true;
}

bool UHasanWalletComponent::PayBackLoan()
{
	if (Loan <= 0 || !Pay(Loan, /*bAtTill*/ false))
	{
		return false;
	}
	Loan = 0;
	return true;
}

void UHasanWalletComponent::UpdateLoan()
{
	const double Hour = GameClock::GetHour(GetWorld());
	const double Before = LastHour;
	LastHour = Hour;
	if (Loan <= 0 || Hour < 0.0 || Before < 0.0)
	{
		return;
	}
	const double Gone = FMath::Fmod(Hour - Before + 24.0, 24.0);
	// Somebody has put the clock back a bit: that is no whole day
	LoanHours += Gone < 23.0 ? Gone : 0.0;
	if (LoanHours < 24.0)
	{
		return;
	}
	LoanHours -= 24.0;
	const AHasanCharacter* Hasan = Cast<AHasanCharacter>(GetOwner());
	const int32 Rate = FMath::Min(Loan, LoanRate);
	const bool bPaid = Pay(Rate, /*bAtTill*/ false);
	Loan += bPaid ? -Rate : BankReminder;
	if (Hasan)
	{
		Hasan->Weapons->Say(*(bPaid ? FString::Printf(TEXT("The bank has taken its rate: %s, %s to go"), *ToText(Rate), *ToText(Loan))
			: FString::Printf(TEXT("No money for the bank. Reminder fee: %s"), *ToText(BankReminder))));
	}
}

void UHasanWalletComponent::LoseCash(float Part)
{
	const int32 Lost = FMath::CeilToInt32(static_cast<float>(Cash) * FMath::Clamp(Part, 0.f, 1.f));
	MarkedCash = FMath::FloorToInt32(static_cast<float>(MarkedCash) * (1.f - FMath::Clamp(Part, 0.f, 1.f)));
	if (Lost > 0)
	{
		AddCash(-Lost);
	}
}

void UHasanWalletComponent::Restore(int32 NewCash, int32 NewAccount, int32 NewUnpaid)
{
	Cash = FMath::Max(0, NewCash);
	MarkedCash = 0;
	HintTime = -1.f;
	Account = FMath::Max(0, NewAccount);
	Unpaid = FMath::Max(0, NewUnpaid);
	Reminders = 0;
	ReminderTime = ReminderPause;
	Post.Reset();
	Reading = -1.f;
	Change = 0;
	ShowTime = MoneyShowTime;
}

void UHasanWalletComponent::Report(const FOffence& Offence)
{
	if (Post.Num() >= MostLetters)
	{
		return; // even the office has a limit
	}
	FOfficialLetter& Letter = Post.AddDefaulted_GetRef();
	Letter.Amount = GetFine(Offence);
	Letter.Photo = Offence.Photo;
	Letter.Due = FMath::FRandRange(70.f, 110.f);
	if (const AHasanCharacter* Hasan = Cast<AHasanCharacter>(GetOwner()))
	{
		Hasan->Phone->Hear(EDeed::Fine);
	}
	Letter.Sender = TEXT("Kantonspolizei Tsüri, Abteilung Radar");
	Letter.Title = TEXT("Übertretungsanzeige");
	if (!Offence.Road.IsEmpty())
	{
		Letter.Lines.Add(FString::Printf(TEXT("Place: %s"), *Offence.Road));
	}
	switch (Offence.Kind)
	{
	case EOffence::Speed:
	{
		const int32 Over = FMath::FloorToInt32(Offence.Kmh - Offence.Limit);
		Letter.Lines.Add(FString::Printf(TEXT("Allowed: %d km/h. You: %d km/h."), FMath::RoundToInt32(Offence.Limit), FMath::FloorToInt32(Offence.Kmh)));
		if (IsRaser(Offence.Kmh, Offence.Limit))
		{
			Letter.Sender = TEXT("Staatsanwaltschaft Tsüri");
			Letter.Title = TEXT("Strafbefehl: Raserdelikt");
			Letter.Lines.Add(TEXT("The picture is so blurred that we"));
			Letter.Lines.Add(TEXT("first took you for a tram."));
		}
		else if (Over <= 5)
		{
			Letter.Lines.Add(TEXT("Rules are rules. We wish you"));
			Letter.Lines.Add(TEXT("a pleasant and slow day."));
		}
		else if (Over <= 15)
		{
			Letter.Lines.Add(TEXT("A snail has complained about"));
			Letter.Lines.Add(TEXT("the wind you made."));
		}
		else
		{
			Letter.Title = TEXT("Verzeigung");
			Letter.Lines.Add(TEXT("Three neighbours have confirmed it,"));
			Letter.Lines.Add(TEXT("and nobody had even asked them."));
		}
		break;
	}
	case EOffence::LevelCrossing:
		Letter.Lines.Add(TEXT("You drove through closed barriers."));
		Letter.Lines.Add(TEXT("The train was four seconds late."));
		Letter.Lines.Add(TEXT("The whole country is upset."));
		break;
	case EOffence::RedLight:
		Letter.Lines.Add(TEXT("The light was red. Red is the one"));
		Letter.Lines.Add(TEXT("at the top."));
		break;
	case EOffence::YardBreakIn:
		Letter.Sender = TEXT("Kantonspolizei Tsüri, Fahrzeugverwahrung");
		Letter.Title = TEXT("Rechnung");
		Letter.Lines.Add(TEXT("You collected your car outside the"));
		Letter.Lines.Add(TEXT("opening hours, and rather quickly."));
		Letter.Lines.Add(TEXT("CHF 380 fee, CHF 380 for the noise."));
		break;
	case EOffence::DirtyMoney:
		Letter.Sender = TEXT("Tsürcher Bank, Abteilung Fragen");
		Letter.Title = TEXT("Your deposit");
		Letter.Lines.Add(TEXT("An apprentice with so many notes. We"));
		Letter.Lines.Add(TEXT("asked your boss. He laughed, then he"));
		Letter.Lines.Add(TEXT("cried. Fee for looking away: see below."));
		break;
	case EOffence::CameraKilled:
		Letter.Title = TEXT("Rechnung");
		Letter.Lines.Add(TEXT("One speed camera, as good as new."));
		Letter.Lines.Add(TEXT("The last thing it saw was your"));
		Letter.Lines.Add(TEXT("number plate."));
		break;
	}
	UE_LOG(LogAuto, Log, TEXT("A letter about %s is on its way"), *ToText(Letter.Amount));
}

void UHasanWalletComponent::HurryPost()
{
	for (FOfficialLetter& Letter : Post)
	{
		Letter.Due = 0.f;
	}
}

void UHasanWalletComponent::PayFines()
{
	const int32 FromAccount = FMath::Clamp(Unpaid, 0, FMath::Max(0, Account));
	const int32 FromPocket = FMath::Min(Unpaid - FromAccount, Cash);
	const int32 Paid = FromAccount + FromPocket;
	if (Paid <= 0)
	{
		return;
	}
	Account -= FromAccount;
	Cash -= FromPocket;
	Unpaid -= Paid;
	Reminders = Unpaid > 0 ? Reminders : 0;
	Show(-Paid);
}

bool UHasanWalletComponent::HasQuietMoment() const
{
	const AHasanCharacter* Hasan = Cast<AHasanCharacter>(GetOwner());
	if (!Hasan || Hasan->GetDownTime() >= 0.f || Hasan->GetWakingUp() > 0.f || Hasan->GetOpenTrunk() || Hasan->Phone->IsOpen() || Hasan->Weapons->IsWheelOpen() || Hasan->Weapons->IsAiming())
	{
		return false;
	}
	const APolice* Police = APolice::Find(GetWorld());
	return !Police || Police->GetStars() == 0;
}

void UHasanWalletComponent::SendReminder()
{
	++Reminders;
	Unpaid += ReminderFee;
	FOfficialLetter& Letter = Post.AddDefaulted_GetRef();
	Letter.Sender = TEXT("Kantonspolizei Tsüri, Abteilung Inkasso");
	Letter.Title = FString::Printf(TEXT("%d. Mahnung"), Reminders);
	if (Reminders < MostReminders)
	{
		Letter.Lines.Add(TEXT("You have certainly just forgotten it."));
		Letter.Lines.Add(FString::Printf(TEXT("For this reminder we charge CHF %d."), ReminderFee));
	}
	else
	{
		Letter.Title = TEXT("Letzte Mahnung");
		Letter.Lines.Add(TEXT("We are no longer angry,"));
		Letter.Lines.Add(TEXT("only very disappointed."));
	}
	Letter.bUnpaid = true;
	Letter.Result = FString::Printf(TEXT("Open: %s"), *ToText(Unpaid));
}

void UHasanWalletComponent::Open(FOfficialLetter& Letter)
{
	if (Letter.Amount <= 0)
	{
		return; // a reminder
	}
	if (Account >= Letter.Amount)
	{
		Account -= Letter.Amount;
		Show(-Letter.Amount);
		Letter.Result = FString::Printf(TEXT("%s, taken from your wage account"), *ToText(Letter.Amount));
		return;
	}
	Unpaid += Letter.Amount;
	ReminderTime = ReminderPause;
	Letter.bUnpaid = true;
	Letter.Result = FString::Printf(TEXT("%s, and your account is empty"), *ToText(Letter.Amount));
}

void UHasanWalletComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UpdateLoan();
	ShowTime = FMath::Max(0.f, ShowTime - DeltaTime);
	Change = ShowTime > 0.f ? Change : 0;
	PostPause = FMath::Max(0.f, PostPause - DeltaTime);
	PaidIn = FMath::Max(0.f, PaidIn - CuriousForget * DeltaTime);
	if (HintTime >= 0.f)
	{
		HintTime -= DeltaTime;
		APolice* Police = HintTime < 0.f ? APolice::Get(GetWorld()) : nullptr;
		if (Police)
		{
			Police->TakeAlarm(HintPlace);
			if (const AHasanCharacter* Hasan = Cast<AHasanCharacter>(GetOwner()))
			{
				Hasan->Weapons->Say(TEXT("The till knew the number of one of your notes"));
			}
		}
	}
	for (FOfficialLetter& Letter : Post)
	{
		Letter.Due = FMath::Max(0.f, Letter.Due - DeltaTime);
	}

	if (Reading >= 0.f)
	{
		Reading += DeltaTime;
		// Something more important happens: away with it
		if (Reading < ReadingTime - 0.4f && !HasQuietMoment())
		{
			Reading = ReadingTime - 0.4f;
		}
		if (Reading >= ReadingTime)
		{
			Post.RemoveAt(0);
			Reading = -1.f;
			PostPause = 4.f;
		}
		return;
	}

	if (Unpaid > 0 && Reminders < MostReminders && Post.Num() == 0)
	{
		ReminderTime -= DeltaTime;
		if (ReminderTime <= 0.f)
		{
			ReminderTime = ReminderPause;
			SendReminder();
		}
	}
	const int32 Next = Post.IndexOfByPredicate([](const FOfficialLetter& Letter) { return Letter.Due <= 0.f; });
	if (Next != INDEX_NONE && PostPause <= 0.f && HasQuietMoment())
	{
		Post.Swap(0, Next);
		Open(Post[0]);
		Reading = 0.f;
	}
}

const FOfficialLetter* UHasanWalletComponent::GetLetter(float& OutShown) const
{
	if (Reading < 0.f || Post.Num() == 0)
	{
		OutShown = 0.f;
		return nullptr;
	}
	OutShown = FMath::SmoothStep(0.f, 1.f, FMath::Min(Reading / 0.45f, (ReadingTime - Reading) / 0.4f));
	return &Post[0];
}
