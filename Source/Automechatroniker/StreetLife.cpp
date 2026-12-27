// Grand Theft Automechatroniker

#include "StreetLife.h"
#include "CashMachine.h"
#include "Citizen.h"
#include "HasanCharacter.h"
#include "HasanSkills.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "Mission.h"
#include "PersonActing.h"
#include "PersonModels.h"
#include "Pickpocket.h"
#include "Police.h"
#include "StreetPeople.h"
#include "UsePlace.h"
#include "Villa.h"

#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	/** Up to here one understands every word (cm) */
	constexpr double ChatEar = 1050.0;
	constexpr double ChatPrivate = 260.0;
	constexpr double ChatForget = 7500.0;
	constexpr int32 MaxChatLines = 6;

	struct FStreetTopic
	{
		/** They take turns. Null: nothing more to say */
		const TCHAR* Lines[MaxChatLines];
	};

	const FStreetTopic StreetTopics[] = {
		{ { TEXT("Häsch ghört? De Müller het s Altglas am Sunntig entsorgt."), TEXT("Am SUNNTIG?!"), TEXT("Am Mittag. Mit Gschirr."), TEXT("De het doch Chind!"), TEXT("Ich ha s de Verwaltig gschickt. Mit Foto."), nullptr } },
		{ { TEXT("Mir händ jetzt e Wohnig gfunde."), TEXT("Nei! Wie viel?"), TEXT("Drü-zwei. Ohni Näbechoste."), TEXT("Für vier Zimmer?"), TEXT("Für es Zimmer. Aber mit Blick uf vier."), nullptr } },
		{ { TEXT("Min Sohn macht jetzt e Lehr als Automech."), TEXT("Oh. Das tuet mir leid."), TEXT("Nei nei, er wott das."), TEXT("Das säged s am Afang alli."), nullptr, nullptr } },
		{ { TEXT("Ich bin geschter z Dütschland go iichaufe."), TEXT("Und, billig?"), TEXT("Zwänzg Franke gspart!"), TEXT("Und s Benzin?"), TEXT("Drissg. Aber es gaht ums Prinzip."), nullptr } },
		{ { TEXT("Hüt isch de Zug drü Minute z spaat cho."), TEXT("Hör uf. Drü?"), TEXT("Eine het gschraue."), TEXT("Mit Rächt. Als Nächschts chunnt d Anarchie."), nullptr, nullptr } },
		{ { TEXT("Kennsch dä mit de Brülle und em Hoodie?"), TEXT("Dä vo de Garage?"), TEXT("Dä het mim Auto uf d Huube gschlage und gseit: \"Tönt guet.\""), TEXT("Und?"), TEXT("Sächshundert Franke."), nullptr } },
		{ { TEXT("Ich mach jetzt Yoga."), TEXT("Isch das nöd gfährlich?"), TEXT("Nume wänn d Nachberin zueluegt."), TEXT("Und, was bringt s?"), TEXT("Sit em Ziischtig chum ich nüm zum Bett uus."), nullptr } },
		{ { TEXT("D Chrankekasse isch wider ufegange."), TEXT("Bi mir au. Ich bin jetzt nüm chrank."), TEXT("Gaht das?"), TEXT("Muess. Franchise zwei-füf."), nullptr, nullptr } } };

	/** Whoever listens knows where nobody is at home. The last line says it so that everybody understands it */
	const FStreetTopic StreetTips[] = {
		{ { TEXT("S Hüsli vo de Zürchers isch die Wuche läär, gäll."), TEXT("Malediive. Scho s dritt Mal."), TEXT("Und de neu Fernseh staht im Stube-Fänschter wie im Museum."), TEXT("Händ die kei Alarm?"), TEXT("Nume es Schild, wo druf staht, sie hebed eine."), nullptr } },
		{ { TEXT("Mini Schwöschter isch in Ferie, ich sött d Pflanze güüsse."), TEXT("Und, machsch s?"), TEXT("Nei. De Schlüssel han ich au verlore."), TEXT("Und ihres Huus?"), TEXT("Staht eifach da. Bis am Sunntig."), nullptr } } };

	const TCHAR* const HushLines[] = { TEXT("Psst! Da losed eine zue."), TEXT("Isch öppis?"), TEXT("Lueg nöd ane. Er lueget. Lueg nöd ane."), TEXT("Chan ich Ihne hälfe, junge Maa?") };
	const TCHAR* const ThanksLines[] = { TEXT("Danke! Es git no ehrlichi Lüüt! Sogar i dem Hoodie!"), TEXT("Alles no da! Sogar d Punktecharte! Da, für Sie."), TEXT("Merci! Ich ha scho s Schlimmschte über Sie dänkt.") };
}

AStreetLife::AStreetLife()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

AStreetLife* AStreetLife::Find(const UWorld* World)
{
	for (TActorIterator<AStreetLife> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

AStreetLife* AStreetLife::Get(UWorld* World)
{
	AStreetLife* Already = World ? Find(World) : nullptr;
	if (Already || !World)
	{
		return Already;
	}
	AStreetLife* Life = World->SpawnActor<AStreetLife>(AStreetLife::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, FActorSpawnParameters());
	if (Life)
	{
		const TWeakObjectPtr<AStreetLife> Self(Life);
		FUsePlace Finder;
		Finder.Owner = Life;
		Finder.GetHint = [Self](const AHasanCharacter& Hasan) { return Self.IsValid() ? Self->FindHint(Hasan) : FString(); };
		Finder.Use = [Self](AHasanCharacter& Hasan) { return Self.IsValid() && Self->GiveBack(Hasan); };
		UsePlaces::Add(Finder);
	}
	return Life;
}

bool AStreetLife::IsFree(const AHasanCharacter& Hasan) const
{
	const AMissions* Story = AMissions::Find(GetWorld());
	const APolice* Police = APolice::Find(GetWorld());
	return !Street->IsHasanDriving() && !Hasan.IsFrozen() && Hasan.GetDownTime() < 0.f && !(Story && (Story->IsInScene() || Story->GetPhase() != EMissionPhase::Free)) && !(Police && Police->GetStars() > 0);
}

void AStreetLife::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Street = AStreetPeople::Find(GetWorld());
	if (!Street || !Street->GetHasan())
	{
		return;
	}
	UpdateChat(DeltaSeconds);
	UpdateThief(DeltaSeconds);
	UpdateCustomer(DeltaSeconds);
	FoundTime -= DeltaSeconds;
}

// ---------------------------------------------------------------------------------------------
// Two people talk
// ---------------------------------------------------------------------------------------------

bool AStreetLife::StartChat(const FVector& Ground, float Yaw, bool bTip)
{
	Street = AStreetPeople::Get(GetWorld());
	EndChat();
	const FVector Along = FRotator(0.0, Yaw, 0.0).Vector();
	const int32 First = FMath::RandRange(0, PersonModels::Num - 1);
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const FVector Side = Along * (Index == 0 ? 46.0 : -46.0);
		ACitizen* Somebody = Street->Make(Ground + Side, Yaw + (Index == 0 ? 180.f : 0.f), (First + Index * 3) % PersonModels::Num, FMath::RandRange(0, 2), /*Temper: nosy*/ 1, 0);
		if (!Somebody)
		{
			EndChat();
			return false;
		}
		Somebody->Occupy(Ground - Side * 3.0 + FVector(0.0, 0.0, 150.0), EPersonAct::None, 600.f);
		Talkers[Index] = Somebody;
	}
	bTipTopic = bTip;
	Topic = FMath::RandRange(0, static_cast<int32>(bTip ? UE_ARRAY_COUNT(StreetTips) : UE_ARRAY_COUNT(StreetTopics)) - 1);
	ChatLine = 0;
	ChatPause = 1.f;
	bHeardAll = false;
	bHushed = false;
	TooClose = 0.f;
	return true;
}

void AStreetLife::EndChat()
{
	for (TWeakObjectPtr<ACitizen>& Talker : Talkers)
	{
		if (Talker.IsValid() && Talker->IsOccupied())
		{
			Talker->WaitHere(FMath::FRandRange(0.5f, 2.f));
		}
		Talker = nullptr;
	}
	NextChat = FMath::FRandRange(25.f, 55.f);
}

void AStreetLife::UpdateChat(float DeltaSeconds)
{
	const FVector Him = Street->GetHasanPlace();
	if (!Talkers[0].IsValid() || !Talkers[1].IsValid())
	{
		NextChat -= DeltaSeconds;
		FVector Ground;
		float Yaw = 0.f;
		if (NextChat <= 0.f && Street->FindSpot(2600.0, 6000.0, Ground, Yaw))
		{
			// Every third time it is worth to stand still
			StartChat(Ground, Yaw, FMath::FRand() < 0.33f);
		}
		return;
	}
	const FVector Middle = 0.5 * (Talkers[0]->GetActorLocation() + Talkers[1]->GetActorLocation());
	const double Far = (Him - Middle).Size();
	if (!Talkers[0]->IsOccupied() || !Talkers[1]->IsOccupied() || Far > ChatForget)
	{
		EndChat(); // something has happened
		return;
	}
	const FStreetTopic& Words = bTipTopic ? StreetTips[Topic] : StreetTopics[Topic];
	const AHasanCharacter& Hasan = *Street->GetHasan();
	// ---- Whoever stands beside them and stares does not hear anything ----
	TooClose = Far < ChatPrivate && !Hasan.IsSneaking() ? TooClose + DeltaSeconds : FMath::Max(0.f, TooClose - DeltaSeconds);
	if (!bHushed && TooClose > 1.6f && ChatLine > 0)
	{
		bHushed = true;
		bHeardAll = false;
		for (const TWeakObjectPtr<ACitizen>& Talker : Talkers)
		{
			Talker->LookBehind(Him);
		}
		Talkers[FMath::RandRange(0, 1)]->Say(HushLines[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(HushLines)) - 1)]);
	}
	if (bHushed)
	{
		if (Far > 520.0)
		{
			bHushed = false;
			ChatLine = 0;
			ChatPause = 2.5f;
			const FVector Partners[2] = { Talkers[1]->GetActorLocation(), Talkers[0]->GetActorLocation() };
			for (int32 Index = 0; Index < 2; ++Index)
			{
				Talkers[Index]->Occupy(Partners[Index] + FVector(0.0, 0.0, 60.0), EPersonAct::None, 600.f);
			}
		}
		return;
	}
	ChatPause -= DeltaSeconds;
	if (ChatPause > 0.f)
	{
		return;
	}
	if (ChatLine == 0)
	{
		if (Far > ChatEar)
		{
			// Nobody hears it: only the arms move
			ChatPause = FMath::FRandRange(1.5f, 3.f);
			const int32 Who = FMath::RandRange(0, 1);
			Talkers[Who]->Body->Acting.SetAct(EPersonAct::Scold);
			Talkers[1 - Who]->Body->Acting.SetAct(EPersonAct::None);
			return;
		}
		bHeardAll = true;
	}
	bHeardAll = bHeardAll && Far < ChatEar * 1.25;
	const TCHAR* Line = ChatLine < MaxChatLines ? Words.Lines[ChatLine] : nullptr;
	for (int32 Index = 0; Index < 2; ++Index)
	{
		Talkers[Index]->Body->Acting.SetAct(Line && ChatLine % 2 == Index && ChatLine % 3 != 2 ? EPersonAct::Scold : EPersonAct::None);
	}
	if (Line)
	{
		const float Seconds = 1.6f + 0.055f * FCString::Strlen(Line);
		Talkers[ChatLine % 2]->Say(Line, Seconds);
		ChatPause = Seconds + 0.25f;
		++ChatLine;
		return;
	}
	// ---- That was it. Then the next topic, because there is always one ----
	if (bHeardAll && bTipTopic)
	{
		if (AMissions* Story = AMissions::Find(GetWorld()))
		{
			Story->Decide(TEXT("EmptyHouse"), 1);
			Hasan.Weapons->Say(AVilla::TakeTip(*Story) ? TEXT("Overheard: a house is empty this week. It is on the map") : TEXT("Overheard: a house is empty this week"));
		}
	}
	bTipTopic = false;
	Topic = (Topic + FMath::RandRange(1, static_cast<int32>(UE_ARRAY_COUNT(StreetTopics)) - 1)) % static_cast<int32>(UE_ARRAY_COUNT(StreetTopics));
	ChatLine = 0;
	ChatPause = FMath::FRandRange(4.f, 7.f);
}

// ---------------------------------------------------------------------------------------------
// Thieves, and those who have something to steal
// ---------------------------------------------------------------------------------------------

APickpocket* AStreetLife::SendThief(bool bAfterHasan)
{
	Street = AStreetPeople::Get(GetWorld());
	AHasanCharacter* Hasan = Street->GetHasan();
	AActor* Victim = bAfterHasan ? static_cast<AActor*>(Hasan) : Customer.Get();
	FVector Ground;
	float Yaw = 0.f;
	if (!Victim || !Hasan || !Street->FindSpot(1100.0, 3200.0, Ground, Yaw))
	{
		return nullptr;
	}
	Thief = APickpocket::Send(GetWorld(), Ground, Victim);
	return Thief.Get();
}

void AStreetLife::UpdateThief(float DeltaSeconds)
{
	const AHasanCharacter& Hasan = *Street->GetHasan();
	if (Thief.IsValid() && Thief->IsBusy())
	{
		return;
	}
	const bool bWorthIt = IsFree(Hasan) && Hasan.Wallet->GetCash() >= 60 && !Hasan.Weapons->HasFirearm() && Street->GetPeople().Num() > 3;
	if (!bWorthIt)
	{
		return;
	}
	// The more he carries around, the more people know it
	NextThief -= DeltaSeconds * (Hasan.Wallet->GetCash() > 1500 ? 1.8f : 1.f);
	if (NextThief <= 0.f)
	{
		NextThief = SendThief(true) ? FMath::FRandRange(420.f, 900.f) : 5.f;
	}
}

ACitizen* AStreetLife::SendCustomer(const ACashMachine& Machine)
{
	Street = AStreetPeople::Get(GetWorld());
	const FVector Ground = Machine.GetCustomerPlace();
	ACitizen* Somebody = Street->Make(Ground, static_cast<float>(Machine.GetActorRotation().Yaw) + 180.f, FMath::RandRange(0, PersonModels::Num - 1), FMath::RandRange(0, 2), FMath::RandRange(0, 1), 0);
	if (Somebody)
	{
		Somebody->Occupy(Machine.GetActorLocation() + FVector(0.0, 0.0, 135.0), EPersonAct::Fiddle, FMath::FRandRange(25.f, 60.f));
		Somebody->SetPurse(20 * FMath::RandRange(4, 25), Somebody);
	}
	Customer = Somebody;
	return Somebody;
}

void AStreetLife::UpdateCustomer(float DeltaSeconds)
{
	NextCustomer -= DeltaSeconds;
	if (NextCustomer > 0.f)
	{
		return;
	}
	NextCustomer = 4.f;
	if (Customer.IsValid() && Customer->IsOccupied())
	{
		// Now and then somebody else has seen the notes too
		if (!(Thief.IsValid() && Thief->IsBusy()) && IsFree(*Street->GetHasan()) && (Customer->GetActorLocation() - Street->GetHasanPlace()).Size() < 2600.0 && FMath::FRand() < 0.05f)
		{
			SendThief(false);
		}
		return;
	}
	for (TActorIterator<ACashMachine> It(GetWorld()); It; ++It)
	{
		const FVector Place = It->GetCustomerPlace();
		const double Far = (Place - Street->GetHasanPlace()).Size();
		if (!It->IsOpen() && Far > 1500.0 && Far < 6500.0 && Street->MaxPeople > 0 && !Street->IsInView(Place + FVector(0.0, 0.0, 100.0)))
		{
			SendCustomer(**It);
			NextCustomer = FMath::FRandRange(40.f, 90.f);
			return;
		}
	}
}

// ---------------------------------------------------------------------------------------------
// The honest finder
// ---------------------------------------------------------------------------------------------

void AStreetLife::NoteFound(ACitizen* From, int32 Francs)
{
	// Whoever had to lay it down in front of his gun does not want to see him again
	if (From && From->IsCalm() && Francs > 0)
	{
		Loser = From;
		FoundFrancs = Francs;
		FoundTime = 120.f;
		if (Street && Street->GetHasan())
		{
			Street->GetHasan()->Weapons->Say(*FString::Printf(TEXT("%s that belong to somebody. Give it back, or not"), *UHasanWalletComponent::ToText(Francs)));
		}
	}
}

FString AStreetLife::FindHint(const AHasanCharacter& Hasan) const
{
	const bool bHere = FoundTime > 0.f && Loser.IsValid() && Loser->IsCalm() && !Hasan.Weapons->HasFirearm() && (Loser->GetActorLocation() - Hasan.GetActorLocation()).Size() < 210.0;
	return bHere ? FString::Printf(TEXT("E / D-pad right: give the %s back"), *UHasanWalletComponent::ToText(FoundFrancs)) : FString();
}

bool AStreetLife::GiveBack(AHasanCharacter& Hasan)
{
	if (FindHint(Hasan).IsEmpty())
	{
		return false;
	}
	FoundTime = 0.f;
	const int32 Back = FMath::Min(FoundFrancs, Hasan.Wallet->GetCash());
	const int32 Reward = 5 * FMath::Max(1, FMath::RoundToInt32(0.04f * Back));
	Hasan.Wallet->AddCash(Reward - Back);
	Hasan.Skills->Count(EHasanCount::GoodDeeds);
	Loser->Occupy(Hasan.GetActorLocation() + FVector(0.0, 0.0, 60.0), EPersonAct::None, 5.f);
	Loser->Say(ThanksLines[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(ThanksLines)) - 1)], 4.5f);
	Loser->SetPurse(0, nullptr);
	return true;
}
