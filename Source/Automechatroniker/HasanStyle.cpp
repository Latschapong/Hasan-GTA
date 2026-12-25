// Grand Theft Automechatroniker

#include "HasanStyle.h"
#include "AutoModel.h"
#include "AutoSave.h"
#include "GameClock.h"
#include "GunSounds.h"
#include "HasanBodyComponent.h"
#include "HasanCharacter.h"
#include "HasanPhone.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "Mission.h"
#include "PersonActing.h"
#include "Police.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

#include "ModelData/GlassesGoggles.inl"
#include "ModelData/GlassesHeart.inl"
#include "ModelData/GlassesSun.inl"
#include "ModelData/HatBeanie.inl"
#include "ModelData/HatBucket.inl"
#include "ModelData/HatCap.inl"
#include "ModelData/HatCowboy.inl"
#include "ModelData/HatHerdsman.inl"

namespace
{
	const FWearItem StyleTops[] = {
		{ TEXT("Hoodie, black"), 45, TEXT("Garage Bünzli, staff discount: zero per cent."), TEXT("Hasan, again the black pullover?! People will think somebody died.") },
		{ TEXT("Hoodie, navy"), 45, TEXT("Looks as if he owned a boat. Or cleaned one."), TEXT("Blue is good, zemi. You look like the captain. Eat something.") },
		{ TEXT("Hoodie, dark red"), 45, TEXT("Very practical. One can't see the ketchup. If anybody asks: ketchup."), TEXT("Red! Like your uncle before the court. Beautiful.") },
		{ TEXT("Hoodie, beige"), 45, TEXT("For people who write letters to the newspaper."), TEXT("What is this colour?? Is that a potato? Are you SICK? I am sending burek.") },
		{ TEXT("Training jacket 1991"), 120, TEXT("Rustles with every step. The whole village hears you coming."), TEXT("This jacket! Your father had one like that when I met him. Take it OFF.") },
		{ TEXT("Edelweiss shirt"), 95, TEXT("With this one you may wrestle, yodel or run for parliament."), TEXT("With flowers! Finally! Now they must give you the passport. Send me a photo from the front.") },
		{ TEXT("Motorway jacket"), 70, TEXT("Put it on, carry a ladder, and every door is open."), TEXT("You are working on the MOTORWAY now?! And Herr Bünzli knows that? Drink water!") },
		{ TEXT("Leopard"), 180, TEXT("Fake fur, real attitude. Nobody at the garage may ever see it."), TEXT("Hasan. Zemi. My heart. Did you lose a bet? Blink if somebody forces you.") } };
	const FWearItem StyleTrousers[] = {
		{ TEXT("Jeans, blue"), 60, TEXT("Oil on both knees. That's not dirt, that's experience."), nullptr },
		{ TEXT("Jeans, grey"), 60, TEXT("The same oil, but one doesn't see it."), nullptr },
		{ TEXT("Jeans, black"), 60, TEXT("For funerals, courts and the LAP."), nullptr },
		{ TEXT("Jeans, light"), 60, TEXT("Washed by 1998."), nullptr },
		{ TEXT("Training trousers"), 55, TEXT("Two stripes. The third one costs extra."), TEXT("In training trousers? To WORK? We did not come to this country for training trousers.") },
		{ TEXT("Army trousers"), 40, TEXT("Every household has a pair in the cellar. This one is from somebody's cellar."), TEXT("Is there war?? Hasan, answer. Is there war?") },
		{ TEXT("Leather trousers"), 210, TEXT("Squeak. Sticky in summer, stiff in winter, right in October."), TEXT("Leather! Expensive! And who will wash this? I ask you: WHO.") },
		{ TEXT("Painter's trousers"), 50, TEXT("Looks like work without any."), TEXT("There is paint on your trousers. Everywhere. I can see it from here.") } };
	const FWearItem StyleShoes[] = {
		{ TEXT("Trainers, white"), 80, TEXT("Were white once. Are honest now."), nullptr },
		{ TEXT("Trainers, black"), 80, TEXT("For quiet nights."), nullptr },
		{ TEXT("Work boots"), 140, TEXT("Steel toes. Doors open faster."), nullptr },
		{ TEXT("Trainers, blue and yellow"), 90, TEXT("Reduced, because nobody wanted them. Nobody was right."), nullptr },
		{ TEXT("Disco trainers"), 130, TEXT("Purple sole. Belong to a jacket from 1991."), nullptr },
		{ TEXT("Army boots"), 60, TEXT("Two weeks of blisters, then thirty years of peace."), nullptr },
		{ TEXT("Garden shoes, green"), 25, TEXT("Rubber. Frau Hufschmid has the same."), TEXT("These are the shoes of your grandmother. YOUR GRANDMOTHER, Hasan.") },
		{ TEXT("Trainers, gold"), 390, TEXT("Visible from space. So is the hole in the account."), TEXT("GOLD?! We ate beans for a year so that you walk on GOLD?") } };
	const FWearItem StyleHats[] = {
		{ TEXT("Nothing"), 0, TEXT("The hair took twenty minutes this morning. It wants to be seen."), nullptr },
		{ TEXT("Cap of the garage"), 25, TEXT("Herr Bünzli has had 300 of them made. 297 are left."), nullptr },
		{ TEXT("Woollen hat"), 30, TEXT("With a pompom. Nobody is dangerous with a pompom."), TEXT("A hat! Good! At least the ears are warm. The ears are the most important thing.") },
		{ TEXT("Fishing hat"), 35, TEXT("For fishermen, rappers and men on Mallorca."), TEXT("You look like Uncle Fatmir in Durrës. He was also lost that day.") },
		{ TEXT("Cowboy hat"), 110, TEXT("Country Night, Gstaad. There were 4'000 of them, and not one cow."), TEXT("Where is the horse? Hasan, where is the HORSE?") },
		{ TEXT("Herdsman's cap"), 65, TEXT("Hand-embroidered. Cows walk behind you, whether you want it or not."), TEXT("So small! Did they not have your size? Go back and ask for your size.") } };
	const FWearItem StyleGlasses[] = {
		{ TEXT("His own"), 0, TEXT("Minus 4.5. Without them the world is a suggestion."), nullptr },
		{ TEXT("Sunglasses"), 60, TEXT("With his prescription. Sixty francs. Somebody has made a mistake."), TEXT("Why do you hide your eyes? What have you done?") },
		{ TEXT("Hearts, pink"), 35, TEXT("Everything looks better through them. Even Schlieren."), TEXT("Hearts! Is there a girl?! What is her name? Does she cook? Who are her parents?") },
		{ TEXT("Safety goggles"), 20, TEXT("Chapter one of the apprenticeship. He never got further."), nullptr } };
	const FWearItem StyleCuts[] = {
		{ TEXT("Long, combed back"), 45, TEXT("Only the tips. Every barber has heard that, and none of them has understood it."), nullptr },
		{ TEXT("Undercut"), 38, TEXT("Long above, nothing at the sides. Like a roof without walls."), TEXT("They forgot the sides. Go back, you have paid for the whole head.") },
		{ TEXT("Short"), 32, TEXT("For the photo in the driving licence."), TEXT("Now I see your face! So thin! Are you eating?") },
		{ TEXT("Three millimetres"), 25, TEXT("The army does it for nothing, but there one has to stay for eighteen weeks."), TEXT("WHERE IS THE HAIR. Your beautiful hair. I need to sit down.") } };
	const FWearItem StyleDyes[] = {
		{ TEXT("Brown, his own"), 40, TEXT("Back to the factory settings."), nullptr },
		{ TEXT("Black"), 55, TEXT("Deep black. The pillow, too."), nullptr },
		{ TEXT("Blond"), 85, TEXT("Hurts a bit. Smells like the paint shop."), TEXT("Blond. Now you are Sven? Is Sven coming for dinner?") },
		{ TEXT("Red"), 70, TEXT("Finally goes with the beard."), nullptr },
		{ TEXT("Turquoise"), 85, TEXT("The colour is called \"Lake Lucerne in brochures\"."), TEXT("Did you fall into something? Was it the car wash? It was the car wash.") },
		{ TEXT("Pink"), 85, TEXT("Kevin will ask where one can order that."), TEXT("PINK. I have shown the photo to nobody. To NOBODY, Hasan.") },
		{ TEXT("Grey"), 70, TEXT("Forty years in one hour. Like a phone call with the tax office."), TEXT("You are older than ME now! What does this work do to you?!") },
		{ TEXT("Green"), 85, TEXT("Swimming pool in August."), TEXT("Is this mould? Hasan? Does it itch?") } };
	const FWearItem StyleBeards[] = {
		{ TEXT("Chin and moustache"), 18, TEXT("As always. Never change a running system."), nullptr },
		{ TEXT("Shaved"), 15, TEXT("Smooth as a Göppel before the first winter."), TEXT("My baby! Twelve years old again! Now also the hair.") },
		{ TEXT("Schnauz"), 20, TEXT("Every second policeman over fifty will greet you."), TEXT("A moustache! Like your grandfather! He was also always in trouble.") },
		{ TEXT("Full beard, trimmed"), 24, TEXT("Says: I own an axe. He owns a 13 spanner."), nullptr },
		{ TEXT("Untamed"), 0, TEXT("Only time can do that, and a certain indifference."), TEXT("Are you living in the FOREST? Kevin lives in the forest. You live in a garage. Shave.") },
		{ TEXT("A line along the jaw"), 28, TEXT("Drawn with a ruler. 2004 is back, and nobody had asked for it."), TEXT("There is something on your face, zemi. A pen? Did somebody draw on you?") } };

	constexpr float NoticeFrom = 1.f;
	const TCHAR* const StyleNames[] = { TEXT("Top"), TEXT("Trousers"), TEXT("Shoes"), TEXT("Head"), TEXT("Glasses"), TEXT("Cut"), TEXT("Colour"), TEXT("Beard") };
	static_assert(UE_ARRAY_COUNT(StyleNames) == static_cast<int32>(EWear::Num));
	enum EStyleBeard : int32
	{
		BeardOwn,
		BeardShaved,
		BeardSchnauz,
		BeardFull,
		BeardWild,
		BeardLine
	};
}

// ---------------------------------------------------------------------------------------------
// What there is
// ---------------------------------------------------------------------------------------------

TArrayView<const FWearItem> HasanStyle::GetItems(EWear Kind)
{
	switch (Kind)
	{
	case EWear::Top: return MakeArrayView(StyleTops);
	case EWear::Trousers: return MakeArrayView(StyleTrousers);
	case EWear::Shoes: return MakeArrayView(StyleShoes);
	case EWear::Hat: return MakeArrayView(StyleHats);
	case EWear::Glasses: return MakeArrayView(StyleGlasses);
	case EWear::Cut: return MakeArrayView(StyleCuts);
	case EWear::Dye: return MakeArrayView(StyleDyes);
	default: return MakeArrayView(StyleBeards);
	}
}

const TCHAR* HasanStyle::GetName(EWear Kind)
{
	return StyleNames[FMath::Clamp(static_cast<int32>(Kind), 0, static_cast<int32>(EWear::Num) - 1)];
}

const FAutoModel* HasanStyle::GetHat(int32 Index)
{
	static const FAutoModel* const Hats[] = { nullptr, &AutoData_HatCap::Model, &AutoData_HatBeanie::Model, &AutoData_HatBucket::Model, &AutoData_HatCowboy::Model, &AutoData_HatHerdsman::Model };
	static_assert(UE_ARRAY_COUNT(Hats) == UE_ARRAY_COUNT(StyleHats));
	return Hats[FMath::Clamp(Index, 0, static_cast<int32>(UE_ARRAY_COUNT(Hats)) - 1)];
}

const FAutoModel* HasanStyle::GetGlasses(int32 Index)
{
	static const FAutoModel* const Frames[] = { nullptr, &AutoData_GlassesSun::Model, &AutoData_GlassesHeart::Model, &AutoData_GlassesGoggles::Model };
	static_assert(UE_ARRAY_COUNT(Frames) == UE_ARRAY_COUNT(StyleGlasses));
	return Frames[FMath::Clamp(Index, 0, static_cast<int32>(UE_ARRAY_COUNT(Frames)) - 1)];
}

// ---------------------------------------------------------------------------------------------
// What he has
// ---------------------------------------------------------------------------------------------

UHasanStyleComponent::UHasanStyleComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	Owned[static_cast<int32>(EWear::Top)] = 0b1111;
	Owned[static_cast<int32>(EWear::Trousers)] = 0b1111;
	Owned[static_cast<int32>(EWear::Shoes)] = 0b11;
	Owned[static_cast<int32>(EWear::Hat)] = 0b1;
	Owned[static_cast<int32>(EWear::Glasses)] = 0b1;
}

void UHasanStyleComponent::BeginPlay()
{
	Super::BeginPlay();
	Hasan = CastChecked<AHasanCharacter>(GetOwner());
	const TWeakObjectPtr<UHasanStyleComponent> Self(this);
	AutoSaves::AddPart(TEXT("Style"),
		[Self](UAutoSaveGame& Game)
		{
			if (Self.IsValid())
			{
				for (int32 Kind = 0; Kind < static_cast<int32>(EWear::Num); ++Kind)
				{
					Game.Numbers.Add(FString::Printf(TEXT("Style.Worn.%d"), Kind), Self->Worn.Parts[Kind]);
					Game.Numbers.Add(FString::Printf(TEXT("Style.Owned.%d"), Kind), Self->Owned[Kind]);
				}
				Game.Numbers.Add(TEXT("Style.BeardDays"), Self->BeardDays);
			}
		},
		[Self](const UAutoSaveGame& Game)
		{
			if (Self.IsValid())
			{
				for (int32 Kind = 0; Kind < static_cast<int32>(EWear::Num); ++Kind)
				{
					const int32 NumItems = HasanStyle::GetItems(static_cast<EWear>(Kind)).Num();
					Self->Worn.Parts[Kind] = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt32(Game.Numbers.FindRef(FString::Printf(TEXT("Style.Worn.%d"), Kind))), 0, NumItems - 1));
					Self->Owned[Kind] |= FMath::RoundToInt32(Game.Numbers.FindRef(FString::Printf(TEXT("Style.Owned.%d"), Kind)));
				}
				Self->BeardDays = static_cast<float>(Game.Numbers.FindRef(TEXT("Style.BeardDays")));
				Self->LastHour = -1.0;
				Self->Show();
			}
		});
}

int32 UHasanStyleComponent::GetHairiness(int32 Beard)
{
	return Beard == BeardShaved ? 0 : Beard == BeardFull ? 2 : Beard == BeardWild ? 3 : 1;
}

FHasanLook UHasanStyleComponent::GetLook() const
{
	// ---- Whatever the barber has drawn, after a while one doesn't see it any more ----
	FHasanLook Look = Worn;
	const int32 Beard = Worn.Get(EWear::Beard);
	const float Lead = Beard == BeardShaved ? -2.f : Beard == BeardFull ? 4.f : 0.f;
	if (BeardDays + Lead > 9.f || (Beard == BeardWild))
	{
		Look.Set(EWear::Beard, BeardWild);
	}
	else if (BeardDays + Lead > 4.f)
	{
		Look.Set(EWear::Beard, BeardFull);
	}
	else if (Beard == BeardShaved && BeardDays > NoticeFrom)
	{
		Look.Set(EWear::Beard, BeardOwn);
	}
	return Look;
}

void UHasanStyleComponent::Wear(EWear Kind, int32 Index)
{
	if (Kind == EWear::Beard)
	{
		BeardDays = 0.f;
	}
	Worn.Set(Kind, FMath::Clamp(Index, 0, HasanStyle::GetItems(Kind).Num() - 1));
	Show();
}

void UHasanStyleComponent::Show()
{
	FHasanLook Look = GetLook();
	ShownBeard = Look.Get(EWear::Beard);
	if (bOpen && Kinds.IsValidIndex(Menu.Row))
	{
		Look.Set(Kinds[Menu.Row], Tried);
		if (Room == EStyleRoom::Barber)
		{
			Look.Set(EWear::Hat, 0); // on a nail beside the mirror
		}
	}
	const int32 Beard = Look.Get(EWear::Beard);
	if (Hasan)
	{
		Hasan->Body->Dress(Look, Beard == BeardWild ? 2.6f : Beard == BeardFull ? 0.8f : 0.f);
	}
}

// ---------------------------------------------------------------------------------------------
// In front of the mirror
// ---------------------------------------------------------------------------------------------

void UHasanStyleComponent::Open(EStyleRoom NewRoom, const FVector& Ground, float Yaw, float Mirror, const TCHAR* Title)
{
	if (bOpen || !Hasan)
	{
		return;
	}
	Room = NewRoom;
	Stand = Ground;
	StandYaw = Yaw;
	MirrorFar = Mirror;
	OpenTime = 0.f;
	SaidTime = 0.f;
	Menu.Said.Reset();
	bLeaves = false;
	Paid = 0;
	Before = GetLook();
	Kinds = Room == EStyleRoom::Barber ? TArray<EWear>({ EWear::Cut, EWear::Dye, EWear::Beard }) : TArray<EWear>({ EWear::Top, EWear::Trousers, EWear::Shoes, EWear::Hat, EWear::Glasses });
	if (Room == EStyleRoom::Home)
	{
		Kinds.Add(EWear::Beard);
	}
	if (AMissions* Story = AMissions::Find(GetWorld()))
	{
		Story->PutHasan(Ground, Yaw);
	}
	Hasan->Freeze(true);
	Hasan->ActOut(Room == EStyleRoom::Barber ? EPersonAct::Lounge : EPersonAct::None);
	Hasan->Body->SetAttentive(true);
	Menu.Row = 0;
	Menu.Title = Title;
	Menu.Keys = Room == EStyleRoom::Shop ? TEXT("Left / right: try on      Enter / A: buy      Backspace / B: leave") : Room == EStyleRoom::Barber
		? TEXT("Left / right: look at it      Enter / A: do it      Backspace / B: leave") : TEXT("Left / right: try on      Enter / A: keep it on      Backspace / B: done");
	bOpen = true;
	Tried = Before.Get(Kinds[0]);
	if (!Camera)
	{
		Camera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, FActorSpawnParameters());
	}
	UpdateCamera(-1.f);
	if (APlayerController* Player = Cast<APlayerController>(Hasan->GetController()))
	{
		Player->SetViewTarget(Camera);
	}
	Describe();
	Show();
	FListMenu::Show(Hasan, &Menu);
}

void UHasanStyleComponent::Close()
{
	if (!bOpen)
	{
		return;
	}
	bOpen = false;
	FListMenu::Show(nullptr, nullptr);
	Show(); // whatever has not been paid hangs on its hook again
	Hasan->Body->SetAttentive(false);
	if (Hasan->GetDownTime() < 0.f)
	{
		AMissions* Story = bLeaves ? AMissions::Find(GetWorld()) : nullptr;
		if (Story)
		{
			Story->PutHasan(LeaveGround, LeaveYaw);
		}
		Hasan->ActOut(EPersonAct::None);
		Hasan->Freeze(false);
	}
	if (APlayerController* Player = Cast<APlayerController>(Hasan->GetController()))
	{
		Player->SetViewTarget(Hasan);
	}
	TellMama();
}

void UHasanStyleComponent::LeaveTo(const FVector& Ground, float Yaw)
{
	bLeaves = true;
	LeaveGround = Ground;
	LeaveYaw = Yaw;
}

void UHasanStyleComponent::SetSaid(const TCHAR* Words)
{
	Menu.Said = Words;
	SaidTime = 6.f;
}

bool UHasanStyleComponent::IsPossible(EWear Kind, int32 Index) const
{
	return Kind != EWear::Beard || GetHairiness(Index) <= GetHairiness(GetLook().Get(EWear::Beard));
}

bool UHasanStyleComponent::IsOffered(EWear Kind, int32 Index) const
{
	if (Room == EStyleRoom::Home)
	{
		// With his own razor he can only do two things
		return Kind == EWear::Beard ? Index == GetLook().Get(Kind) || (Index <= BeardShaved && IsPossible(Kind, Index)) : IsOwned(Kind, Index);
	}
	return Kind != EWear::Beard || Index != BeardWild || GetLook().Get(Kind) == BeardWild;
}

int32 UHasanStyleComponent::GetPrice(EWear Kind, int32 Index) const
{
	return Room == EStyleRoom::Home || (Room == EStyleRoom::Shop && IsOwned(Kind, Index)) || (Index == GetLook().Get(Kind)) ? 0 : HasanStyle::GetItems(Kind)[Index].Francs;
}

void UHasanStyleComponent::StepRow(int32 Way)
{
	Menu.Step(Way);
	Tried = GetLook().Get(Kinds[Menu.Row]);
	Describe();
	Show();
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, Stand, 0.25f);
}

void UHasanStyleComponent::StepItem(int32 Way)
{
	const EWear Kind = Kinds[Menu.Row];
	const int32 NumItems = HasanStyle::GetItems(Kind).Num();
	for (int32 Tries = 0; Tries < NumItems; ++Tries)
	{
		Tried = (Tried + Way + NumItems) % NumItems;
		if (IsOffered(Kind, Tried))
		{
			break;
		}
	}
	Describe();
	Show();
	UHasanWeaponsComponent::PlayAt(GetWorld(), Kind <= EWear::Trousers ? EGunSound::Swing : EGunSound::Click, Stand, 0.2f);
}

void UHasanStyleComponent::Confirm()
{
	const EWear Kind = Kinds[Menu.Row];
	const int32 Price = GetPrice(Kind, Tried);
	if (Tried == GetLook().Get(Kind) || !IsPossible(Kind, Tried))
	{
		return;
	}
	if (Price > 0)
	{
		if (!Hasan->Wallet->Pay(Price))
		{
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitMetal, Stand, 0.3f);
			return;
		}
		Paid += Price;
		++NumBought;
	}
	if (Kind <= EWear::Glasses)
	{
		Give(Kind, Tried);
	}
	Wear(Kind, Tried);
	if (Kind <= EWear::Trousers)
	{
		Hasan->Body->Wash(); // the new ones are clean
	}
	UHasanWeaponsComponent::PlayAt(GetWorld(), Room == EStyleRoom::Barber ? EGunSound::Pump : EGunSound::Click, Stand, 0.4f);
	Describe();
}

void UHasanStyleComponent::Describe()
{
	const int32 Money = Hasan->Wallet->GetCash() + Hasan->Wallet->GetAccount();
	const FHasanLook Look = GetLook();
	Menu.Purse = UHasanWalletComponent::ToText(Money);
	Menu.Rows.Reset();
	for (int32 Index = 0; Index < Kinds.Num(); ++Index)
	{
		const EWear Kind = Kinds[Index];
		const bool bChosen = Index == Menu.Row;
		const int32 Item = bChosen ? Tried : Look.Get(Kind);
		FListRow Line;
		Line.Name = HasanStyle::GetName(Kind);
		Line.State = bChosen ? FString::Printf(TEXT("<  %s  >"), HasanStyle::GetItems(Kind)[Item].Name) : FString(HasanStyle::GetItems(Kind)[Item].Name);
		Menu.Rows.Add(Line);
	}
	const EWear Chosen = Kinds[Menu.Row];
	const FWearItem& Item = HasanStyle::GetItems(Chosen)[Tried];
	const int32 Price = GetPrice(Chosen, Tried);
	const FString State = Tried == Look.Get(Chosen) ? FString(TEXT("On.")) : !IsPossible(Chosen, Tried) ? FString(TEXT("It has to grow first."))
		: Price > Money ? FString::Printf(TEXT("%s, too expensive."), *UHasanWalletComponent::ToText(Price)) : Price > 0 ? FString::Printf(TEXT("%s."), *UHasanWalletComponent::ToText(Price)) : FString(Chosen == EWear::Beard ? TEXT("With the razor.") : TEXT("Yours."));
	Menu.Text = State + TEXT(" ") + Item.Text;
}

void UHasanStyleComponent::UpdateCamera(float DeltaTime)
{
	const EWear Kind = Kinds.IsValidIndex(Menu.Row) ? Kinds[Menu.Row] : EWear::Top;
	const bool bHead = Kind >= EWear::Hat;
	const bool bSits = Room == EStyleRoom::Barber;
	const float Height = bSits ? 121.f : bHead ? 163.f : Kind == EWear::Shoes ? 24.f : Kind == EWear::Trousers ? 62.f : 104.f;
	// So high is the piece that has to fit into the picture
	const float High = bSits ? 50.f : bHead ? 58.f : Kind == EWear::Shoes ? 70.f : Kind == EWear::Trousers ? 145.f : 150.f;
	const float Lens = 2.f * FMath::RadiansToDegrees(FMath::Atan(0.5f * High * 16.f / 9.f / MirrorFar));
	const float Part = DeltaTime < 0.f ? 1.f : 1.f - FMath::Exp(-6.f * DeltaTime);
	LookHeight = FMath::Lerp(LookHeight, Height, Part);
	LookLens = FMath::Lerp(LookLens, Lens, Part);

	const FRotator Ahead(0.0, StandYaw, 0.0);
	const FVector Eye = Stand + Ahead.RotateVector(FVector(MirrorFar, 0.0, FMath::Lerp(118.f, LookHeight, 0.5f)));
	FRotator View = (Stand + FVector(0.0, 0.0, LookHeight) - Eye).Rotation();
	View.Yaw -= 0.19 * LookLens; // the list is on the left, so he stands on the right
	Camera->GetCameraComponent()->bConstrainAspectRatio = false;
	Camera->GetCameraComponent()->SetFieldOfView(LookLens);
	Camera->SetActorLocationAndRotation(Eye, View);
	if (!bSits)
	{
		// Turns a little to both sides, like everybody in front of a mirror
		const float Turn = (bHead ? 32.f : 48.f) * FMath::Sin(0.9f * OpenTime);
		Hasan->SetActorRotation(FRotator(0.0, StandYaw + Turn, 0.0));
	}
}

void UHasanStyleComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Hasan)
	{
		return;
	}
	// ---- The beard, day and night ----
	const double Hour = GameClock::GetHour(GetWorld());
	if (LastHour >= 0.0)
	{
		const double Passed = FMath::Fmod(Hour - LastHour + 24.0, 24.0);
		BeardDays += static_cast<float>(Passed / 24.0);
	}
	LastHour = Hour;
	if (!bOpen)
	{
		if (GetLook().Get(EWear::Beard) != ShownBeard)
		{
			Show();
		}
		return;
	}
	OpenTime += DeltaTime;
	SaidTime -= DeltaTime;
	if (SaidTime <= 0.f)
	{
		Menu.Said.Reset();
	}
	const APlayerController* Player = Cast<APlayerController>(Hasan->GetController());
	const APolice* Police = APolice::Find(GetWorld());
	switch (Player && Hasan->GetDownTime() < 0.f && !(Police && Police->IsSeen()) ? FListMenu::ReadKey(*Player) : EListKey::Back)
	{
	case EListKey::Up: StepRow(-1); break;
	case EListKey::Down: StepRow(1); break;
	case EListKey::Left: StepItem(-1); break;
	case EListKey::Right: StepItem(1); break;
	case EListKey::Ok: Confirm(); break;
	case EListKey::Back: Close(); return;
	default: break;
	}
	UpdateCamera(DeltaTime);
}

void UHasanStyleComponent::TellMama()
{
	// ---- Nobody knows who sends her the photos. She only talks about the worst thing ----
	const FHasanLook Look = GetLook();
	for (const EWear Kind : { EWear::Dye, EWear::Cut, EWear::Beard, EWear::Top, EWear::Hat, EWear::Glasses, EWear::Trousers, EWear::Shoes })
	{
		const FWearItem& Item = HasanStyle::GetItems(Kind)[Look.Get(Kind)];
		if (Look.Get(Kind) != Before.Get(Kind) && Item.Mama)
		{
			Hasan->Phone->Bring(EContact::Mama, Item.Mama, 6 + FCString::Strlen(Item.Mama) / 12);
			return;
		}
	}
}
