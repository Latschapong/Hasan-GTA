// Grand Theft Automechatroniker

#include "Laedeli.h"
#include "AutoModel.h"
#include "CrashEffects.h"
#include "GameClock.h"
#include "GunSounds.h"
#include "HasanCharacter.h"
#include "HasanHealth.h"
#include "HasanInstinct.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "LootBag.h"
#include "Mission.h"
#include "MissionCast.h"
#include "PersonActing.h"
#include "PersonModels.h"
#include "Police.h"
#include "UsePlace.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/Laedeli.inl"
#include "ModelData/LaedeliDoor.inl"
#include "ModelData/SafeDial.inl"
#include "ModelData/SafeDoor.inl"

namespace
{
	// ---- The same numbers as in Tools/Blender/laedeli.py, with Y to the right ----
	constexpr double ShopBack = -400.0;
	constexpr double ShopFront = 290.0;
	constexpr double ShopHalfY = 440.0;
	constexpr double ShopDivide = -170.0;
	constexpr double ShopHigh = 290.0;
	const FVector ShopDoorClosed(281.0, 220.0, 2.0);
	/** Behind the big window */
	constexpr double ShopDoorWay = -132.0;
	const FVector ShopClerk(95.0, -310.0, 0.0);
	const FVector ShopTill(40.0, -230.0, 118.0);
	const FVector ShopBag(75.0, -222.0, 109.0);
	const FVector ShopCustomer(65.0, -160.0, 0.0);
	const FVector SafeHinge(-326.0, -392.0, 53.0);
	const FVector SafeMiddle(-362.0, -360.0, 53.0);
	/** Measured from the hinge */
	const FVector SafeDialPlace(6.2, 30.0, 2.0);

	constexpr double ClerkComes = 6500.0;
	constexpr double ClerkGoes = 8500.0;
	/** Until the shop opens again after a robbery (s) */
	constexpr float ShopClosedTime = 900.f;
	/** Without any hurry the bag is full after so many seconds */
	constexpr float BagFillTime = 15.f;

	const TCHAR* const ClerkHelloLines[] = {
		TEXT("Grüezi. Shut the door, it moves by itself."),
		TEXT("Grüezi mitenand. The gipfeli are fresh. From yesterday, but fresh."),
		TEXT("Another apprentice. Hands out of the pockets."),
		TEXT("Grüezi. No, we have no toilet. Everybody asks.") };
	const TCHAR* const ClerkHandsLines[] = {
		TEXT("Jesses! Take it easy, take it easy!"),
		TEXT("Again?! It is only Tuesday!"),
		TEXT("Please, no! I have a caravan and two budgies!"),
		TEXT("At least say grüezi first!") };
	const TCHAR* const ClerkFillsLines[] = {
		TEXT("Do you want the five-rappen coins too?"),
		TEXT("I put the receipt into the bag. For your taxes."),
		TEXT("Slowly, my shoulder. Tennis."),
		TEXT("A plastic bag costs five rappen. This one is mine!"),
		TEXT("Your mother buys her milk here, do you know that?") };
	const TCHAR* const ClerkHurryLines[] = {
		TEXT("Yes! Yes! I am already hurrying!"),
		TEXT("Don't shout, I have a hearing aid!"),
		TEXT("Faster is not possible, I am paid by the hour!") };
	const TCHAR* const ClerkWaitLines[] = {
		TEXT("So... are we finished?"),
		TEXT("You have to point it at me, otherwise it does not count.") };
	const TCHAR* const ClerkFightLines[] = {
		TEXT("So, Bürschtli. I was in the artillery."),
		TEXT("Thirty years I have waited for this day!") };
	const TCHAR* const ClerkReadyLines[] = {
		TEXT("There. Take it and go. And shut the door!"),
		TEXT("That is everything. Really. Except for the lottery tickets, they are worth nothing.") };
	const TCHAR* const ClerkPrivateLines[] = {
		TEXT("Hey! PRIVATE, it says there! Can't you read?"),
		TEXT("Out of there! There is no safe! I mean, there is nothing!") };

	enum class EGoods : uint8
	{
		Food,
		Drink,
		Ticket
	};

	struct FShopGoods
	{
		const TCHAR* Name;
		int32 Francs;
		EGoods Kind;
		/** Health or stamina, 100 = everything */
		float Good;
		const TCHAR* Text;
	};

	const FShopGoods ShopGoods[] = {
		{ TEXT("Gipfeli"), 2, EGoods::Food, 15.f, TEXT("From yesterday. A bit of health, and a lot of crumbs.") },
		{ TEXT("Cervelat, cold"), 4, EGoods::Food, 35.f, TEXT("The national sausage. Nobody has ever asked what is in it. Better like that.") },
		{ TEXT("Kebab from the microwave"), 13, EGoods::Food, 100.f, TEXT("Four minutes at 800 watts. Heals everything except the stomach.") },
		{ TEXT("Energy drink \"Muni\""), 3, EGoods::Drink, 100.f, TEXT("Tastes like melted gummy bears and bad decisions. Fills up his breath.") },
		{ TEXT("Rubbellos"), 5, EGoods::Ticket, 0.f, TEXT("You can win up to 5'000 francs. You can also not.") } };
	constexpr int32 NumShopGoods = UE_ARRAY_COUNT(ShopGoods);

	/** How near the dial has to be for a click, in numbers */
	constexpr double DialClose = 7.0;
	/** Numbers per second */
	constexpr double DialFast = 34.0;
}

ALaedeli::ALaedeli()
{
	PrimaryActorTick.bCanEverTick = true;

	Place = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Place"));
	RootComponent = Place;
	Door = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Door"));
	SafeDoor = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("SafeDoor"));
	Dial = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Dial"));
	Notes = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Notes"));
	BagOnCounter = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("BagOnCounter"));
	for (UProceduralMeshComponent* Mesh : { Door.Get(), SafeDoor.Get(), Notes.Get(), BagOnCounter.Get() })
	{
		Mesh->SetupAttachment(RootComponent);
	}
	Dial->SetupAttachment(SafeDoor);
	for (UProceduralMeshComponent* Mesh : { Place.Get(), Door.Get(), SafeDoor.Get(), Dial.Get(), Notes.Get(), BagOnCounter.Get() })
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Door->SetRelativeLocation(ShopDoorClosed);
	SafeDoor->SetRelativeLocation(SafeHinge);
	Dial->SetRelativeLocation(SafeDialPlace);
	Notes->SetRelativeLocation(SafeMiddle + FVector(4.0, 0.0, 9.0));
	BagOnCounter->SetRelativeLocationAndRotation(ShopBag, FRotator(0.0, 78.0, 0.0));
	BagOnCounter->SetVisibility(false);

	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp"));
	Lamp->SetRelativeLocation(FVector(60.0, -40.0, 262.0));
	Lamp->SetLightColor(FLinearColor(1.f, 0.96f, 0.88f));
	Lamp->SetAttenuationRadius(1000.f);
	Lamp->SetIntensity(9000.f);
	OfficeLamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("OfficeLamp"));
	OfficeLamp->SetRelativeLocation(FVector(-285.0, -200.0, 255.0));
	OfficeLamp->SetLightColor(FLinearColor(1.f, 0.9f, 0.72f));
	OfficeLamp->SetAttenuationRadius(650.f);
	OfficeLamp->SetIntensity(3500.f);
	SignLamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("SignLamp"));
	SignLamp->SetRelativeLocation(FVector(430.0, 0.0, 330.0));
	SignLamp->SetLightColor(FLinearColor(0.75f, 1.f, 0.8f));
	SignLamp->SetAttenuationRadius(1200.f);
	SignLamp->SetIntensity(0.f);
	for (UPointLightComponent* Each : { Lamp.Get(), OfficeLamp.Get(), SignLamp.Get() })
	{
		Each->SetupAttachment(RootComponent);
		Each->SetCastShadows(false);
	}
}

ALaedeli* ALaedeli::Put(UWorld* World, const FVector& Ground, float Yaw)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<ALaedeli>(ALaedeli::StaticClass(), Ground, FRotator(0.0, Yaw, 0.0), Params);
}

void ALaedeli::AddWall(const FVector& Middle, const FVector& Half)
{
	UBoxComponent* Wall = NewObject<UBoxComponent>(this);
	Wall->SetupAttachment(RootComponent);
	Wall->SetRelativeLocation(Middle);
	Wall->InitBoxExtent(Half);
	Wall->SetCollisionProfileName(TEXT("BlockAll"));
	Wall->SetGenerateOverlapEvents(false);
	Wall->RegisterComponent();
}

void ALaedeli::BeginPlay()
{
	Super::BeginPlay();
	AutoModels::Build(Place, AutoData_Laedeli::Model);
	AutoModels::Build(Door, AutoData_LaedeliDoor::Model);
	AutoModels::Build(SafeDoor, AutoData_SafeDoor::Model);
	AutoModels::Build(Dial, AutoData_SafeDial::Model);
	ULootBagComponent::BuildBag(BagOnCounter);
	AutoModels::BuildBox(Notes, FVector(14.0, 20.0, 7.0), FLinearColor(0.16f, 0.36f, 0.2f));

	// ---- Walls. The front has a door and a window, and nobody climbs through the window ----
	constexpr double HalfHigh = 0.5 * (ShopHigh + 34.0);
	AddWall(FVector(ShopBack - 8.0, 0.0, HalfHigh), FVector(8.0, ShopHalfY + 16.0, HalfHigh));
	for (const double Side : { -1.0, 1.0 })
	{
		AddWall(FVector(0.5 * (ShopBack + ShopFront), Side * (ShopHalfY + 8.0), HalfHigh), FVector(0.5 * (ShopFront - ShopBack) + 16.0, 8.0, HalfHigh));
	}
	AddWall(FVector(ShopFront + 8.0, 0.5 * (290.0 + ShopHalfY), HalfHigh), FVector(8.0, 0.5 * (ShopHalfY - 290.0), HalfHigh));
	AddWall(FVector(ShopFront + 8.0, 0.5 * (150.0 - ShopHalfY), HalfHigh), FVector(8.0, 0.5 * (150.0 + ShopHalfY), HalfHigh));
	AddWall(FVector(ShopFront + 8.0, 220.0, 272.0), FVector(8.0, 70.0, 50.0));
	AddWall(FVector(0.5 * (ShopBack + ShopFront), 0.0, ShopHigh + 26.0), FVector(390.0, 475.0, 26.0));
	AddWall(FVector(ShopDivide - 7.0, 0.5 * (ShopHalfY - 310.0), HalfHigh), FVector(7.0, 0.5 * (ShopHalfY + 310.0), HalfHigh));
	AddWall(FVector(ShopDivide - 7.0, -420.0, HalfHigh), FVector(7.0, 20.0, HalfHigh));
	AddWall(FVector(ShopDivide - 7.0, -355.0, 250.0), FVector(7.0, 45.0, 38.0));
	// ---- Furniture ----
	AddWall(FVector(115.0, -230.0, 49.0), FVector(176.0, 33.0, 49.0));
	AddWall(FVector(0.0, 60.0, 71.0), FVector(112.0, 33.0, 71.0));
	AddWall(FVector(30.0, ShopHalfY - 17.0, 95.0), FVector(167.0, 17.0, 95.0));
	AddWall(FVector(100.0, -ShopHalfY + 14.0, 110.0), FVector(165.0, 14.0, 110.0));
	AddWall(FVector(ShopDivide + 33.0, 202.0, 105.0), FVector(33.0, 192.0, 105.0));
	AddWall(FVector(-300.0, ShopHalfY - 38.0, 50.0), FVector(75.0, 35.0, 50.0));
	AddWall(FVector(-368.0, 160.0, 45.0), FVector(28.0, 60.0, 45.0));
	AddWall(FVector(-364.0, -65.0, 42.0), FVector(28.0, 52.0, 42.0));
	AddWall(FVector(SafeMiddle.X, SafeMiddle.Y, 50.0), FVector(37.0, 38.0, 50.0));

	DoorWall = NewObject<UBoxComponent>(this);
	DoorWall->SetupAttachment(RootComponent);
	DoorWall->SetRelativeLocation(FVector(ShopDoorClosed.X, ShopDoorClosed.Y, 111.0));
	DoorWall->InitBoxExtent(FVector(4.0, 75.0, 111.0));
	DoorWall->SetCollisionProfileName(TEXT("BlockAll"));
	DoorWall->SetGenerateOverlapEvents(false);
	DoorWall->RegisterComponent();

	const TWeakObjectPtr<ALaedeli> Self(this);
	FUsePlace Counter;
	Counter.Owner = this;
	Counter.GetHint = [Self](const AHasanCharacter& Hasan) { return Self.IsValid() ? Self->FindHint(Hasan) : FString(); };
	Counter.Use = [Self](AHasanCharacter& Hasan) { return Self.IsValid() && Self->Use(Hasan); };
	Counter.GetPart = [Self]() { return Self.IsValid() && Self->Robbery == ERobbery::Fills ? Self->Filled : -1.f; };
	UsePlaces::Add(Counter);
	Reopen();
}

void ALaedeli::Reopen()
{
	Robbery = ERobbery::None;
	RobberyTime = 0.f;
	Filled = 0.f;
	FearNow = 0.f;
	HurryTime = 0.f;
	TrespassTime = 0.f;
	ClosedTime = 0.f;
	CallTime = -1.f;
	RingTime = 0.f;
	bGreeted = false;
	const float Dice = FMath::FRand();
	Courage = Dice < 0.4f ? ECourage::None : Dice < 0.72f ? ECourage::Button : ECourage::Shotgun;
	TillFrancs = 10 * FMath::RandRange(38, 96);
	TillMarked = FMath::RoundToInt32(0.25f * TillFrancs);
	bSafeOpen = false;
	SafeSwing = 0.f;
	SafeFrancs = 50 * FMath::RandRange(44, 104);
	SafeMarked = FMath::RoundToInt32(0.6f * SafeFrancs);
	for (int32 Index = 0; Index < NumCodes; ++Index)
	{
		// Far enough from the one before that he has to turn
		Codes[Index] = Index == 0 ? FMath::RandRange(15, 85) : (Codes[Index - 1] + FMath::RandRange(20, 80)) % 100;
	}
	BagOnCounter->SetVisibility(false);
	Notes->SetVisibility(true);
}

// ---------------------------------------------------------------------------------------------
// The shopkeeper
// ---------------------------------------------------------------------------------------------

bool ALaedeli::HasClerk() const
{
	return Clerk.IsValid() && Clerk->IsUpright();
}

void ALaedeli::SayOne(TArrayView<const TCHAR* const> Lines)
{
	if (HasClerk())
	{
		Clerk->Say(Lines[Topic++ % Lines.Num()], 3.4f);
		LinePause = 5.f;
	}
}

bool ALaedeli::IsBehindCounter(const FVector& Local) const
{
	return Local.X > ShopBack && Local.X < ShopFront && Local.Y > -ShopHalfY && Local.Y < ShopHalfY && Local.Z > 0.0 && Local.Z < ShopHigh && (Local.X < ShopDivide || (Local.Y < -262.0 && Local.X > -60.0));
}

bool ALaedeli::IsAimedAt(const AHasanCharacter& Hasan) const
{
	if (!HasClerk() || !Hasan.GetController() || !Hasan.Weapons->HasFirearm() || !(Hasan.Weapons->IsAiming() || Hasan.Weapons->GetRaised() > 0.6f))
	{
		return false;
	}
	if ((Clerk->GetActorLocation() - Hasan.GetActorLocation()).Size() > 1100.0 || ToLocal(Hasan.GetActorLocation()).X > ShopFront + 120.0)
	{
		return false;
	}
	// How far the line through the middle of the picture passes them
	const FVector Way = Hasan.GetControlRotation().Vector();
	const FVector ToClerk = Clerk->GetActorLocation() + FVector(0.0, 0.0, 15.0) - Hasan.FollowCamera->GetComponentLocation();
	const FVector Miss = ToClerk - Way * FVector::DotProduct(ToClerk, Way);
	return FVector::DotProduct(ToClerk, Way) > 0.0 && Miss.Size2D() < 55.0 && FMath::Abs(Miss.Z) < 95.0;
}

void ALaedeli::Hurry(float Seconds, float Fear)
{
	HurryTime = FMath::Max(HurryTime, Seconds);
	FearNow = FMath::Min(1.f, FearNow + Fear);
}

void ALaedeli::PressButton(const TCHAR* Text)
{
	if (CallTime >= 0.f || RingTime > 0.f)
	{
		return;
	}
	CallTime = 11.f;
	RingTime = 40.f;
	if (HasClerk() && Text)
	{
		Clerk->Say(Text, 3.f);
		LinePause = 5.f;
	}
}

void ALaedeli::SetRobbery(ERobbery NewRobbery)
{
	Robbery = NewRobbery;
	RobberyTime = 0.f;
}

void ALaedeli::UpdateClerk(const AHasanCharacter& Hasan, float DeltaSeconds)
{
	const double Far = (Hasan.GetActorLocation() - GetActorLocation()).Size2D();
	if (AMate* Mate = Clerk.Get())
	{
		if (Far > ClerkGoes)
		{
			Mate->Destroy();
			Clerk = nullptr;
			bGreeted = false;
		}
		return;
	}
	if (Robbery != ERobbery::None && Far > ClerkGoes)
	{
		ClosedTime -= DeltaSeconds;
		if (ClosedTime <= 0.f)
		{
			Reopen();
		}
	}
	if (Robbery == ERobbery::None && Far < ClerkComes)
	{
		static const int32 Kinds[] = { PersonModels::Senior, PersonModels::Casual, PersonModels::Heavy, PersonModels::Office };
		Clerk = AMate::Make(GetWorld(), Kinds[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(Kinds)) - 1)], ToWorld(ShopClerk), static_cast<float>(GetActorRotation().Yaw) + 90.f, /*GunSlot*/ 3);
		if (Clerk.IsValid())
		{
			const FVector Till = ToWorld(FVector(ShopClerk.X, 0.0, 120.0));
			Clerk->Stay(&Till);
			ClerkHealth = Clerk->GetHealth();
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Every picture
// ---------------------------------------------------------------------------------------------

void ALaedeli::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Missions.IsValid())
	{
		Missions = AMissions::Find(GetWorld());
	}
	AHasanCharacter* Hasan = Missions.IsValid() ? Missions->GetHasan() : nullptr;
	if (!Hasan)
	{
		return;
	}
	SignLamp->SetIntensity(GameClock::IsNight(GetWorld()) ? 9000.f : 0.f);
	UpdateClerk(*Hasan, DeltaSeconds);
	UpdateDoor(*Hasan, DeltaSeconds);
	UpdateRobbery(*Hasan, DeltaSeconds);
	UpdateAlarm(*Hasan, DeltaSeconds);
	if (bListOpen)
	{
		const APlayerController* Player = Cast<APlayerController>(Hasan->GetController());
		const EListKey Key = Player ? FListMenu::ReadKey(*Player) : EListKey::Back;
		const APolice* Police = APolice::Find(GetWorld());
		if (Key == EListKey::Back || Hasan->GetDownTime() >= 0.f || !HasClerk() || Robbery != ERobbery::None || (Police && Police->IsSeen()))
		{
			bListOpen = false;
			FListMenu::Show(nullptr, nullptr);
			if (Hasan->GetDownTime() < 0.f)
			{
				Hasan->Freeze(false);
			}
		}
		else if (Key == EListKey::Ok)
		{
			Buy(*Hasan);
		}
		else if (Key != EListKey::None)
		{
			Menu.Step(Key == EListKey::Up ? -1 : 1);
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, Hasan->GetActorLocation(), 0.25f);
			DescribeList(*Hasan);
		}
	}
	if (bDialing)
	{
		UpdateDial(*Hasan, DeltaSeconds);
	}
	if (bSafeOpen && SafeSwing < 1.f)
	{
		SafeSwing = FMath::Min(1.f, SafeSwing + DeltaSeconds * 1.6f);
		SafeDoor->SetRelativeRotation(FRotator(0.0, -112.0 * FMath::SmoothStep(0.f, 1.f, SafeSwing), 0.0));
	}
	else if (!bSafeOpen && SafeSwing <= 0.f)
	{
		SafeDoor->SetRelativeRotation(FRotator::ZeroRotator);
	}
}

void ALaedeli::UpdateDoor(const AHasanCharacter& Hasan, float DeltaSeconds)
{
	const FVector Local = ToLocal(Hasan.GetActorLocation());
	const bool bNear = FMath::Abs(Local.X - ShopDoorClosed.X) < 210.0 && FMath::Abs(Local.Y - ShopDoorClosed.Y) < 170.0 && Local.Z > 0.0 && Local.Z < 250.0;
	// After a robbery it only opens from inside
	const bool bOpen = bNear && (Robbery != ERobbery::Over || Local.X < ShopFront || Clerk.IsValid());
	if (bOpen && DoorOpen <= 0.f)
	{
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, ToWorld(ShopDoorClosed), 0.35f);
	}
	const float Before = DoorOpen;
	DoorOpen = FMath::FInterpConstantTo(DoorOpen, bOpen ? 1.f : 0.f, DeltaSeconds, bOpen ? 2.6f : 1.5f);
	if (DoorOpen != Before)
	{
		Door->SetRelativeLocation(ShopDoorClosed + FVector(0.0, ShopDoorWay * FMath::SmoothStep(0.f, 1.f, DoorOpen), 0.0));
		DoorWall->SetCollisionEnabled(DoorOpen > 0.25f ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	}
	if (!bGreeted && Robbery == ERobbery::None && HasClerk() && Local.X < 250.0 && Local.X > ShopDivide && FMath::Abs(Local.Y) < ShopHalfY && Local.Z > 0.0 && Local.Z < ShopHigh)
	{
		bGreeted = true;
		SayOne(ClerkHelloLines);
	}
}

void ALaedeli::UpdateRobbery(AHasanCharacter& Hasan, float DeltaSeconds)
{
	RobberyTime += DeltaSeconds;
	LinePause = FMath::Max(0.f, LinePause - DeltaSeconds);
	HurryTime = FMath::Max(0.f, HurryTime - DeltaSeconds);
	const bool bAimed = IsAimedAt(Hasan);
	SinceAimed = bAimed ? 0.f : SinceAimed + DeltaSeconds;

	// ---- Did he shoot, and does somebody hurt them? ----
	const int32 Held = Hasan.Weapons->GetHeldSlot();
	const int32 Ammo = Held > 0 ? Hasan.Weapons->GetAmmoOf(Held) : 0;
	const bool bShot = Held > 0 && Held == LastSlot && Ammo < LastAmmo;
	LastSlot = Held;
	LastAmmo = Ammo;
	const FVector Local = ToLocal(Hasan.GetActorLocation());
	const bool bInside = Local.X > ShopBack && Local.X < ShopFront + 40.0 && FMath::Abs(Local.Y) < ShopHalfY + 10.0 && Local.Z > 0.0 && Local.Z < ShopHigh;
	const bool bHurt = Clerk.IsValid() && Clerk->GetHealth() < ClerkHealth - 0.5f;
	ClerkHealth = Clerk.IsValid() ? Clerk->GetHealth() : ClerkHealth;

	if (!HasClerk())
	{
		// Out for the count: the till is his
		if (Clerk.IsValid() && Robbery != ERobbery::Over && Robbery != ERobbery::Ready)
		{
			SetRobbery(ERobbery::Over);
			ClosedTime = ShopClosedTime;
		}
		return;
	}

	switch (Robbery)
	{
	case ERobbery::None:
		if ((bAimed && bInside) || (bHurt && bInside) || (bShot && bInside))
		{
			SetRobbery(ERobbery::HandsUp);
			Clerk->Play(EPersonAct::HandsUp);
			SayOne(ClerkHandsLines);
			FearNow = bShot ? 0.4f : 0.f;
			return;
		}
		// Somebody is where only the staff may be
		TrespassTime = IsBehindCounter(Local) ? TrespassTime + DeltaSeconds : 0.f;
		if (TrespassTime > 0.f)
		{
			Clerk->LookTo(Hasan.GetActorLocation() + FVector(0.0, 0.0, 60.0), 0.5f);
			if (LinePause <= 0.f && TrespassTime < 5.f)
			{
				SayOne(ClerkPrivateLines);
			}
			if (TrespassTime > 6.f)
			{
				PressButton(TEXT("I have pressed the button. Now we wait together."));
			}
		}
		return;

	case ERobbery::HandsUp:
		if (RobberyTime > 1.7f && bAimed)
		{
			SetRobbery(ERobbery::Fills);
			const FVector Till = ToWorld(ShopTill);
			Clerk->Stay(&Till);
			Clerk->Play(EPersonAct::Fiddle);
		}
		else if (SinceAimed > 9.f)
		{
			PressButton(TEXT("And now I call somebody."));
			SetRobbery(ERobbery::Over);
			ClosedTime = ShopClosedTime;
			Clerk->Play(EPersonAct::Cower);
		}
		return;

	case ERobbery::Fills:
	{
		if (bShot)
		{
			Hurry(8.f, 0.5f);
			SayOne(ClerkHurryLines);
		}
		// Nobody looks: then the hands go somewhere else
		const float Nerve = 0.9f + 2.2f * FearNow;
		if (Courage == ECourage::Shotgun && Filled > 0.15f && SinceAimed > Nerve)
		{
			SetRobbery(ERobbery::Fights);
			SayOne(ClerkFightLines);
			ShotPause = 1.1f;
			return;
		}
		if (Courage == ECourage::Button && Filled > 0.3f && (SinceAimed > Nerve || (Filled > 0.6f && FearNow < 0.45f)))
		{
			PressButton(nullptr);
		}
		if (SinceAimed > 1.2f)
		{
			Clerk->Play(EPersonAct::HandsUp);
			if (LinePause <= 0.f)
			{
				SayOne(ClerkWaitLines);
			}
			if (SinceAimed > 14.f || !bInside)
			{
				PressButton(TEXT("And now I call somebody."));
				SetRobbery(ERobbery::Over);
				ClosedTime = ShopClosedTime;
			}
			return;
		}
		Clerk->Play(EPersonAct::Fiddle);
		Filled = FMath::Min(1.f, Filled + DeltaSeconds / BagFillTime * (HurryTime > 0.f ? 2.1f : 1.f));
		if (LinePause <= 0.f)
		{
			SayOne(ClerkFillsLines);
			LinePause = 6.f;
		}
		if (!BagOnCounter->IsVisible())
		{
			BagOnCounter->SetVisibility(true);
		}
		BagOnCounter->SetRelativeScale3D(FVector(0.5 + 0.35 * Filled, 0.95, 0.78 + 0.1 * Filled));
		if (Filled >= 1.f)
		{
			SetRobbery(ERobbery::Ready);
			Clerk->Play(EPersonAct::HandsUp);
			SayOne(ClerkReadyLines);
		}
		return;
	}

	case ERobbery::Ready:
		if (Courage == ECourage::Shotgun && SinceAimed > 1.2f + 4.f * FearNow && bInside && FearNow < 0.9f)
		{
			SetRobbery(ERobbery::Fights);
			SayOne(ClerkFightLines);
			ShotPause = 1.1f;
		}
		return;

	case ERobbery::Fights:
	{
		const FVector Chest = Hasan.GetActorLocation() + FVector(0.0, 0.0, 18.0);
		ShotPause -= DeltaSeconds;
		const bool bGone = Hasan.GetDownTime() >= 0.f || !bInside;
		if (bGone && RobberyTime > 3.f)
		{
			PressButton(nullptr);
			SetRobbery(ERobbery::Over);
			ClosedTime = ShopClosedTime;
			const FVector Way = ToWorld(FVector(ShopClerk.X, 0.0, 120.0));
			Clerk->Stay(&Way);
			Clerk->Play(EPersonAct::None);
			return;
		}
		Clerk->AimAt(Chest, ShotPause <= 0.f && !bGone);
		if (ShotPause <= 0.f)
		{
			ShotPause = FMath::FRandRange(1.3f, 1.9f);
		}
		return;
	}

	default:
		return;
	}
}

void ALaedeli::UpdateAlarm(const AHasanCharacter& Hasan, float DeltaSeconds)
{
	if (RingTime > 0.f)
	{
		RingTime -= DeltaSeconds;
		RingPause -= DeltaSeconds;
		if (RingPause <= 0.f)
		{
			RingPause = 0.55f;
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Beep, ToWorld(FVector(0.0, 0.0, 280.0)), 0.7f);
		}
	}
	if (CallTime >= 0.f)
	{
		CallTime -= DeltaSeconds;
		APolice* Police = CallTime < 0.f ? APolice::Get(GetWorld()) : nullptr;
		if (Police && Hasan.GetDownTime() < 0.f)
		{
			Police->TakeAlarm(GetActorLocation());
			// With a weapon it is another number
			if (Robbery != ERobbery::None && Police->GetStars() < 2)
			{
				Police->SetStars(2);
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------
// What he can do here
// ---------------------------------------------------------------------------------------------

FString ALaedeli::FindHint(const AHasanCharacter& Hasan) const
{
	const FVector Local = ToLocal(Hasan.GetActorLocation());
	if (Local.Z < 0.0 || Local.Z > ShopHigh || Hasan.GetDownTime() >= 0.f)
	{
		return FString();
	}
	const bool bFree = !Missions.IsValid() || !Missions->IsInScene();
	const double ToCustomer = FVector2D::Distance(FVector2D(Local), FVector2D(ShopCustomer));
	const double ToSafe = FVector2D::Distance(FVector2D(Local), FVector2D(-265.0, -360.0));
	if (!bFree)
	{
		return FString();
	}
	if (ToSafe < 85.0)
	{
		return bSafeOpen ? FString(SafeFrancs > 0 ? TEXT("E / D-pad right: into the bag with it") : TEXT("")) : FString(TEXT("E / D-pad right: turn the dial and listen"));
	}
	if (Robbery == ERobbery::Fills || Robbery == ERobbery::HandsUp)
	{
		return Local.X < ShopFront + 40.0 && Local.X > ShopBack && FMath::Abs(Local.Y) < ShopHalfY ? FString(TEXT("Keep the gun on them.   E / D-pad right: shout")) : FString();
	}
	const bool bAtTill = ToCustomer < 125.0 || (IsBehindCounter(Local) && FVector2D::Distance(FVector2D(Local), FVector2D(ShopTill)) < 140.0);
	if (!bAtTill)
	{
		return FString();
	}
	if (Robbery == ERobbery::Ready || (Robbery == ERobbery::Fights && Filled >= 1.f))
	{
		return FString(TEXT("E / D-pad right: take the bag"));
	}
	if (!HasClerk() && Clerk.IsValid() && TillFrancs > 0)
	{
		return FString(TEXT("E / D-pad right: empty the till"));
	}
	return Robbery == ERobbery::None && HasClerk() && ToCustomer < 125.0 ? FString(TEXT("E / D-pad right: buy something")) : FString();
}

bool ALaedeli::Use(AHasanCharacter& Hasan)
{
	if (bListOpen || bDialing || FindHint(Hasan).IsEmpty())
	{
		return false;
	}
	const FVector Local = ToLocal(Hasan.GetActorLocation());
	if (FVector2D::Distance(FVector2D(Local), FVector2D(-265.0, -360.0)) < 85.0)
	{
		if (!bSafeOpen)
		{
			BeginDial(Hasan);
			return true;
		}
		Hasan.Bag->Add(SafeFrancs, SafeMarked);
		UE_LOG(LogTemp, Log, TEXT("The safe: %d francs"), SafeFrancs);
		SafeFrancs = 0;
		SafeMarked = 0;
		Notes->SetVisibility(false);
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Pump, Hasan.GetActorLocation(), 0.4f);
		return true;
	}
	if (Robbery == ERobbery::Fills || Robbery == ERobbery::HandsUp)
	{
		static const TCHAR* const Shouts[] = { TEXT("Faster!"), TEXT("The big notes too!"), TEXT("Hopp, hopp! I'm on my break!"), TEXT("Not the coins!") };
		if (HurryTime < 2.5f)
		{
			Hasan.Weapons->Say(Shouts[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(Shouts)) - 1)]);
			Hurry(4.5f, 0.2f);
			if (LinePause < 4.f)
			{
				SayOne(ClerkHurryLines);
			}
		}
		return true;
	}
	if (Robbery == ERobbery::Ready || Robbery == ERobbery::Fights || !HasClerk())
	{
		const bool bBag = Robbery != ERobbery::Over;
		// Without help he only finds half of it
		const int32 Francs = bBag ? TillFrancs : TillFrancs / 2;
		Hasan.Bag->Add(Francs, bBag ? TillMarked : TillMarked / 2);
		TillFrancs = 0;
		TillMarked = 0;
		Filled = 0.f;
		BagOnCounter->SetVisibility(false);
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Swing, Hasan.GetActorLocation(), 0.5f);
		if (APolice* Police = APolice::Get(GetWorld()))
		{
			Police->NoteCrime(ECrime::Theft, GetActorLocation(), nullptr);
		}
		if (Robbery == ERobbery::Ready)
		{
			SetRobbery(ERobbery::Over);
			ClosedTime = ShopClosedTime;
			Clerk->Play(EPersonAct::Cower);
			// As soon as he is out of the door somebody finds the courage. Whoever is really afraid waits a bit longer
			if (CallTime < 0.f && RingTime <= 0.f)
			{
				CallTime = 14.f + 22.f * FearNow;
			}
		}
		return true;
	}
	OpenList(Hasan);
	return true;
}

// ---------------------------------------------------------------------------------------------
// Buying
// ---------------------------------------------------------------------------------------------

void ALaedeli::OpenList(AHasanCharacter& Hasan)
{
	bListOpen = true;
	Menu.Row = 0;
	Menu.Title = TEXT("Lädeli 24");
	Menu.Keys = TEXT("Enter / A: buy      Backspace / B: leave");
	Hasan.Freeze(true);
	DescribeList(Hasan);
	FListMenu::Show(this, &Menu);
	Clerk->LookTo(Hasan.GetActorLocation() + FVector(0.0, 0.0, 60.0), 6.f);
}

void ALaedeli::DescribeList(const AHasanCharacter& Hasan)
{
	const int32 Money = Hasan.Wallet->GetCash() + Hasan.Wallet->GetAccount();
	Menu.Purse = UHasanWalletComponent::ToText(Money);
	Menu.Rows.Reset();
	for (const FShopGoods& Each : ShopGoods)
	{
		FListRow Goods;
		Goods.Name = Each.Name;
		Goods.State = UHasanWalletComponent::ToText(Each.Francs);
		Goods.Look = Each.Francs > Money ? EListLook::Red : EListLook::Normal;
		Menu.Rows.Add(Goods);
	}
	Menu.Text = ShopGoods[FMath::Clamp(Menu.Row, 0, NumShopGoods - 1)].Text;
}

void ALaedeli::Buy(AHasanCharacter& Hasan)
{
	const FShopGoods& Goods = ShopGoods[FMath::Clamp(Menu.Row, 0, NumShopGoods - 1)];
	if (!Hasan.Wallet->Pay(Goods.Francs))
	{
		Clerk->Say(TEXT("This is not a charity. The charity is opposite."), 3.f);
		return;
	}
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, ToWorld(ShopTill), 0.5f);
	UHasanHealthComponent& Health = *Hasan.Health;
	switch (Goods.Kind)
	{
	case EGoods::Food:
		Health.Restore(100.f * Health.GetPart() + Goods.Good, 100.f * Health.GetVest());
		Hasan.ActOut(EPersonAct::Eat);
		break;
	case EGoods::Drink:
		Health.UseStamina(-Goods.Good);
		Hasan.Instinct->Fill();
		Hasan.ActOut(EPersonAct::Eat);
		break;
	default:
	{
		// On average three of the five francs come back. Like in real life, but honest
		const float Dice = FMath::FRand();
		const int32 Won = Dice < 0.0002f ? 5000 : Dice < 0.004f ? 200 : Dice < 0.03f ? 20 : Dice < 0.2f ? 5 : 0;
		if (Won > 0)
		{
			Hasan.Wallet->AddCash(Won);
		}
		Menu.Text = Won > 5 ? FString::Printf(TEXT("%s! He looks at it three times, and then at the shopkeeper."), *UHasanWalletComponent::ToText(Won))
			: Won > 0 ? FString(TEXT("Five francs. He has won his own money back.")) : FString(TEXT("Nothing. But the silver dust is on his trousers for ever."));
		const FString Result = Menu.Text;
		DescribeList(Hasan);
		Menu.Text = Result;
		return;
	}
	}
	DescribeList(Hasan);
}

// ---------------------------------------------------------------------------------------------
// The safe
// ---------------------------------------------------------------------------------------------

int32 ALaedeli::GetDialNumber() const
{
	return FMath::RoundToInt32(DialPlace) % 100;
}

void ALaedeli::BeginDial(AHasanCharacter& Hasan)
{
	bDialing = true;
	CodeStep = 0;
	DialSpeed = 0.0;
	LastNumber = GetDialNumber();
	const FVector Knees = FVector(-262.0, -318.0, 0.0);
	const FVector DialSpot = SafeHinge + SafeDialPlace;
	if (Missions.IsValid())
	{
		Missions->PutHasan(ToWorld(Knees), static_cast<float>(GetActorRotation().Yaw + (DialSpot - Knees).Rotation().Yaw));
	}
	Hasan.Freeze(true);
	Hasan.ActOut(EPersonAct::Wrench);
	if (!Camera)
	{
		Camera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, FActorSpawnParameters());
	}
	APlayerController* Player = Cast<APlayerController>(Hasan.GetController());
	if (Camera && Player)
	{
		const FVector Eye = ToWorld(FVector(-196.0, -388.0, 92.0));
		const FVector Look = ToWorld(DialSpot + FVector(0.0, 0.0, 2.0));
		Camera->GetCameraComponent()->bConstrainAspectRatio = false;
		Camera->GetCameraComponent()->SetFieldOfView(44.f);
		Camera->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation() + FRotator(0.0, -8.0, 0.0));
		Player->SetViewTarget(Camera);
	}
	Menu.Row = 0;
	Menu.Title = TEXT("Zingg & Söhne, 1951");
	Menu.Purse = FString();
	Menu.Keys = TEXT("A D / left stick: turn      Enter / A: try      Backspace / B: leave");
	DescribeDial();
	FListMenu::Show(this, &Menu);
}

void ALaedeli::EndDial(bool bOpened)
{
	bDialing = false;
	FListMenu::Show(nullptr, nullptr);
	AHasanCharacter* Hasan = Missions.IsValid() ? Missions->GetHasan() : nullptr;
	if (!Hasan)
	{
		return;
	}
	if (Hasan->GetDownTime() < 0.f)
	{
		Hasan->Freeze(false);
	}
	if (APlayerController* Player = Cast<APlayerController>(Hasan->GetController()))
	{
		Player->SetViewTarget(Hasan);
	}
	if (bOpened)
	{
		OpenSafe(0.f);
	}
}

void ALaedeli::DescribeDial()
{
	Menu.Rows.Reset();
	static const TCHAR* const Ways[NumCodes] = { TEXT("First number, to the right"), TEXT("Second, to the left"), TEXT("Third, to the right") };
	for (int32 Index = 0; Index < NumCodes; ++Index)
	{
		FListRow Each;
		Each.Name = Ways[Index];
		Each.State = Index <= CodeStep ? FString::Printf(TEXT("%02d"), Index < CodeStep ? Codes[Index] : GetDialNumber()) : FString(TEXT("--"));
		Each.Look = Index < CodeStep ? EListLook::Grey : EListLook::Normal;
		Menu.Rows.Add(Each);
	}
	Menu.Row = FMath::Min(CodeStep, NumCodes - 1);
	Menu.Text = TEXT("Turn slowly. Near the right number it gets louder, and the controller trembles. On the number it clacks. Then try it.");
}

void ALaedeli::TryNumber(const AHasanCharacter& Hasan)
{
	const int32 Off = FMath::Abs(GetDialNumber() - Codes[CodeStep]);
	if (FMath::Min(Off, 100 - Off) <= 1)
	{
		++CodeStep;
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Pump, Hasan.GetActorLocation(), 0.55f);
		AHasanCharacter::Rumble(GetWorld(), 0.5f, 0.15f);
		if (CodeStep >= NumCodes)
		{
			EndDial(/*bOpened*/ true);
		}
		return;
	}
	// Back to the beginning: it is a good safe
	CodeStep = 0;
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitMetal, Hasan.GetActorLocation(), 0.5f);
}

void ALaedeli::UpdateDial(AHasanCharacter& Hasan, float DeltaSeconds)
{
	const APlayerController* Player = Cast<APlayerController>(Hasan.GetController());
	const EListKey Key = Player ? FListMenu::ReadKey(*Player) : EListKey::Back;
	const APolice* Police = APolice::Find(GetWorld());
	if (Key == EListKey::Back || Hasan.GetDownTime() >= 0.f || Hasan.Health->GetPain() > 0.6f || (Police && Police->IsSeen()))
	{
		EndDial(/*bOpened*/ false);
		return;
	}
	if (Key == EListKey::Ok)
	{
		TryNumber(Hasan);
		if (!bDialing)
		{
			return;
		}
	}
	// ---- A short touch is one number, and whoever holds it gets faster ----
	const double Stick = Player->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	const double Keys = (Player->IsInputKeyDown(EKeys::D) || Player->IsInputKeyDown(EKeys::Right) || Player->IsInputKeyDown(EKeys::Gamepad_DPad_Right) ? 1.0 : 0.0)
		- (Player->IsInputKeyDown(EKeys::A) || Player->IsInputKeyDown(EKeys::Left) || Player->IsInputKeyDown(EKeys::Gamepad_DPad_Left) ? 1.0 : 0.0);
	const double Wanted = FMath::Abs(Stick) > 0.2 ? Stick : Keys;
	DialSpeed = Wanted == 0.0 ? 0.0 : FMath::Clamp(DialSpeed + (Wanted * DialFast - DialSpeed) * FMath::Min(1.0, 1.6 * DeltaSeconds) + (DialSpeed == 0.0 ? Wanted * 4.0 : 0.0), -DialFast, DialFast);
	DialPlace = FMath::Fmod(DialPlace + DialSpeed * DeltaSeconds + 100.0, 100.0);

	const int32 Number = GetDialNumber();
	if (Number != LastNumber)
	{
		LastNumber = Number;
		const int32 Off = FMath::Abs(Number - Codes[CodeStep]);
		const double Far = FMath::Min(Off, 100 - Off);
		// Only if he turns the way that this number wants
		const bool bRightWay = (CodeStep % 2 == 0) == (DialSpeed > 0.0);
		const float Close = bRightWay ? static_cast<float>(FMath::Clamp(1.0 - Far / DialClose, 0.0, 1.0)) : 0.f;
		const bool bClack = bRightWay && Off == 0;
		UHasanWeaponsComponent::PlayAt(GetWorld(), bClack ? EGunSound::Pump : EGunSound::Click, Hasan.GetActorLocation(), bClack ? 0.45f : 0.06f + 0.22f * Close);
		DialShake = bClack ? 1.f : FMath::Max(DialShake, 0.4f * Close);
		if (Close > 0.f)
		{
			AHasanCharacter::Rumble(GetWorld(), bClack ? 0.7f : 0.22f * Close, bClack ? 0.14f : 0.05f);
		}
	}
	// It trembles a little, so that one can also see it
	DialShake = FMath::Max(0.f, DialShake - DeltaSeconds * 5.f);
	Dial->SetRelativeLocation(SafeDialPlace + FVector(0.0, 0.25 * DialShake * FMath::Sin(60.0 * GetWorld()->GetTimeSeconds()), 0.0));
	Dial->SetRelativeRotation(FRotator(0.0, 0.0, 3.6 * DialPlace));
	DescribeDial();
}

void ALaedeli::OpenSafe(float Burnt)
{
	if (bSafeOpen)
	{
		return;
	}
	bSafeOpen = true;
	SafeFrancs = FMath::RoundToInt32(SafeFrancs * (1.f - Burnt));
	SafeMarked = FMath::RoundToInt32(SafeMarked * (1.f - Burnt));
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitMetal, ToWorld(SafeMiddle), 0.6f);
}

void ALaedeli::TakeBlast(const FVector& Location, float Power)
{
	const FVector Local = ToLocal(Location);
	if (Local.Size() > 900.0)
	{
		return;
	}
	if ((Local - SafeMiddle).Size() < 190.0 * Power && Local.X < ShopDivide && !bSafeOpen)
	{
		if (bDialing)
		{
			EndDial(/*bOpened*/ false);
		}
		OpenSafe(FMath::FRandRange(0.3f, 0.5f));
		if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
		{
			for (int32 Puff = 0; Puff < 5; ++Puff)
			{
				Effects->AddDust(ToWorld(SafeMiddle + FVector(40.0 + 12.0 * Puff, FMath::FRandRange(-25.0, 25.0), 5.0 + 14.0 * Puff)), GetActorForwardVector(), 40.f);
			}
		}
	}
	if (FMath::Abs(Local.X) < 500.0 && FMath::Abs(Local.Y) < 550.0)
	{
		PressButton(nullptr); // it hears that by itself
	}
}
