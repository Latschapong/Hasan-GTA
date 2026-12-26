// Grand Theft Automechatroniker

#include "GunCounter.h"
#include "AutoModel.h"
#include "CarWash.h"
#include "GunParts.h"
#include "GunSounds.h"
#include "HasanCharacter.h"
#include "HasanHealth.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "LootBag.h"
#include "Mission.h"
#include "Police.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/GunStand.inl"

namespace
{
	struct FCounterGun
	{
		int32 Slot;
		int32 Francs;
		/** In the order of EGunPart. 0: does not exist for it */
		int32 Parts[UGunPartsComponent::NumParts];
		const TCHAR* Text;
	};

	const FCounterGun CounterGuns[] = {
		{ 1, 350, { 450, 80, 220, 120 }, TEXT("Served in Dietikon for thirty years. Was fired twice, and once it was the pistol.") },
		{ 2, 1400, { 600, 80, 240, 180 }, TEXT("Small, loud, and finished before you know it. Like every Friday.") },
		{ 3, 800, { 700, 90, 240, 250 }, TEXT("From a farmer above Einsiedeln. The cows are sad that it is gone. The foxes are not.") },
		{ 4, 2600, { 900, 90, 650, 400 }, TEXT("Every Swiss man has one in the cupboard. This one is from a man who has no cupboard any more.") },
		{ 8, 5500, { 0, 0, 0, 0 }, TEXT("Says \"stove pipe\" on the customs form. Do not use it as a stove pipe.") },
		{ 5, 400, { 0, 0, 0, 0 }, TEXT("Pull, throw, walk away slowly. The bag never gets empty, do not ask how.") },
		{ 6, 250, { 0, 0, 0, 0 }, TEXT("Makes everybody see what Kevin sees on a normal Tuesday.") },
		{ 7, 700, { 0, 0, 0, 0 }, TEXT("Sticks to everything. Really everything. Wash your hands.") } };
	constexpr int32 NumCounterGuns = UE_ARRAY_COUNT(CounterGuns);

	const TCHAR* const CounterPartTexts[] = {
		TEXT("Thirty metres away nobody hears you any more. Hits a little less hard."),
		TEXT("Shines while you aim. For cellars, forests, and other people's bedrooms."),
		TEXT("Hits better and brings everything nearer while you aim."),
		TEXT("More shots before the pause for coffee.") };

	const FTalkLine CounterOpenLines[][1] = {
		{ { ESpeaker::Edi, TEXT("You did not see this table. This table does not see you.") } },
		{ { ESpeaker::Edi, TEXT("With a permit it takes six weeks. With me it takes six seconds.") } },
		{ { ESpeaker::Edi, TEXT("All legal. In some countries. Once.") } } };
	const FTalkLine CounterSoldLines[][1] = {
		{ { ESpeaker::Edi, TEXT("Good choice. You have it from a man with a moustache. I have no moustache.") } },
		{ { ESpeaker::Edi, TEXT("Two years of warranty. For me, not for you.") } },
		{ { ESpeaker::Edi, TEXT("Do not tell your mother. SHE wanted a discount.") } } };
	const FTalkLine CounterPoorLines[][1] = {
		{ { ESpeaker::Edi, TEXT("Cousin, that is not money. That is the change of money.") } },
		{ { ESpeaker::Edi, TEXT("Bring me a car, then we talk again. A nice one.") } } };

	/** The recordings are called CounterOpen1_01 and so on */
	template <int32 Count, int32 Num>
	void CounterSay(FMissionTalk& Talk, const TCHAR* Voice, const FTalkLine (&Lines)[Count][Num], int32 Which)
	{
		Talk.Start(*FString::Printf(TEXT("%s%d"), Voice, Which % Count + 1), Lines[Which % Count]);
	}

	constexpr float CounterFadeTime = 0.25f;
	/** On the top of the table, in front of the pole of the parasol */
	const FVector CounterTable(-114.0, 350.0, 77.0);
	/** From there to where the camera is */
	const FVector CounterEye(80.0, 98.0, 82.0);

	const FTalkLine CounterWashLines[][1] = {
		{ { ESpeaker::Edi, TEXT("We are a car wash. We wash. Notes at forty degrees, without softener.") } },
		{ { ESpeaker::Edi, TEXT("Tomorrow these notes are in a kebab shop in Oerlikon. The day after, in a church.") } },
		{ { ESpeaker::Edi, TEXT("A quarter is for me. For the risk, the water, and my little brother's teeth.") } } };

	/** What Edi keeps when he swaps notes */
	constexpr float WashShare = 0.25f;
	constexpr float WashFriendShare = 0.05f;
}

AGunCounter::AGunCounter()
{
	PrimaryActorTick.bCanEverTick = true;
	Stand = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Stand"));
	RootComponent = Stand;
	Gun = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Gun"));
	Gun->SetupAttachment(Stand);
	for (UProceduralMeshComponent* Mesh : { Stand.Get(), Gun.Get() })
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetVisibility(false);
	}
}

AGunCounter* AGunCounter::Put(ACarWash* InWash)
{
	if (!InWash)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// The tilted side looks at the camera
	const double Yaw = CounterEye.Rotation().Yaw + 90.0;
	AGunCounter* Counter = InWash->GetWorld()->SpawnActor<AGunCounter>(AGunCounter::StaticClass(), InWash->ToWorld(CounterTable), FRotator(0.0, InWash->GetActorRotation().Yaw + Yaw, 0.0), Params);
	if (Counter)
	{
		Counter->Wash = InWash;
		AutoModels::Build(Counter->Stand, AutoData_GunStand::Model);
	}
	return Counter;
}

AGunCounter* AGunCounter::Find(const UWorld* World)
{
	for (TActorIterator<AGunCounter> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

FVector AGunCounter::At(double X, double Y, double Z) const
{
	return Wash.IsValid() ? Wash->ToWorld(FVector(X, Y, Z)) : GetActorLocation();
}

AHasanCharacter* AGunCounter::GetHasan() const
{
	return Missions.IsValid() ? Missions->GetHasan() : nullptr;
}

// ---------------------------------------------------------------------------------------------
// There and away again
// ---------------------------------------------------------------------------------------------

void AGunCounter::Open(AMissions* NewMissions, int32 NewMood)
{
	Missions = NewMissions;
	AHasanCharacter* Hasan = GetHasan();
	if (IsOpen() || !Hasan)
	{
		return;
	}
	bOpen = true;
	Mood = NewMood;
	PartsOf = 0;
	Menu.Row = 0;
	Menu.bAlone = true;
	FListMenu::Show(this, &Menu);
	Health = Hasan->Health->GetPart();
	Hasan->Freeze(true);
}

void AGunCounter::Close()
{
	bOpen = false;
}

void AGunCounter::Enter()
{
	AHasanCharacter* Hasan = GetHasan();
	APlayerController* Player = Hasan ? Cast<APlayerController>(Hasan->GetController()) : nullptr;
	if (!Player)
	{
		bOpen = false;
		return;
	}
	const FVector Table = Wash->ToWorld(CounterTable);
	Missions->PutHasan(At(-20.0, 268.0, 0.0), static_cast<float>((Table - At(-20.0, 268.0, 0.0)).Rotation().Yaw));
	Hasan->Freeze(true);
	if (!Camera)
	{
		Camera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, FActorSpawnParameters());
	}
	if (Camera)
	{
		// The list is on the left, so the gun is a bit to the right: see UpdateLens
		const FVector Eye = Wash->ToWorld(CounterTable + CounterEye);
		const FVector Look = Table + FVector(0.0, 0.0, 13.0);
		Camera->GetCameraComponent()->bConstrainAspectRatio = false;
		Camera->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
		Player->SetViewTarget(Camera);
	}
	bShown = true;
	Stand->SetVisibility(true);
	ShowGun();
	UpdateLens(10.f);
	CounterSay(Missions->Talk, TEXT("CounterOpen"), CounterOpenLines, Topic++);
}

void AGunCounter::Leave()
{
	bShown = false;
	Stand->SetVisibility(false, /*bPropagateToChildren*/ true);
	if (AHasanCharacter* Hasan = GetHasan())
	{
		Hasan->Freeze(false);
		if (APlayerController* Player = Cast<APlayerController>(Hasan->GetController()))
		{
			Player->SetViewTarget(Hasan);
		}
	}
}

void AGunCounter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsOpen())
	{
		return;
	}
	Menu.bList = bShown;
	Menu.Dark = Fade;
	const AHasanCharacter* Hasan = GetHasan();
	const APolice* Police = APolice::Find(GetWorld());
	if (bOpen && (!Hasan || !Wash.IsValid() || Hasan->GetDownTime() >= 0.f || Hasan->Health->GetPart() < Health - 0.01f || (Police && Police->GetStars() > 0)))
	{
		Close(); // now there are other things to do
	}
	if (bOpen != bShown)
	{
		Fade = FMath::Min(1.f, Fade + DeltaSeconds / CounterFadeTime);
		if (Fade >= 1.f)
		{
			if (bOpen)
			{
				Enter();
			}
			else
			{
				Leave();
			}
		}
		return;
	}
	Fade = FMath::Max(0.f, Fade - DeltaSeconds / CounterFadeTime);
	if (!IsOpen())
	{
		FListMenu::Show(nullptr, nullptr);
		return;
	}
	if (bShown)
	{
		UpdateLens(DeltaSeconds);
	}
	if (bShown && Fade < 0.5f)
	{
		ReadButtons();
	}
}

void AGunCounter::UpdateLens(float DeltaSeconds)
{
	if (!Camera || !Wash.IsValid())
	{
		return;
	}
	// A pistol fills the picture as well as a rifle
	const float Wanted = FMath::Clamp(0.64f * static_cast<float>(Length), 24.f, 72.f);
	Lens = FMath::FInterpTo(Lens, Wanted, DeltaSeconds, 7.f);
	const FVector Eye = Camera->GetActorLocation();
	const FVector Look = Wash->ToWorld(CounterTable + FVector(0.0, 0.0, 11.0));
	Camera->GetCameraComponent()->SetFieldOfView(Lens);
	Camera->SetActorRotation((Look - Eye).Rotation() + FRotator(0.0, -0.18 * Lens, 0.0));
}

void AGunCounter::ReadButtons()
{
	const AHasanCharacter* Hasan = GetHasan();
	const APlayerController* Player = Hasan ? Cast<APlayerController>(Hasan->GetController()) : nullptr;
	switch (Player ? FListMenu::ReadKey(*Player) : EListKey::None)
	{
	case EListKey::Up: Step(-1); break;
	case EListKey::Down: Step(1); break;
	case EListKey::Ok: Confirm(); break;
	case EListKey::Back: GoBack(); break;
	default: break;
	}
}

// ---------------------------------------------------------------------------------------------
// The list
// ---------------------------------------------------------------------------------------------

int32 AGunCounter::GetDirty() const
{
	const AHasanCharacter* Hasan = GetHasan();
	return Hasan ? Hasan->Bag->GetValue() + Hasan->Wallet->GetMarkedCash() : 0;
}

int32 AGunCounter::GetWashed() const
{
	return FMath::RoundToInt32(GetDirty() * (1.f - WashShare + WashFriendShare * Mood));
}

int32 AGunCounter::GetSlot() const
{
	static_assert(FirstRowWithoutGun == NumCounterGuns);
	return PartsOf > 0 ? PartsOf : CounterGuns[FMath::Clamp(Menu.Row, 0, NumCounterGuns - 1)].Slot;
}

void AGunCounter::Describe()
{
	const AHasanCharacter* Hasan = GetHasan();
	if (!Hasan)
	{
		return;
	}
	const UHasanWeaponsComponent& Weapons = *Hasan->Weapons;
	const int32 Money = Hasan->Wallet->GetCash() + Hasan->Wallet->GetAccount();
	Menu.Purse = UHasanWalletComponent::ToText(Money);
	Menu.Title = PartsOf > 0 ? UHasanWeaponsComponent::GetName(PartsOf) : TEXT("Below Edi's table");
	Menu.Keys = PartsOf > 0 ? TEXT("Enter / A: buy, put on, take off      Backspace / B: back") : TEXT("Enter / A: choose      Backspace / B: leave");
	Menu.Rows.Reset();
	const auto AddRow = [this, Money](const TCHAR* Name, bool bHis, const TCHAR* State, int32 Price)
	{
		FListRow Each;
		Each.Name = Name;
		Each.State = bHis ? FString(State) : UHasanWalletComponent::ToText(Price);
		Each.Look = bHis ? EListLook::Grey : Price > Money ? EListLook::Red : EListLook::Normal;
		Menu.Rows.Add(Each);
	};
	if (PartsOf > 0)
	{
		for (int32 Index = 0; Index < UGunPartsComponent::NumParts; ++Index)
		{
			const EGunPart Part = static_cast<EGunPart>(Index);
			AddRow(UGunPartsComponent::GetName(PartsOf, Part), Weapons.OwnsPart(PartsOf, Part), Weapons.HasPart(PartsOf, Part) ? TEXT("on the gun") : TEXT("in the bag"), GetPrice(PartsOf, Index));
		}
		Menu.Text = CounterPartTexts[FMath::Clamp(Menu.Row, 0, UGunPartsComponent::NumParts - 1)];
		return;
	}
	for (const FCounterGun& Each : CounterGuns)
	{
		AddRow(UHasanWeaponsComponent::GetName(Each.Slot), Weapons.IsOwned(Each.Slot), UGunPartsComponent::FitsOn(Each.Slot) ? TEXT("yours: parts") : TEXT("yours"), GetPrice(Each.Slot));
	}
	if (GetDirty() > 0)
	{
		FListRow WashRow;
		WashRow.Name = TEXT("Wash your money");
		WashRow.State = FString::Printf(TEXT("you get %s"), *UHasanWalletComponent::ToText(GetWashed()));
		Menu.Rows.Add(WashRow);
	}
	Menu.Row = FMath::Clamp(Menu.Row, 0, Menu.Rows.Num() - 1);
	Menu.Text = IsAtWash() ? TEXT("Everything in your bag, and the marked notes in your pocket. Afterwards nobody has it on a list any more. Edi keeps the rest, for the soap.")
		: CounterGuns[Menu.Row].Text;
}

int32 AGunCounter::GetPrice(int32 Slot, int32 Part) const
{
	for (const FCounterGun& Each : CounterGuns)
	{
		if (Each.Slot == Slot)
		{
			return 5 * FMath::RoundToInt32((Part == INDEX_NONE ? Each.Francs : Each.Parts[Part]) * (1.f - 0.1f * Mood) / 5.f);
		}
	}
	return 0;
}

void AGunCounter::ShowGun()
{
	const AHasanCharacter* Hasan = GetHasan();
	const int32 Slot = GetSlot();
	Describe();
	if (!Hasan || !bShown || IsAtWash())
	{
		return;
	}
	const FAutoModel& Model = AutoModels::Weapon(Slot - 1);
	if (ShownSlot != Slot)
	{
		ShownSlot = Slot;
		Gun->ClearAllMeshSections();
		AutoModels::Build(Gun, Model);
	}
	// What he has on it, and what he looks at
	UGunPartsComponent::Show(Gun, Slot, Hasan->Weapons->GetParts(Slot) | (PartsOf > 0 ? 1 << Menu.Row : 0));
	Gun->SetVisibility(true, /*bPropagateToChildren*/ true);

	// ---- It lies on the felt: on its left side, muzzle to the right ----
	FBox Bounds(ForceInit);
	const FAutoModelSection& Last = Model.Sections[Model.NumSections - 1];
	for (int32 Vertex = 0; Vertex < Last.FirstVertex + Last.NumVertices; ++Vertex)
	{
		Bounds += FVector(Model.Positions[3 * Vertex], Model.Positions[3 * Vertex + 1], Model.Positions[3 * Vertex + 2]) * Model.Scale;
	}
	const double Room = UGunPartsComponent::FitsOn(Slot) ? UGunPartsComponent::SilencerLength : 0.0;
	const FVector Middle = Bounds.GetCenter() + FVector(0.5 * Room, 0.0, 0.0);
	Length = Bounds.GetSize().X + Room;
	// The felt goes up from 3 to 17 cm over a depth of 22
	const FVector Rising = FVector(0.0, 22.0, 14.0).GetSafeNormal();
	const FVector Out(0.0, -Rising.Z, Rising.Y);
	const FQuat Lies = FRotationMatrix::MakeFromXZ(FVector(-1.0, 0.0, 0.0), Rising).ToQuat();
	const double Thick = FMath::Max(1.5, 0.5 * Bounds.GetSize().Y);
	Gun->SetRelativeLocationAndRotation(FVector(0.0, 0.0, 10.0) + Out * (Thick + 0.3) - Lies.RotateVector(Middle), Lies);
}

void AGunCounter::Step(int32 Way)
{
	Menu.Step(Way);
	ShowGun();
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, GetActorLocation(), 0.25f);
}

void AGunCounter::GoBack()
{
	if (PartsOf == 0)
	{
		Close();
		return;
	}
	PartsOf = 0;
	Menu.Row = GunRow;
	ShowGun();
}

void AGunCounter::Confirm()
{
	AHasanCharacter* Hasan = GetHasan();
	if (!Hasan || !bShown)
	{
		return;
	}
	if (IsAtWash())
	{
		const int32 Francs = GetWashed();
		const int32 Dirty = Hasan->Wallet->GetMarkedCash();
		Hasan->Bag->Clear();
		Hasan->Wallet->SetMarkedCash(0);
		Hasan->Wallet->AddCash(Francs - Dirty);
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, GetActorLocation(), 0.6f);
		CounterSay(Missions->Talk, TEXT("CounterWash"), CounterWashLines, Topic++);
		ShowGun();
		return;
	}
	UHasanWeaponsComponent& Weapons = *Hasan->Weapons;
	const int32 Slot = GetSlot();
	const EGunPart Part = static_cast<EGunPart>(Menu.Row);
	if (PartsOf == 0 && Weapons.IsOwned(Slot))
	{
		if (UGunPartsComponent::FitsOn(Slot))
		{
			GunRow = Menu.Row;
			PartsOf = Slot;
			Menu.Row = 0;
			ShowGun();
		}
		return;
	}
	if (PartsOf > 0 && Weapons.OwnsPart(Slot, Part))
	{
		Weapons.FitPart(Slot, Part, !Weapons.HasPart(Slot, Part));
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, GetActorLocation(), 0.6f);
		ShowGun();
		return;
	}
	if (!Hasan->Wallet->Pay(GetPrice(Slot, PartsOf > 0 ? Menu.Row : INDEX_NONE), /*bAtTill*/ false))
	{
		CounterSay(Missions->Talk, TEXT("CounterPoor"), CounterPoorLines, Topic++);
		return;
	}
	if (PartsOf > 0)
	{
		Weapons.GivePart(Slot, Part);
	}
	else
	{
		Weapons.Give(Slot);
	}
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Pump, GetActorLocation(), 0.6f);
	if (!Missions->Talk.IsBusy())
	{
		CounterSay(Missions->Talk, TEXT("CounterSold"), CounterSoldLines, Topic++);
	}
	ShowGun();
}
