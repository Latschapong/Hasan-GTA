// Grand Theft Automechatroniker

#include "HasanPhone.h"
#include "Haul.h"
#include "EdiDeals.h"
#include "Automechatroniker.h"
#include "AutoModel.h"
#include "AutoPlayerSettings.h"
#include "AutoSave.h"
#include "GameClock.h"
#include "GunSounds.h"
#include "HasanBalance.h"
#include "HasanBodyComponent.h"
#include "HasanCar.h"
#include "Rides.h"
#include "HasanCharacter.h"
#include "HasanCover.h"
#include "HasanHealth.h"
#include "HasanMelee.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "PersonActing.h"
#include "TsueriLive.h"

#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ProceduralMeshComponent.h"

namespace
{
	/** Seconds until he has it in his hand */
	constexpr float PhoneDrawTime = 0.28f;
	constexpr float NewsLength = 6.f;
	/** Messages in one chat; the oldest ones go */
	constexpr int32 MostMessages = 24;
	/** About the same thing they write only once in a while */
	constexpr float HearPause = 100.f;
	/** Mama's patience (seconds), and the short one when the whole family is awake */
	constexpr float MamaPatience = 140.f;
	constexpr float FamilyPatience = 12.f;
	/** From this step on the family is in the chat */
	constexpr int32 FamilyStep = 5;
	/** How far the phone can look at a car (cm) */
	constexpr double CheckReach = 1500.0;

	const EPhoneApp HomeApps[UHasanPhoneComponent::NumHomeRows] = { EPhoneApp::Messages, EPhoneApp::Live, EPhoneApp::Map, EPhoneApp::Bank, EPhoneApp::CarCheck, EPhoneApp::Fit, EPhoneApp::Save, EPhoneApp::Settings };
	constexpr int32 ClonerPrice = 900;
	const FPhoneReply ClonerOffer = { EContact::Edi, TEXT("One key cloner. CHF 900."), TEXT("Done. It is in your jacket. No, I will not say since when.") };
	const FPhoneReply ListAsk = { EContact::Edi, TEXT("What cars do you need?"), nullptr };
	const FPhoneReply TaxiAsk = { EContact::Taxi, TEXT("One taxi, please. Here."), nullptr };
	const FPhoneReply KevinAsk = { EContact::Kevin, TEXT("Pick me up. YOU drive."), nullptr };
	const TCHAR* const ClonerTooPoor = TEXT("Cousin. 900 francs. Not 900 feelings. Come back with money.");

	const double MapWidths[] = { 300.0, 600.0, 1500.0, 7424.0 };

	FPhoneMapDrawer& PhoneMapDrawer()
	{
		static FPhoneMapDrawer Drawer;
		return Drawer;
	}

	TFunction<FString(const UWorld* World, const FVector& Place)>& PhonePlaceFinder()
	{
		static TFunction<FString(const UWorld* World, const FVector& Place)> Finder;
		return Finder;
	}
}

void UHasanPhoneComponent::SetMapDrawer(const FPhoneMapDrawer& Drawer)
{
	PhoneMapDrawer() = Drawer;
}

const FPhoneMapDrawer& UHasanPhoneComponent::GetMapDrawer()
{
	return PhoneMapDrawer();
}

void UHasanPhoneComponent::SetPlaceFinder(const TFunction<FString(const UWorld* World, const FVector& Place)>& Finder)
{
	PhonePlaceFinder() = Finder;
}

FString UHasanPhoneComponent::FindPlaceName(const UWorld* World, const FVector& Place)
{
	const FString Name = PhonePlaceFinder() ? PhonePlaceFinder()(World, Place) : FString();
	return Name.IsEmpty() ? FString(TEXT("Schlieren")) : Name;
}

FString UHasanPhoneComponent::GetHourText(const UWorld* World)
{
	const int32 Minutes = FMath::FloorToInt32(60.0 * GameClock::GetHour(World)) % (24 * 60);
	return FString::Printf(TEXT("%02d:%02d"), Minutes / 60, Minutes % 60);
}

UHasanPhoneComponent::UHasanPhoneComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	for (float& Time : DeedTimes)
	{
		Time = -1000.f;
	}
}

AHasanCharacter* UHasanPhoneComponent::GetHasan() const
{
	return Cast<AHasanCharacter>(GetOwner());
}

void UHasanPhoneComponent::BeginPlay()
{
	Super::BeginPlay();

	IdlePause = FMath::FRandRange(70.f, 110.f);

	// ---- What was written yesterday ----
	for (int32 Index = 0; Index < PhoneLines::NumContacts; ++Index)
	{
		const EContact Who = static_cast<EContact>(Index);
		const int32 Line = PickLine(Who, EDeed::Nothing);
		if (Line != INDEX_NONE)
		{
			const FPhoneLine& Text = PhoneLines::GetMessages()[Line];
			Chats[static_cast<int32>(Who)].Messages.Add({ Text.Text, Who == EContact::Buenzli ? TEXT("07:02") : TEXT("yesterday"), false, Text.Voice, Text.Photo });
		}
	}

	Model = NewObject<UProceduralMeshComponent>(GetOwner());
	Model->SetupAttachment(GetHasan()->Body);
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Model->RegisterComponent();
	// Lies flat: X = its top, Z = its screen
	AutoModels::BuildBox(Model, FVector(7.6, 3.7, 0.42), FLinearColor(0.01f, 0.01f, 0.013f));
	{
		const TArray<FVector> Corners = { FVector(-7.2, -3.4, 0.45), FVector(7.2, -3.4, 0.45), FVector(7.2, 3.4, 0.45), FVector(-7.2, 3.4, 0.45) };
		const TArray<FVector> Outs = { FVector(0.0, 0.0, 1.0), FVector(0.0, 0.0, 1.0), FVector(0.0, 0.0, 1.0), FVector(0.0, 0.0, 1.0) };
		const TArray<FVector2D> UVs = { FVector2D(0.0, 0.0), FVector2D(1.0, 0.0), FVector2D(1.0, 1.0), FVector2D(0.0, 1.0) };
		Model->CreateMeshSection(1, Corners, { 0, 1, 2, 0, 2, 3 }, Outs, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
		AutoModels::Paint(Model, 1, FLinearColor(0.42f, 0.62f, 0.85f));
	}
	Model->SetVisibility(false);

	const TWeakObjectPtr<UHasanPhoneComponent> Weak(this);
	AutoSaves::AddPart(TEXT("Phone"),
		[Weak](UAutoSaveGame& Game)
		{
			if (Weak.IsValid())
			{
				Weak->Write(Game);
			}
		},
		[Weak](const UAutoSaveGame& Game)
		{
			if (Weak.IsValid())
			{
				Weak->Read(Game);
			}
		});
}

// ---------------------------------------------------------------------------------------------
// Messages
// ---------------------------------------------------------------------------------------------

void UHasanPhoneComponent::Report(const UWorld* World, EDeed Deed, const FVector& Place)
{
	for (TActorIterator<AHasanCharacter> It(const_cast<UWorld*>(World)); It; ++It)
	{
		if (It->Live && It->Phone)
		{
			It->Live->Note(Deed, Place);
			It->Phone->Hear(Deed);
		}
		return;
	}
}

int32 UHasanPhoneComponent::PickLine(EContact Who, EDeed About)
{
	const TArrayView<const FPhoneLine> Lines = PhoneLines::GetMessages();
	TArray<int32> Free;
	TArray<int32> All;
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		if (Lines[Index].Who == Who && Lines[Index].About == About)
		{
			All.Add(Index);
			if (!Used.Contains(Index))
			{
				Free.Add(Index);
			}
		}
	}
	if (All.Num() == 0)
	{
		return INDEX_NONE;
	}
	if (Free.Num() == 0)
	{
		// He knows them all: from the beginning
		Used.RemoveAll([&All](int32 Index) { return All.Contains(Index); });
		Free = All;
	}
	const int32 Chosen = Free[FMath::RandRange(0, Free.Num() - 1)];
	Used.Add(Chosen);
	return Chosen;
}

void UHasanPhoneComponent::Send(EContact Who, EDeed About, float Wait)
{
	// One thing at a time from everybody
	if (Coming.ContainsByPredicate([Who](const FComing& Each) { return Each.Who == Who; }))
	{
		return;
	}
	const int32 Line = PickLine(Who, About);
	if (Line != INDEX_NONE)
	{
		Coming.Add({ Who, Line, FString(), Wait });
	}
}

void UHasanPhoneComponent::Hear(EDeed Deed)
{
	const int32 Kind = static_cast<int32>(Deed);
	const float Now = GetWorld()->GetTimeSeconds();
	if (Deed == EDeed::Nothing || Now - DeedTimes[Kind] < HearPause)
	{
		return;
	}
	DeedTimes[Kind] = Now;

	// Whoever has something to say about it. Not all at once
	TArray<EContact> Willing;
	for (int32 Index = 0; Index < PhoneLines::NumContacts; ++Index)
	{
		const EContact Who = static_cast<EContact>(Index);
		if (PhoneLines::GetMessages().ContainsByPredicate([Who, Deed](const FPhoneLine& Line) { return Line.Who == Who && Line.About == Deed; }))
		{
			Willing.Add(Who);
		}
	}
	// Somebody hears it first, and tells Mama. While he is streamed there is no time to lose
	const float First = Deed == EDeed::Stream ? 3.f : FMath::FRandRange(14.f, 26.f);
	for (int32 Num = 0; Num < 2 && Willing.Num() > 0; ++Num)
	{
		const int32 Index = FMath::RandRange(0, Willing.Num() - 1);
		Send(Willing[Index], Deed, First + Num * FMath::FRandRange(18.f, 35.f));
		Willing.RemoveAt(Index);
	}
}

void UHasanPhoneComponent::Arrive(EContact Who, const FPhoneMessage& Message, bool bWantsAnswer)
{
	FPhoneChat& Chat = Chats[static_cast<int32>(Who)];
	Chat.Messages.Add(Message);
	if (Chat.Messages.Num() > MostMessages)
	{
		Chat.Messages.RemoveAt(0);
	}
	Chat.bOpen = Chat.bOpen || bWantsAnswer;
	ArrivePause = 5.f;
	if (bOpen && App == EPhoneApp::Chat && Partner == Who)
	{
		return; // he reads it already
	}
	++Chat.Unread;
	NewsFrom = Who;
	NewsTime = NewsLength;
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Buzz, GetOwner()->GetActorLocation(), 0.5f);
	AHasanCharacter::Rumble(GetWorld(), 0.16f, 0.35f);
}

void UHasanPhoneComponent::Bring(EContact Who, const TCHAR* Text, int32 Voice)
{
	FPhoneMessage Message;
	Message.Text = Text;
	Message.Hour = GetHourText(GetWorld());
	Message.Voice = Voice;
	Arrive(Who, Message, false);
}

bool UHasanPhoneComponent::IsFamilyIn() const
{
	return MamaStep > FamilyStep;
}

void UHasanPhoneComponent::UpdateMama(float DeltaTime)
{
	const TArrayView<const TCHAR* const> Waits = PhoneLines::GetMamaWaits();
	if (!GetChat(EContact::Mama).bOpen || MamaStep >= Waits.Num())
	{
		return;
	}
	MamaTime += DeltaTime;
	if (MamaTime > (MamaStep > FamilyStep ? FamilyPatience : MamaPatience) && ArrivePause <= 0.f)
	{
		MamaTime = 0.f;
		Arrive(EContact::Mama, { Waits[MamaStep], GetHourText(GetWorld()) }, true);
		++MamaStep;
	}
}

void UHasanPhoneComponent::AddEdiReplies(EContact Who, TArray<const FPhoneReply*>& Out) const
{
	if (Who != EContact::Edi)
	{
		return;
	}
	const AEdiDeals* Deals = AEdiDeals::Find(GetWorld());
	if (Deals && Deals->GetListNumber() != ListRead)
	{
		Out.Add(&ListAsk);
	}
	if (bClonerOffered && !bCloner)
	{
		Out.Add(&ClonerOffer);
	}
}

void UHasanPhoneComponent::AddRideReplies(EContact Who, TArray<const FPhoneReply*>& Out) const
{
	if (Who == EContact::Taxi)
	{
		Out.Add(&TaxiAsk);
	}
	else if (Who == EContact::Kevin)
	{
		Out.Add(&KevinAsk);
	}
}

void UHasanPhoneComponent::OfferCloner()
{
	if (!bClonerOffered)
	{
		bClonerOffered = true;
		Bring(EContact::Edi, TEXT("You pull at a car that is smarter than you. I have a box that tells it you are its key. CHF 900, family price. Write me."));
	}
}

void UHasanPhoneComponent::GetReplies(EContact Who, TArray<const FPhoneReply*>& Out) const
{
	Out.Reset();
	if (!GetChat(Who).bOpen)
	{
		AddEdiReplies(Who, Out);
		AddRideReplies(Who, Out);
		return;
	}
	for (const FPhoneReply& Reply : PhoneLines::GetReplies())
	{
		if (Reply.Who == Who)
		{
			Out.Add(&Reply);
		}
	}
	AddEdiReplies(Who, Out);
	AddRideReplies(Who, Out);
}

void UHasanPhoneComponent::ReplyTo(int32 Index)
{
	TArray<const FPhoneReply*> Replies;
	GetReplies(Partner, Replies);
	if (!Replies.IsValidIndex(Index))
	{
		return;
	}
	FPhoneChat& Chat = Chats[static_cast<int32>(Partner)];
	const bool bBuys = Replies[Index] == &ClonerOffer;
	const bool bAsks = Replies[Index] == &ListAsk;
	const bool bRide = Replies[Index] == &TaxiAsk || Replies[Index] == &KevinAsk;
	Chat.bOpen = Chat.bOpen && (bBuys || bAsks || bRide);
	Chat.Messages.Add({ Replies[Index]->Text, GetHourText(GetWorld()), true });
	const TCHAR* Back = Replies[Index]->Back;
	const AEdiDeals* Deals = bAsks ? AEdiDeals::Find(GetWorld()) : nullptr;
	if (Deals)
	{
		ListRead = Deals->GetListNumber();
		Coming.Add({ Partner, INDEX_NONE, Deals->GetList(), FMath::FRandRange(3.f, 6.f) });
	}
	if (bRide)
	{
		ARides* Rides = ARides::Get(GetWorld());
		Back = Rides ? Rides->Order(Partner == EContact::Taxi ? ERideKind::Taxi : ERideKind::Kevin) : nullptr;
	}
	if (bBuys)
	{
		bCloner = GetHasan()->Wallet->Pay(ClonerPrice, /*bAtTill*/ false);
		Back = bCloner ? Back : ClonerTooPoor;
	}
	if (Partner == EContact::Mama)
	{
		// She is only at ease again if he has let her wait
		Back = IsFamilyIn() ? PhoneLines::GetMamaBigRelief() : MamaStep > 0 ? PhoneLines::GetMamaRelief() : nullptr;
		MamaStep = 0;
		MamaTime = 0.f;
	}
	if (Back)
	{
		Coming.Add({ Partner, INDEX_NONE, Back, FMath::FRandRange(3.f, 6.f) });
	}
}

int32 UHasanPhoneComponent::CountUnread() const
{
	int32 Num = 0;
	for (const FPhoneChat& Chat : Chats)
	{
		Num += Chat.Unread;
	}
	return Num;
}

const FPhoneMessage* UHasanPhoneComponent::GetNews(EContact& OutWho, float& OutShown) const
{
	const FPhoneChat& Chat = GetChat(NewsFrom);
	if (NewsTime <= 0.f || Chat.Messages.Num() == 0)
	{
		return nullptr;
	}
	OutWho = NewsFrom;
	OutShown = FMath::SmoothStep(0.f, 1.f, FMath::Min((NewsLength - NewsTime) / 0.3f, NewsTime / 0.3f));
	return &Chat.Messages.Last();
}

// ---------------------------------------------------------------------------------------------
// In his hand
// ---------------------------------------------------------------------------------------------

EPhoneApp UHasanPhoneComponent::GetHomeApp(int32 Index)
{
	return HomeApps[FMath::Clamp(Index, 0, NumHomeRows - 1)];
}

bool UHasanPhoneComponent::CanHold() const
{
	const AHasanCharacter* Hasan = GetHasan();
	return Hasan->GetController() && Hasan->GetDownTime() < 0.f && Hasan->GetWakingUp() <= 0.f && !Hasan->GetOpenTrunk() && !Hasan->IsRolling() && !Hasan->IsClimbing() && !Hasan->HasSurrendered()
		&& !Hasan->Balance->IsBusy() && !Hasan->Body->IsBusyWithCar() && !Hasan->Weapons->IsWheelOpen() && !Hasan->Melee->IsCarrying() && !Hasan->Haul->IsCarrying() && !Hasan->Melee->IsHolding() && !Hasan->Cover->IsOn()
		&& Hasan->GetCharacterMovement()->IsMovingOnGround();
}

bool UHasanPhoneComponent::Open()
{
	if (bOpen || !CanHold())
	{
		return false;
	}
	bOpen = true;
	LastHealth = GetHasan()->Health->GetPart();
	Enter(EPhoneApp::Home);
	// Straight to what has just come
	if (NewsTime > 0.f)
	{
		Partner = NewsFrom;
		Enter(EPhoneApp::Chat);
	}
	NewsTime = 0.f;
	return true;
}

void UHasanPhoneComponent::Close()
{
	bOpen = false;
}

void UHasanPhoneComponent::Enter(EPhoneApp NewApp)
{
	UTsueriLiveComponent* Live = GetHasan()->Live;
	Answer.Reset();
	if (NewApp == EPhoneApp::Live && Live->IsStreamed() && App != EPhoneApp::Stream)
	{
		NewApp = EPhoneApp::Stream; // the thing everybody looks at now
	}
	App = NewApp;
	Row = 0;
	Checked = nullptr;
	CheckTime = 0.f;
	if (App == EPhoneApp::Chat)
	{
		Chats[static_cast<int32>(Partner)].Unread = 0;
	}
	if (App == EPhoneApp::Live)
	{
		Live->MarkSeen();
	}
}

int32 UHasanPhoneComponent::CountRows() const
{
	switch (App)
	{
	case EPhoneApp::Home:
		return NumHomeRows;
	case EPhoneApp::Messages:
		return PhoneLines::NumContacts;
	case EPhoneApp::Chat:
	{
		TArray<const FPhoneReply*> Replies;
		GetReplies(Partner, Replies);
		return Replies.Num();
	}
	case EPhoneApp::Live:
		return GetHasan()->Live->CountPosts();
	case EPhoneApp::Settings:
		return UAutoPlayerSettings::NumSettings;
	case EPhoneApp::Fit:
		return 2; // two pages
	default:
		return 1;
	}
}

void UHasanPhoneComponent::Step(int32 Way)
{
	if (!bOpen)
	{
		return;
	}
	if (App == EPhoneApp::Map)
	{
		MapZoom = FMath::Clamp(MapZoom + Way, 0, static_cast<int32>(UE_ARRAY_COUNT(MapWidths)) - 1);
		return;
	}
	const int32 Num = CountRows();
	if (Num > 0)
	{
		// A feed has an end, a menu goes round
		Row = App == EPhoneApp::Live ? FMath::Clamp(Row + Way, 0, Num - 1) : (Row + Way + Num) % Num;
	}
}

void UHasanPhoneComponent::Confirm()
{
	if (!bOpen || Shown < 0.5f)
	{
		return;
	}
	AHasanCharacter* Hasan = GetHasan();
	switch (App)
	{
	case EPhoneApp::Home:
		Enter(GetHomeApp(Row));
		break;

	case EPhoneApp::Messages:
		Partner = static_cast<EContact>(Row);
		Enter(EPhoneApp::Chat);
		break;

	case EPhoneApp::Chat:
		ReplyTo(Row);
		Row = 0;
		break;

	case EPhoneApp::Stream:
		Enter(EPhoneApp::Live);
		break;

	case EPhoneApp::Live:
		Row = FMath::Min(Row + 1, FMath::Max(0, CountRows() - 1));
		break;

	case EPhoneApp::Bank:
	{
		const int32 Before = Hasan->Wallet->GetUnpaid();
		Hasan->Wallet->PayFines();
		const int32 Left = Hasan->Wallet->GetUnpaid();
		Answer = Before == 0 ? TEXT("There is nothing to pay. We are almost disappointed.")
			: Left == 0 ? TEXT("Paid. You are a good citizen again.")
			: Left < Before ? TEXT("A part is paid. We wait for the rest.")
			: TEXT("Declined. Your account laughed.");
		break;
	}

	case EPhoneApp::Save:
		Answer = AutoSaves::Save(GetWorld(), /*bAuto*/ false) ? FString::Printf(TEXT("Saved at %s."), *GetHourText(GetWorld())) : FString(TEXT("Not now. Find a quiet place first."));
		break;

	case EPhoneApp::Settings:
		UAutoPlayerSettings::Get()->Next(static_cast<ESetting>(Row));
		if (static_cast<ESetting>(Row) == ESetting::Rumble)
		{
			AHasanCharacter::Rumble(GetWorld(), 0.5f, 0.25f);
		}
		break;

	case EPhoneApp::CarCheck:
		break;

	case EPhoneApp::Fit:
		Row = 1 - Row;
		break;

	case EPhoneApp::Map:
		MapZoom = (MapZoom + 1) % UE_ARRAY_COUNT(MapWidths);
		break;
	}
}

void UHasanPhoneComponent::GoBack()
{
	switch (App)
	{
	case EPhoneApp::Home:
		Close();
		break;

	case EPhoneApp::Chat:
		Enter(EPhoneApp::Messages);
		Row = static_cast<int32>(Partner);
		break;

	default:
	{
		const EPhoneApp Before = App == EPhoneApp::Stream ? EPhoneApp::Live : App;
		Enter(EPhoneApp::Home);
		for (int32 Index = 0; Index < NumHomeRows; ++Index)
		{
			Row = GetHomeApp(Index) == Before ? Index : Row;
		}
		break;
	}
	}
}

void UHasanPhoneComponent::UpdateCheck(float DeltaTime)
{
	// ---- What he points at: the car closest to the middle of the picture ----
	const AHasanCharacter* Hasan = GetHasan();
	const FVector Eye = Hasan->FollowCamera->GetComponentLocation();
	const FVector Ahead = Hasan->FollowCamera->GetForwardVector();
	AHasanCar* Best = nullptr;
	double BestScore = 1.0;
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		const FVector Way = It->GetActorLocation() - Eye;
		const double Far = FVector::Dist2D(It->GetActorLocation(), Hasan->GetActorLocation());
		// A car is wide when it is near. The one he has already stays a little longer
		const double Angle = FMath::Acos(FMath::Clamp(FVector::DotProduct(Way.GetSafeNormal(), Ahead), -1.0, 1.0));
		const double Score = Angle / (0.12 + 260.0 / FMath::Max(260.0, Way.Size())) - (*It == Checked.Get() ? 0.15 : 0.0);
		if (Far < CheckReach && Score < BestScore)
		{
			Best = *It;
			BestScore = Score;
		}
	}
	if (Best != Checked.Get())
	{
		Checked = Best;
		CheckTime = 0.f;
		Answer.Reset();
	}
	const bool bKnew = CheckTime >= CheckLength;
	CheckTime = Best ? CheckTime + DeltaTime : 0.f;
	if (!bKnew && CheckTime >= CheckLength)
	{
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, Hasan->GetActorLocation(), 0.4f);
	}
}

double UHasanPhoneComponent::GetMapWidth() const
{
	return MapWidths[MapZoom];
}

void UHasanPhoneComponent::UpdateModel()
{
	const AHasanCharacter* Hasan = GetHasan();
	const bool bInHand = bOpen && Shown > 0.45f && Hasan->Body->IsVisible();
	if (Model->IsVisible() != bInHand)
	{
		Model->SetVisibility(bInHand);
	}
	if (!bInHand)
	{
		return;
	}
	Model->SetWorldTransform(Hasan->Body->GetReadPlace());
}

void UHasanPhoneComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AHasanCharacter* Hasan = GetHasan();
	if (bOpen)
	{
		// Something hit him: the phone is not so important any more
		const float Health = Hasan->Health->GetPart();
		if (!CanHold() || Health < LastHealth - 0.01f)
		{
			Close();
		}
		LastHealth = Health;
	}
	if (bOpen)
	{
		Hasan->Weapons->PutAwayFor(0.3f);
		if (App == EPhoneApp::Stream)
		{
			Hasan->Live->Watch();
			if (!Hasan->Live->IsStreamed())
			{
				Enter(EPhoneApp::Live);
			}
		}
		if (App == EPhoneApp::CarCheck)
		{
			UpdateCheck(DeltaTime);
		}
		Row = FMath::Clamp(Row, 0, FMath::Max(0, CountRows() - 1));
	}
	Shown = FMath::FInterpConstantTo(Shown, bOpen ? 1.f : 0.f, DeltaTime, 1.f / PhoneDrawTime);
	Hasan->Body->SetReading(Shown);
	UpdateModel();

	// ---- Post for him ----
	NewsTime = FMath::Max(0.f, NewsTime - DeltaTime);
	ArrivePause = FMath::Max(0.f, ArrivePause - DeltaTime);
	if (Hasan->GetDownTime() >= 0.f)
	{
		return;
	}
	for (FComing& Each : Coming)
	{
		Each.Due -= DeltaTime;
	}
	const int32 Next = Coming.IndexOfByPredicate([](const FComing& Each) { return Each.Due <= 0.f; });
	if (Next != INDEX_NONE && ArrivePause <= 0.f)
	{
		const FComing Now = Coming[Next];
		Coming.RemoveAt(Next);
		if (!Now.Text.IsEmpty())
		{
			Arrive(Now.Who, { Now.Text, GetHourText(GetWorld()) }, false);
		}
		else
		{
			const FPhoneLine& Line = PhoneLines::GetMessages()[Now.Line];
			Arrive(Now.Who, { Line.Text, GetHourText(GetWorld()), false, Line.Voice, Line.Photo }, true);
		}
	}
	UpdateMama(DeltaTime);

	IdlePause -= DeltaTime;
	if (IdlePause <= 0.f)
	{
		IdlePause = FMath::FRandRange(170.f, 300.f);
		// Mama writes most of all. But not something new while she still waits
		const EContact Who = FMath::FRand() < 0.3f ? EContact::Mama : static_cast<EContact>(FMath::RandRange(0, PhoneLines::NumContacts - 1));
		if (Who != EContact::Mama || !GetChat(EContact::Mama).bOpen)
		{
			Send(Who, EDeed::Nothing, 0.f);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Saving
// ---------------------------------------------------------------------------------------------

void UHasanPhoneComponent::Write(UAutoSaveGame& Game) const
{
	for (int32 Who = 0; Who < PhoneLines::NumContacts; ++Who)
	{
		FString All;
		for (const FPhoneMessage& Message : Chats[Who].Messages)
		{
			All += FString::Printf(TEXT("%d|%d|%d|%s|%s\n"), Message.bMine ? 1 : 0, Message.Voice, static_cast<int32>(Message.Photo), *Message.Hour, *Message.Text);
		}
		Game.Texts.Add(FString::Printf(TEXT("Phone.Chat%d"), Who), All);
		Game.Numbers.Add(FString::Printf(TEXT("Phone.Unread%d"), Who), Chats[Who].Unread);
		Game.Numbers.Add(FString::Printf(TEXT("Phone.Open%d"), Who), Chats[Who].bOpen ? 1.0 : 0.0);
	}
	Game.Numbers.Add(TEXT("Phone.Mama"), MamaStep);
	Game.Numbers.Add(TEXT("Phone.Cloner"), bCloner ? 2.0 : bClonerOffered ? 1.0 : 0.0);
}

void UHasanPhoneComponent::Read(const UAutoSaveGame& Game)
{
	Close();
	Coming.Reset();
	NewsTime = 0.f;
	for (int32 Who = 0; Who < PhoneLines::NumContacts; ++Who)
	{
		const FString* All = Game.Texts.Find(FString::Printf(TEXT("Phone.Chat%d"), Who));
		if (!All)
		{
			continue; // from before he had a phone
		}
		FPhoneChat& Chat = Chats[Who];
		Chat.Messages.Reset();
		TArray<FString> Lines;
		All->ParseIntoArray(Lines, TEXT("\n"));
		for (const FString& Line : Lines)
		{
			FString Parts[5];
			FString Rest = Line;
			for (int32 Part = 0; Part < 4; ++Part)
			{
				FString Behind;
				if (!Rest.Split(TEXT("|"), &Parts[Part], &Behind))
				{
					break;
				}
				Rest = Behind;
			}
			Chat.Messages.Add({ Rest, Parts[3], Parts[0] == TEXT("1"), FCString::Atoi(*Parts[1]), static_cast<EKevinPhoto>(FMath::Clamp(FCString::Atoi(*Parts[2]), 0, 4)) });
		}
		const double* Unread = Game.Numbers.Find(FString::Printf(TEXT("Phone.Unread%d"), Who));
		const double* Waits = Game.Numbers.Find(FString::Printf(TEXT("Phone.Open%d"), Who));
		Chat.Unread = Unread ? FMath::RoundToInt32(*Unread) : 0;
		Chat.bOpen = Waits && *Waits > 0.5;
	}
	const double* Mama = Game.Numbers.Find(TEXT("Phone.Mama"));
	MamaStep = Mama ? FMath::RoundToInt32(*Mama) : 0;
	const double* Cloner = Game.Numbers.Find(TEXT("Phone.Cloner"));
	bCloner = Cloner && *Cloner > 1.5;
	bClonerOffered = Cloner && *Cloner > 0.5;
	MamaTime = 0.f;
}
