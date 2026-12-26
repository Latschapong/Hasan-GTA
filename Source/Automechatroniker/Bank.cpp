// Grand Theft Automechatroniker

#include "Bank.h"
#include "AutoModel.h"
#include "CrashEffects.h"
#include "GameClock.h"
#include "GunSounds.h"
#include "HasanCharacter.h"
#include "HasanHealth.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "LootBag.h"
#include "Mission.h"
#include "MissionCast.h"
#include "PersonActing.h"
#include "PersonModels.h"
#include "Police.h"
#include "UsePlace.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/Bank.inl"
#include "ModelData/BankDoor.inl"
#include "ModelData/CashPile.inl"
#include "ModelData/VaultDoor.inl"
#include "ModelData/VaultWheel.inl"

namespace
{
	// ---- The same numbers as in Tools/Blender/bank.py, with Y to the right ----
	constexpr double BankCounter = -10.0;
	constexpr double BankVault = -265.0;
	constexpr double VaultY = 40.0;
	constexpr double VaultZ = 108.0;
	constexpr double VaultRadius = 100.0;
	const FVector VaultHinge(-244.0, VaultY + VaultRadius + 5.0, VaultZ);
	const FVector BankTeller(-92.0, -250.0, 0.0);
	const FVector BankCustomer(58.0, -250.0, 0.0);
	const FVector BankTray(BankCounter, -250.0, 107.0);
	const FVector BankGuard(232.0, 118.0, 0.0);
	const FVector BankQueue[] = { FVector(128.0, -262.0, 0.0), FVector(150.0, 330.0, 0.0) };
	const FVector2D PilePlaces[] = { FVector2D(-368.0, 330.0), FVector2D(-368.0, 185.0), FVector2D(-368.0, -130.0), FVector2D(-368.0, -310.0) };
	constexpr double PileHeight = 64.0;

	constexpr double BankOpens = 8.5;
	constexpr double BankCloses = 17.5;
	/** Until everybody has forgotten it (s) */
	constexpr float BankClosedTime = 1500.f;
	constexpr float TillFillTime = 13.f;
	constexpr float TimeLockSeconds = 40.f;
	constexpr float GrabSeconds = 1.5f;

	constexpr int32 LoanFrancs = 2000;
	/** What he pays back for it */
	constexpr int32 LoanBack = 2400;

	const TCHAR* const TellerHelloLines[] = {
		TEXT("Grüezi, and welcome to the Kantönlibank. Do you have a number?"),
		TEXT("Grüezi. For apprentices we have a savings account. It has zero interest, but a nice card."),
		TEXT("Grüezi. Please two metres behind the line. No, the other line.") };
	const TCHAR* const TellerHandsLines[] = {
		TEXT("Oh. Do you have an appointment for this?"),
		TEXT("Jesses! I only have the morning shift!"),
		TEXT("Please don't! I'm retiring on Friday!") };
	const TCHAR* const TellerFillsLines[] = {
		TEXT("Hundreds or two hundreds? The thousands are so hard to change."),
		TEXT("May I ask where you have heard about us?"),
		TEXT("This is a fee of two per cent. I mean, it was."),
		TEXT("Some of these notes are registered. I have to tell you that, it's the law.") };
	const TCHAR* const TellerHurryLines[] = {
		TEXT("Yes! Yes! Faster is not possible, there is a form!"),
		TEXT("Please don't shout, there are customers!") };
	const TCHAR* const TellerWaitLines[] = {
		TEXT("Excuse me? Are you still robbing us?"),
		TEXT("If you look away I have to stop. For the insurance.") };
	const TCHAR* const TellerReadyLines[] = {
		TEXT("There you are. Would you like a receipt?"),
		TEXT("That is the till. For the vault you need a time lock, and good nerves.") };
	const TCHAR* const TellerLockLines[] = { TEXT("I have started the time lock. Forty seconds. It also tells the police, sorry, regulations.") };
	const TCHAR* const TellerPrivateLines[] = {
		TEXT("Excuse me! Only for staff! And for money!"),
		TEXT("Please, not behind the counter! You make the carpet dirty!") };
	const TCHAR* const TellerGunLines[] = {
		TEXT("Sir, with that thing in your hand I cannot give you a number."),
		TEXT("Would you put that away? It makes the customers nervous.") };

	const TCHAR* const GuardGivesUpLines[] = {
		TEXT("I earn 24 francs an hour. Help yourself."),
		TEXT("I only do the parking tickets here!") };
	const TCHAR* const GuardFightLines[] = {
		TEXT("At last something happens here!"),
		TEXT("Drop it, Bürschtli! I have a course for this!") };
	const TCHAR* const CustomerFearLines[] = {
		TEXT("I only wanted to change five francs!"),
		TEXT("Take the bank! Not my handbag!") };

	const TCHAR* const BankShouts[] = { TEXT("Faster! I'm on my break!"), TEXT("The big ones first!"), TEXT("No coins! My trousers are slipping already!") };
}

ABank::ABank()
{
	VaultDoor = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("VaultDoor"));
	VaultDoor->SetupAttachment(RootComponent);
	VaultDoor->SetRelativeLocation(VaultHinge);
	VaultWheel = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("VaultWheel"));
	VaultWheel->SetupAttachment(VaultDoor);
	VaultWheel->SetRelativeLocation(FVector(17.0, -VaultRadius - 5.0, 0.0));
	static const TCHAR* const PileNames[NumPiles] = { TEXT("Pile0"), TEXT("Pile1"), TEXT("Pile2"), TEXT("Pile3") };
	for (int32 Index = 0; Index < NumPiles; ++Index)
	{
		Piles[Index] = CreateDefaultSubobject<UProceduralMeshComponent>(PileNames[Index]);
		Piles[Index]->SetupAttachment(RootComponent);
		Piles[Index]->SetRelativeLocation(FVector(PilePlaces[Index].X, PilePlaces[Index].Y, PileHeight));
	}
	BagOnCounter = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("BagOnCounter"));
	BagOnCounter->SetupAttachment(RootComponent);
	BagOnCounter->SetRelativeLocationAndRotation(BankTray, FRotator(0.0, 6.0, 0.0));
	BagOnCounter->SetVisibility(false);

	StaffLamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("StaffLamp"));
	StaffLamp->SetRelativeLocation(FVector(-140.0, 40.0, 255.0));
	VaultLamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("VaultLamp"));
	VaultLamp->SetRelativeLocation(FVector(-325.0, 0.0, 255.0));
	for (UPointLightComponent* Each : { StaffLamp.Get(), VaultLamp.Get() })
	{
		Each->SetupAttachment(RootComponent);
		Each->SetLightColor(FLinearColor(1.f, 0.95f, 0.85f));
		Each->SetAttenuationRadius(700.f);
		Each->SetIntensity(4500.f);
		Each->SetCastShadows(false);
	}
}

ABank* ABank::Put(UWorld* World, const FVector& Ground, float Yaw)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<ABank>(ABank::StaticClass(), Ground, FRotator(0.0, Yaw, 0.0), Params);
}

void ABank::BeginPlay()
{
	Super::BeginPlay();
	AutoModels::Build(Place, AutoData_Bank::Model);
	Door->ClearAllMeshSections();
	AutoModels::Build(Door, AutoData_BankDoor::Model);
	AutoModels::Build(VaultDoor, AutoData_VaultDoor::Model);
	AutoModels::Build(VaultWheel, AutoData_VaultWheel::Model);
	for (const TObjectPtr<UProceduralMeshComponent>& Pile : Piles)
	{
		AutoModels::Build(Pile, AutoData_CashPile::Model);
	}
	ULootBagComponent::BuildBag(BagOnCounter);

	constexpr double HalfHigh = 0.5 * (High + 34.0);
	// ---- The counter with its glass, and the wall beside the way through ----
	AddWall(FVector(BankCounter, 0.5 * (205.0 - HalfY), 112.0), FVector(30.0, 0.5 * (205.0 + HalfY), 112.0));
	AddWall(FVector(BankCounter, 0.5 * (300.0 + HalfY), HalfHigh), FVector(8.0, 0.5 * (HalfY - 300.0), HalfHigh));
	AddWall(FVector(BankCounter, 252.0, 254.0), FVector(8.0, 48.0, 40.0));
	// ---- The wall of the vault, the round hole is a square one for him ----
	constexpr double HalfHole = 60.0;
	AddWall(FVector(BankVault, 0.5 * (VaultY - HalfHole - HalfY), HalfHigh), FVector(15.0, 0.5 * (VaultY - HalfHole + HalfY), HalfHigh));
	AddWall(FVector(BankVault, 0.5 * (VaultY + HalfHole + HalfY), HalfHigh), FVector(15.0, 0.5 * (HalfY - VaultY - HalfHole), HalfHigh));
	AddWall(FVector(BankVault, VaultY, 262.0), FVector(15.0, HalfHole, 50.0));
	AddWall(FVector(BankVault, VaultY, 10.5), FVector(37.0, HalfHole, 10.5));
	// ---- Furniture ----
	AddWall(FVector(-234.0, -205.0, 62.0), FVector(17.0, 80.0, 62.0));
	AddWall(FVector(BankCounter - 48.0, -348.0, 38.0), FVector(18.0, 24.0, 38.0));
	AddWall(FVector(150.0, HalfY - 46.0, 42.0), FVector(92.0, 38.0, 42.0));
	AddWall(FVector(250.0, 108.0, 62.0), FVector(11.0, 14.0, 62.0));
	AddWall(FVector(250.0, -60.0, 70.0), FVector(13.0, 36.0, 70.0));
	AddWall(FVector(157.0, -176.0, 50.0), FVector(82.0, 5.0, 50.0));
	for (const FVector2D& Pile : PilePlaces)
	{
		AddWall(FVector(Pile.X, Pile.Y, 45.0), FVector(23.0, 34.0, 45.0));
	}
	AddWall(FVector(-350.0, -HalfY + 60.0, 36.0), FVector(31.0, 36.0, 36.0));

	const auto MakeBox = [this](const FVector& Middle, const FVector& Half)
	{
		UBoxComponent* Box = NewObject<UBoxComponent>(this);
		Box->SetupAttachment(RootComponent);
		Box->SetRelativeLocation(Middle);
		Box->InitBoxExtent(Half);
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->SetGenerateOverlapEvents(false);
		Box->RegisterComponent();
		return Box;
	};
	VaultWall = MakeBox(FVector(BankVault + 12.0, VaultY, VaultZ), FVector(16.0, HalfHole + 4.0, VaultZ));
	OpenDoorWall = MakeBox(FVector(-228.0, VaultHinge.Y + 100.0, VaultZ), FVector(20.0, 96.0, VaultZ));

	const TWeakObjectPtr<ABank> Self(this);
	FUsePlace Counter;
	Counter.Owner = this;
	Counter.GetHint = [Self](const AHasanCharacter& Hasan) { return Self.IsValid() ? Self->FindHint(Hasan) : FString(); };
	Counter.Use = [Self](AHasanCharacter& Hasan) { return Self.IsValid() && Self->Use(Hasan); };
	Counter.GetPart = [Self]()
	{
		return !Self.IsValid() ? -1.f : Self->Grabbing >= 0 ? Self->GrabTime / GrabSeconds : Self->TimeLock >= 0.f ? 1.f - Self->TimeLock / TimeLockSeconds : Self->Raid == ERaid::Fills ? Self->Filled : -1.f;
	};
	UsePlaces::Add(Counter);
	Reopen();
}

void ABank::Reopen()
{
	SetRaid(ERaid::None);
	Filled = 0.f;
	HurryTime = 0.f;
	FearNow = 0.f;
	SuspectTime = 0.f;
	CallTime = -1.f;
	bCalled = false;
	RingTime = 0.f;
	ClosedTime = 0.f;
	TimeLock = -1.f;
	bGreeted = false;
	bBrave = FMath::FRand() < 0.5f;
	GuardMood = EGuard::Watches;
	TillFrancs = 100 * FMath::RandRange(22, 42);
	TillMarked = FMath::RoundToInt32(0.25f * TillFrancs);
	bVaultOpen = false;
	VaultSwing = 0.f;
	VaultDoor->SetRelativeRotation(FRotator::ZeroRotator);
	VaultWheel->SetRelativeRotation(FRotator::ZeroRotator);
	VaultWall->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	OpenDoorWall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	for (int32 Index = 0; Index < NumPiles; ++Index)
	{
		PileFrancs[Index] = 100 * FMath::RandRange(45, 80);
		Piles[Index]->SetVisibility(true);
	}
	BagOnCounter->SetVisibility(false);
	bDoorBroken = false;
	Door->SetVisibility(true);
}

bool ABank::IsOpenNow() const
{
	const double Hour = GameClock::GetHour(GetWorld());
	return Hour < 0.0 || (Hour >= BankOpens && Hour < BankCloses);
}

bool ABank::IsBehindCounter(const FVector& Local) const
{
	return IsInside(Local) && Local.X < BankCounter;
}

// ---------------------------------------------------------------------------------------------
// Who works here, and who waits
// ---------------------------------------------------------------------------------------------

void ABank::SendHome()
{
	Customers.Add(Guard);
	for (const TWeakObjectPtr<AMate>& Each : Customers)
	{
		if (Each.IsValid())
		{
			Each->Destroy();
		}
	}
	Customers.Reset();
	Guard = nullptr;
}

void ABank::UpdateStaff(const AHasanCharacter& Hasan, float DeltaSeconds)
{
	const double Far = (Hasan.GetActorLocation() - GetActorLocation()).Size2D();
	const bool bUntouched = Raid == ERaid::None && !bVaultOpen && !bDoorBroken;
	if (!bUntouched && Far > 8500.0)
	{
		ClosedTime -= DeltaSeconds;
		if (ClosedTime <= 0.f)
		{
			Reopen();
		}
	}
	// ---- The end of the working day: nobody stays one minute longer ----
	if (bUntouched && Clerk.IsValid() && !IsOpenNow() && Far > 1500.0)
	{
		Clerk->Destroy();
		Clerk = nullptr;
		bGreeted = false;
	}
	if (!Clerk.IsValid() && Guard.IsValid())
	{
		SendHome();
	}
	static const int32 Kinds[] = { PersonModels::Office, PersonModels::Manager, PersonModels::Senior };
	if (UpdateClerk(Hasan, Kinds, BankTeller, 0.f, /*GunSlot*/ 0, bUntouched && IsOpenNow()))
	{
		const FVector Out = ToWorld(FVector(200.0, BankTeller.Y, 120.0));
		Clerk->Stay(&Out);
		const float Yaw = static_cast<float>(GetActorRotation().Yaw);
		Guard = AMate::Make(GetWorld(), PersonModels::Heavy, ToWorld(BankGuard), Yaw + 180.f, /*GunSlot*/ 1);
		GuardMood = EGuard::Watches;
		if (Guard.IsValid())
		{
			const FVector Hall = ToWorld(FVector(60.0, 60.0, 120.0));
			Guard->Stay(&Hall);
		}
		static const int32 Waiting[] = { PersonModels::Grandma, PersonModels::Casual };
		for (int32 Index = 0; Index < 2; ++Index)
		{
			AMate* Customer = AMate::Make(GetWorld(), Waiting[Index], ToWorld(BankQueue[Index]), Yaw + 180.f);
			if (Customer)
			{
				const FVector Look = ToWorld(Index == 0 ? FVector(-90.0, -250.0, 120.0) : FVector(100.0, 440.0, 150.0));
				Customer->Stay(&Look);
				Customer->Play(Index == 0 ? EPersonAct::None : EPersonAct::Read);
				Customers.Add(Customer);
			}
		}
		StaffHealth = 0.f;
	}
}

// ---------------------------------------------------------------------------------------------
// Every picture
// ---------------------------------------------------------------------------------------------

bool ABank::IsDoorFree(const AHasanCharacter& Hasan) const
{
	// From inside always
	return bDoorBroken || ToLocal(Hasan.GetActorLocation()).X < Front || (Clerk.IsValid() && (Raid != ERaid::None || IsOpenNow()));
}

void ABank::Greet()
{
	if (Raid == ERaid::None)
	{
		SayOne(TellerHelloLines);
	}
}

void ABank::Live(AHasanCharacter& Hasan, float DeltaSeconds)
{
	UpdateStaff(Hasan, DeltaSeconds);
	UpdateRaid(Hasan, DeltaSeconds);
	UpdateGuard(Hasan, DeltaSeconds);
	UpdateAlarm(Hasan, DeltaSeconds);
	UpdateVault(DeltaSeconds);
	UpdateGrab(Hasan, DeltaSeconds);
	Lamp->SetIntensity(Clerk.IsValid() || IsOpenNow() ? 9000.f : 900.f);
	StaffLamp->SetIntensity(Clerk.IsValid() || IsOpenNow() ? 4500.f : 700.f);

	if (bListOpen)
	{
		const EListKey Key = FListMenu::ReadKeyOrLeave(Hasan);
		if (Key == EListKey::Back || !HasClerk() || Raid != ERaid::None)
		{
			bListOpen = false;
			FListMenu::Show(nullptr, nullptr);
			if (Hasan.GetDownTime() < 0.f)
			{
				Hasan.Freeze(false);
			}
		}
		else if (Key == EListKey::Ok)
		{
			Choose(Hasan);
		}
		else if (Key == EListKey::Up || Key == EListKey::Down)
		{
			Menu.Step(Key == EListKey::Up ? -1 : 1);
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, Hasan.GetActorLocation(), 0.25f);
			DescribeList(Hasan);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// The raid
// ---------------------------------------------------------------------------------------------

void ABank::SetRaid(ERaid NewRaid)
{
	Raid = NewRaid;
	RaidTime = 0.f;
}

void ABank::StartRaid(const AHasanCharacter& Hasan, bool bShot)
{
	SetRaid(ERaid::HandsUp);
	SinceAimed = 0.f;
	ClosedTime = BankClosedTime;
	FearNow = bShot ? 0.4f : 0.f;
	if (HasClerk())
	{
		Clerk->Play(EPersonAct::HandsUp);
		SayOne(TellerHandsLines);
	}
	for (int32 Index = 0; Index < Customers.Num(); ++Index)
	{
		if (Customers[Index].IsValid() && Customers[Index]->IsUpright())
		{
			Customers[Index]->Play(EPersonAct::Cower);
			Customers[Index]->Say(CustomerFearLines[Index % UE_ARRAY_COUNT(CustomerFearLines)], 3.5f);
		}
	}
	if (Guard.IsValid() && Guard->IsUpright())
	{
		GuardMood = IsAimedAt(Hasan, Guard.Get()) || FMath::FRand() < 0.45f ? EGuard::GivesUp : EGuard::Fights;
		GuardTime = 0.f;
		ShotPause = FMath::FRandRange(1.3f, 2.2f);
		const bool bGivesUp = GuardMood == EGuard::GivesUp;
		Guard->Play(bGivesUp ? EPersonAct::HandsUp : EPersonAct::None);
		Guard->Say(bGivesUp ? GuardGivesUpLines[FMath::RandRange(0, 1)] : GuardFightLines[FMath::RandRange(0, 1)], 3.f);
	}
}

void ABank::CallPolice(float Seconds, bool bLoud)
{
	if (!bCalled)
	{
		bCalled = true;
		CallTime = Seconds;
	}
	if (bLoud)
	{
		RingTime = 60.f;
	}
}

void ABank::UpdateRaid(AHasanCharacter& Hasan, float DeltaSeconds)
{
	RaidTime += DeltaSeconds;
	HurryTime = FMath::Max(0.f, HurryTime - DeltaSeconds);
	const bool bAimed = IsAimedAt(Hasan);
	SinceAimed = bAimed ? 0.f : SinceAimed + DeltaSeconds;
	const int32 Held = Hasan.Weapons->GetHeldSlot();
	const int32 Ammo = Held > 0 ? Hasan.Weapons->GetAmmoOf(Held) : 0;
	const bool bShot = Held > 0 && Held == LastSlot && Ammo < LastAmmo && Hasan.Weapons->HasFirearm();
	LastSlot = Held;
	LastAmmo = Ammo;
	const FVector Local = ToLocal(Hasan.GetActorLocation());
	const bool bInside = IsInside(Local, 40.0);

	float Health = Clerk.IsValid() ? Clerk->GetHealth() : 0.f;
	bool bAnybodyAimed = bAimed;
	Health += Guard.IsValid() ? Guard->GetHealth() : 0.f;
	bAnybodyAimed |= IsAimedAt(Hasan, Guard.Get());
	for (const TWeakObjectPtr<AMate>& Each : Customers)
	{
		Health += Each.IsValid() ? Each->GetHealth() : 0.f;
		bAnybodyAimed |= IsAimedAt(Hasan, Each.Get());
	}
	const bool bHurt = Health < StaffHealth - 0.5f;
	StaffHealth = Health;

	if (Raid == ERaid::None)
	{
		if (!Clerk.IsValid() || !bInside)
		{
			SuspectTime = 0.f;
			return;
		}
		if (bAnybodyAimed || bShot || bHurt)
		{
			StartRaid(Hasan, bShot);
			return;
		}
		// ---- With a gun in his hand, or where only the staff may be ----
		const bool bGun = Hasan.Weapons->GetArmedLook() == EArmedLook::WeaponInHand && Hasan.Weapons->HasFirearm();
		const bool bPrivate = IsBehindCounter(Local);
		SuspectTime = bGun || bPrivate ? SuspectTime + DeltaSeconds : 0.f;
		if (SuspectTime > 0.f)
		{
			Clerk->LookTo(Hasan.GetActorLocation() + FVector(0.0, 0.0, 60.0), 0.5f);
			if (LinePause <= 0.f)
			{
				SayOne(bPrivate ? TArrayView<const TCHAR* const>(TellerPrivateLines) : TArrayView<const TCHAR* const>(TellerGunLines));
			}
			if (SuspectTime > 9.f)
			{
				StartRaid(Hasan, false);
				CallPolice(6.f, false);
			}
		}
		return;
	}
	if (!HasClerk())
	{
		// Nobody left who could fill a bag
		if (Raid == ERaid::HandsUp || Raid == ERaid::Fills)
		{
			SetRaid(ERaid::Over);
			CallPolice(12.f, false);
		}
		return;
	}

	switch (Raid)
	{
	case ERaid::HandsUp:
		if (RaidTime > 1.7f && bAimed)
		{
			SetRaid(ERaid::Fills);
			const FVector Tray = ToWorld(BankTray);
			Clerk->Stay(&Tray);
		}
		else if (SinceAimed > 11.f)
		{
			CallPolice(5.f, false);
			SetRaid(ERaid::Over);
			Clerk->Play(EPersonAct::Cower);
		}
		return;

	case ERaid::Fills:
		if (bShot)
		{
			HurryTime = 8.f;
			FearNow = FMath::Min(1.f, FearNow + 0.5f);
			SayOne(TellerHurryLines);
		}
		if (bBrave && Filled > 0.2f && SinceAimed > 0.9f + 2.f * FearNow)
		{
			CallPolice(9.f, false);
		}
		if (SinceAimed > 1.4f)
		{
			Clerk->Play(EPersonAct::HandsUp);
			if (LinePause <= 0.f)
			{
				SayOne(TellerWaitLines);
			}
			if (SinceAimed > 20.f || !bInside)
			{
				CallPolice(5.f, false);
				SetRaid(ERaid::Over);
			}
			return;
		}
		Clerk->Play(EPersonAct::Fiddle);
		Filled = FMath::Min(1.f, Filled + DeltaSeconds / TillFillTime * (HurryTime > 0.f ? 2.f : 1.f));
		if (LinePause <= 0.f)
		{
			SayOne(TellerFillsLines);
			LinePause = 6.f;
		}
		BagOnCounter->SetVisibility(true);
		BagOnCounter->SetRelativeScale3D(FVector(0.5 + 0.35 * Filled, 0.95, 0.72 + 0.1 * Filled));
		if (Filled >= 1.f)
		{
			SetRaid(ERaid::Ready);
			Clerk->Play(EPersonAct::HandsUp);
			SayOne(TellerReadyLines);
		}
		return;

	default:
		// He leaves, and somebody finds the courage. Whoever is really afraid waits a bit longer
		if (!bInside)
		{
			CallPolice(9.f + 16.f * FearNow, false);
		}
		return;
	}
}

void ABank::UpdateGuard(const AHasanCharacter& Hasan, float DeltaSeconds)
{
	AMate* Man = Guard.Get();
	if (!Man || !Man->IsUpright() || GuardMood != EGuard::Fights)
	{
		return;
	}
	GuardTime += DeltaSeconds;
	ShotPause -= DeltaSeconds;
	const bool bGone = Hasan.GetDownTime() >= 0.f || !IsInside(ToLocal(Hasan.GetActorLocation()), 500.0);
	if (bGone || (Man->GetHealth() < 45.f && IsAimedAt(Hasan, Man)))
	{
		GuardMood = EGuard::GivesUp;
		const FVector Hall = ToWorld(FVector(60.0, 60.0, 120.0));
		Man->Stay(&Hall);
		Man->Play(bGone ? EPersonAct::None : EPersonAct::HandsUp);
		if (!bGone)
		{
			Man->Say(GuardGivesUpLines[0], 3.f);
		}
		CallPolice(6.f, false);
		return;
	}
	const bool bFire = ShotPause <= 0.f && GuardTime > 1.2f;
	Man->AimAt(Hasan.GetActorLocation() + FVector(0.0, 0.0, 15.0), bFire);
	if (bFire)
	{
		ShotPause = FMath::FRandRange(0.9f, 1.6f);
	}
}

void ABank::UpdateAlarm(const AHasanCharacter& Hasan, float DeltaSeconds)
{
	if (RingTime > 0.f)
	{
		RingTime -= DeltaSeconds;
		RingPause -= DeltaSeconds;
		if (RingPause <= 0.f)
		{
			RingPause = 0.45f;
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Beep, ToWorld(FVector(300.0, 0.0, 300.0)), 1.f);
		}
	}
	if (CallTime >= 0.f)
	{
		CallTime -= DeltaSeconds;
		APolice* Police = CallTime < 0.f ? APolice::Get(GetWorld()) : nullptr;
		if (Police && Hasan.GetDownTime() < 0.f)
		{
			// Nowhere in this country are they faster than at a bank
			Police->TakeAlarm(GetActorLocation());
			if (Police->GetStars() < 3)
			{
				Police->SetStars(3);
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------
// The vault
// ---------------------------------------------------------------------------------------------

void ABank::OpenVault(float Burnt)
{
	if (bVaultOpen)
	{
		return;
	}
	bVaultOpen = true;
	TimeLock = -1.f;
	ClosedTime = BankClosedTime;
	for (int32& Francs : PileFrancs)
	{
		Francs = 10 * FMath::RoundToInt32(0.1f * Francs * (1.f - Burnt));
	}
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitMetal, ToWorld(FVector(BankVault, VaultY, VaultZ)), 0.8f);
}

void ABank::UpdateVault(float DeltaSeconds)
{
	if (TimeLock >= 0.f && !bVaultOpen)
	{
		const int32 Before = FMath::CeilToInt32(TimeLock);
		TimeLock -= DeltaSeconds;
		VaultWheel->SetRelativeRotation(FRotator(0.0, 0.0, 40.0 * TimeLock));
		if (FMath::CeilToInt32(TimeLock) != Before)
		{
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, ToWorld(FVector(BankVault, VaultY, VaultZ)), 0.7f);
		}
		if (TimeLock < 0.f)
		{
			OpenVault(0.f);
		}
	}
	if (bVaultOpen && VaultSwing < 1.f)
	{
		// Four tons
		VaultSwing = FMath::Min(1.f, VaultSwing + DeltaSeconds / 2.6f);
		VaultDoor->SetRelativeRotation(FRotator(0.0, 165.0 * FMath::SmoothStep(0.f, 1.f, VaultSwing), 0.0));
		if (VaultSwing > 0.45f)
		{
			VaultWall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		if (VaultSwing >= 1.f)
		{
			OpenDoorWall->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitMetal, ToWorld(VaultHinge), 0.7f);
		}
	}
}

int32 ABank::FindPile(const FVector& Local) const
{
	if (!bVaultOpen || Local.X > BankVault || Local.Z < 0.0 || Local.Z > High)
	{
		return INDEX_NONE;
	}
	for (int32 Index = 0; Index < NumPiles; ++Index)
	{
		if (PileFrancs[Index] > 0 && FMath::Abs(Local.Y - PilePlaces[Index].Y) < 78.0)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

void ABank::UpdateGrab(AHasanCharacter& Hasan, float DeltaSeconds)
{
	if (Grabbing < 0)
	{
		return;
	}
	GrabTime += DeltaSeconds;
	const bool bStopped = Hasan.GetDownTime() >= 0.f;
	if (!bStopped && GrabTime < GrabSeconds)
	{
		return;
	}
	const int32 Pile = Grabbing;
	Grabbing = INDEX_NONE;
	Hasan.ActOut(EPersonAct::None);
	if (bStopped)
	{
		return;
	}
	Hasan.Freeze(false);
	Hasan.Bag->Add(PileFrancs[Pile], FMath::RoundToInt32(0.6f * PileFrancs[Pile]));
	UE_LOG(LogTemp, Log, TEXT("From the vault: %d francs"), PileFrancs[Pile]);
	PileFrancs[Pile] = 0;
	Piles[Pile]->SetVisibility(false);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Swing, Hasan.GetActorLocation(), 0.5f);
	if (APolice* Police = APolice::Get(GetWorld()))
	{
		Police->NoteCrime(ECrime::Theft, GetActorLocation(), nullptr);
	}
}

void ABank::TakeBlast(const FVector& Location, float Power)
{
	const FVector Local = ToLocal(Location);
	if (Local.Size() > 1100.0)
	{
		return;
	}
	if (!bVaultOpen && (Local - FVector(BankVault, VaultY, VaultZ)).Size() < 230.0 * Power)
	{
		OpenVault(FMath::FRandRange(0.2f, 0.4f));
		VaultSwing = FMath::Max(VaultSwing, 0.3f);
		if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
		{
			for (int32 Puff = 0; Puff < 6; ++Puff)
			{
				Effects->AddDust(ToWorld(FVector(BankVault + 30.0 + 14.0 * Puff, VaultY + FMath::FRandRange(-60.0, 60.0), 40.0 + 24.0 * Puff)), GetActorForwardVector(), 45.f);
			}
		}
	}
	if (!bDoorBroken && (Local - FVector(Front, 220.0, 100.0)).Size() < 280.0 * Power)
	{
		bDoorBroken = true;
		ClosedTime = BankClosedTime;
		Door->SetVisibility(false);
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitGlass, ToWorld(FVector(Front, 220.0, 120.0)), 1.f);
	}
	if (FMath::Abs(Local.X) < 560.0 && FMath::Abs(Local.Y) < 600.0)
	{
		CallPolice(10.f, /*bLoud*/ true);
		if (Raid == ERaid::None && Clerk.IsValid() && Missions.IsValid() && Missions->GetHasan())
		{
			StartRaid(*Missions->GetHasan(), true);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// What he can do here
// ---------------------------------------------------------------------------------------------

FString ABank::FindHint(const AHasanCharacter& Hasan) const
{
	const FVector Local = ToLocal(Hasan.GetActorLocation());
	if (Local.Z < 0.0 || Local.Z > High || Hasan.GetDownTime() >= 0.f || (Missions.IsValid() && Missions->IsInScene()))
	{
		return FString();
	}
	if (Grabbing >= 0)
	{
		return FString(TEXT("Into the bag with it ..."));
	}
	if (FindPile(Local) >= 0)
	{
		return FString(TEXT("E / D-pad right: into the bag with it"));
	}
	if (!Clerk.IsValid() && !bDoorBroken && Local.X > Front && Local.X < Front + 170.0 && FMath::Abs(Local.Y - 220.0) < 130.0)
	{
		return FString(TEXT("Closed. Open from 8:30 to 17:30, like everything that you need"));
	}
	const bool bInside = IsInside(Local, 40.0);
	if (!bInside)
	{
		return FString();
	}
	if (TimeLock >= 0.f)
	{
		return FString::Printf(TEXT("The time lock: %d seconds"), FMath::CeilToInt32(TimeLock));
	}
	const double ToTray = FVector2D::Distance(FVector2D(Local), FVector2D(BankTray));
	if ((Raid == ERaid::Ready || (Raid == ERaid::Over && Filled >= 1.f)) && ToTray < 130.0 && TillFrancs > 0)
	{
		return FString(TEXT("E / D-pad right: take the bag"));
	}
	if ((Raid == ERaid::Fills || Raid == ERaid::HandsUp) && HasClerk())
	{
		return FString(TEXT("Keep the gun on them.   E / D-pad right: shout"));
	}
	if (Raid == ERaid::Over && !bVaultOpen)
	{
		if (HasClerk() && ToTray < 190.0)
		{
			return FString(TEXT("E / D-pad right: \"And now the vault!\""));
		}
		return Local.X < BankCounter && FMath::Abs(Local.Y - VaultY) < 130.0 ? FString(TEXT("Only the teller can start the time lock. Or a bomb.")) : FString();
	}
	if (Raid == ERaid::None && !HasClerk() && !bVaultOpen && Local.X < BankCounter && FMath::Abs(Local.Y - VaultY) < 130.0)
	{
		return FString(TEXT("Nobody here who could open it. A bomb could."));
	}
	return Raid == ERaid::None && HasClerk() && FVector2D::Distance(FVector2D(Local), FVector2D(BankCustomer)) < 75.0 ? FString(TEXT("E / D-pad right: to the counter")) : FString();
}

bool ABank::Use(AHasanCharacter& Hasan)
{
	if (bListOpen || Grabbing >= 0 || FindHint(Hasan).IsEmpty())
	{
		return false;
	}
	const FVector Local = ToLocal(Hasan.GetActorLocation());
	const int32 Pile = FindPile(Local);
	if (Pile >= 0)
	{
		Grabbing = Pile;
		GrabTime = 0.f;
		if (Missions.IsValid())
		{
			Missions->PutHasan(ToWorld(FVector(PilePlaces[Pile].X + 56.0, PilePlaces[Pile].Y, 2.0)), static_cast<float>(GetActorRotation().Yaw) + 180.f);
		}
		Hasan.Freeze(true);
		Hasan.ActOut(EPersonAct::BendOver);
		return true;
	}
	if (TimeLock >= 0.f || !IsInside(Local, 40.0))
	{
		return false;
	}
	const double ToTray = FVector2D::Distance(FVector2D(Local), FVector2D(BankTray));
	if ((Raid == ERaid::Ready || Raid == ERaid::Over) && Filled >= 1.f && TillFrancs > 0 && ToTray < 130.0)
	{
		Hasan.Bag->Add(TillFrancs, TillMarked);
		TillFrancs = 0;
		TillMarked = 0;
		BagOnCounter->SetVisibility(false);
		SetRaid(ERaid::Over);
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Swing, Hasan.GetActorLocation(), 0.5f);
		if (APolice* Police = APolice::Get(GetWorld()))
		{
			Police->NoteCrime(ECrime::Theft, GetActorLocation(), nullptr);
		}
		return true;
	}
	if ((Raid == ERaid::Fills || Raid == ERaid::HandsUp) && HasClerk())
	{
		if (HurryTime < 2.5f)
		{
			Hasan.Weapons->Say(BankShouts[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(BankShouts)) - 1)]);
			HurryTime = 4.5f;
			FearNow = FMath::Min(1.f, FearNow + 0.2f);
			if (LinePause < 4.f)
			{
				SayOne(TellerHurryLines);
			}
		}
		return true;
	}
	if (Raid == ERaid::Over && !bVaultOpen && HasClerk() && ToTray < 190.0)
	{
		TimeLock = TimeLockSeconds;
		SayOne(TellerLockLines);
		Clerk->Play(EPersonAct::HandsUp);
		CallPolice(16.f, false);
		return true;
	}
	if (Raid == ERaid::None && HasClerk() && FVector2D::Distance(FVector2D(Local), FVector2D(BankCustomer)) < 75.0)
	{
		OpenList(Hasan);
		return true;
	}
	return false;
}

// ---------------------------------------------------------------------------------------------
// At the counter, like normal people
// ---------------------------------------------------------------------------------------------

void ABank::OpenList(AHasanCharacter& Hasan)
{
	bListOpen = true;
	Menu.Row = 0;
	Menu.Title = TEXT("Kantönlibank");
	Menu.Keys = TEXT("Enter / A: choose      Backspace / B: leave");
	Menu.Said = TEXT("Teller: What can I do for you? Please keep it short, somebody could come.");
	Hasan.Freeze(true);
	DescribeList(Hasan);
	FListMenu::Show(this, &Menu);
	Clerk->LookTo(Hasan.GetActorLocation() + FVector(0.0, 0.0, 60.0), 8.f);
}

void ABank::DescribeList(const AHasanCharacter& Hasan)
{
	const UHasanWalletComponent& Wallet = *Hasan.Wallet;
	Menu.Purse = TEXT("Account: ") + UHasanWalletComponent::ToText(Wallet.GetAccount());
	Menu.Rows.Reset();
	const auto AddRow = [this](const TCHAR* Name, const FString& State, EListLook Look)
	{
		FListRow Each;
		Each.Name = Name;
		Each.State = State;
		Each.Look = Look;
		Menu.Rows.Add(Each);
	};
	const int32 Loan = Wallet.GetLoan();
	AddRow(TEXT("Pay in all the notes"), UHasanWalletComponent::ToText(Wallet.GetCash()), Wallet.GetCash() > 0 ? EListLook::Normal : EListLook::Grey);
	AddRow(TEXT("Take out some"), UHasanWalletComponent::ToText(500), Wallet.GetAccount() >= 500 ? EListLook::Normal : EListLook::Red);
	AddRow(TEXT("Small loan"), UHasanWalletComponent::ToText(LoanFrancs), Loan > 0 ? EListLook::Grey : EListLook::Normal);
	AddRow(TEXT("Pay back the loan"), Loan > 0 ? UHasanWalletComponent::ToText(Loan) : FString(TEXT("no debts")), Loan == 0 ? EListLook::Grey : Loan > Wallet.GetCash() + Wallet.GetAccount() ? EListLook::Red : EListLook::Normal);
	static const TCHAR* const Texts[] = {
		TEXT("Everything from his pocket to the account. The bank does not ask where it comes from. It writes it down."),
		TEXT("Five notes from the account into his pocket."),
		TEXT("2'000 francs at once, and 2'400 back in ten days. The bank calls that a partnership."),
		TEXT("Everything at once. Then he can sleep again, and the bank is sad.") };
	Menu.Text = Texts[FMath::Clamp(Menu.Row, 0, 3)];
}

void ABank::Choose(AHasanCharacter& Hasan)
{
	UHasanWalletComponent& Wallet = *Hasan.Wallet;
	bool bDone = false;
	const TCHAR* Answer = TEXT("");
	switch (Menu.Row)
	{
	case 0:
		bDone = Wallet.PayIn(Wallet.GetCash());
		Answer = bDone ? TEXT("Teller: Thank you. It smells a bit of petrol, but money is money.") : TEXT("Teller: That is an empty pocket. With a chewing gum.");
		break;
	case 1:
		bDone = Wallet.Withdraw(500);
		Answer = bDone ? TEXT("Teller: Don't spend it all at the kebab stand.") : TEXT("Teller: Your account says no. Quite loudly.");
		break;
	case 2:
		bDone = Wallet.Borrow(LoanFrancs, LoanBack);
		Answer = bDone ? TEXT("Teller: Sign here, here, and here. No, you don't need to read it.") : TEXT("Teller: First the old one. We are not in America.");
		break;
	default:
		bDone = Wallet.PayBackLoan();
		Answer = bDone ? TEXT("Teller: All paid. What a pity.") : Wallet.GetLoan() > 0 ? TEXT("Teller: That is not enough. Do you have a mother?") : TEXT("Teller: You owe us nothing. Would you like to change that?");
		break;
	}
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, ToWorld(BankTray), bDone ? 0.5f : 0.25f);
	DescribeList(Hasan);
	Menu.Said = Answer;
}
