// Grand Theft Automechatroniker

#include "KebabStand.h"
#include "AutoModel.h"
#include "AutoSave.h"
#include "GameClock.h"
#include "GunSounds.h"
#include "HasanBelly.h"
#include "HasanBodyComponent.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanPhone.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "Mission.h"
#include "MissionCast.h"
#include "PersonActing.h"
#include "PersonModels.h"
#include "UsePlace.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/KebabSign.inl"
#include "ModelData/KebabSpit.inl"
#include "ModelData/KebabStand.inl"

namespace
{
	// ---- The same numbers as in Tools/Blender/kebab.py, with Y to the right ----
	const FVector KebabSpitFoot(92.0, -165.0, 106.0);
	const FVector KebabSignFoot(0.0, 0.0, 302.0);
	/** Where the cook stands: at the hatch, at the window, at the spit */
	const FVector CookHatch(38.0, 0.0, 0.0);
	const FVector CookWindow(-92.0, 0.0, 0.0);
	const FVector CookSpit(26.0, -160.0, 0.0);
	/** On the way to the spit he has to go around nothing, but not through the counter */
	constexpr float CookSpeed = 170.f;
	constexpr double CookComes = 5000.0;
	constexpr double CookGoes = 7000.0;
	/** Seconds at the spit */
	constexpr float CutTime = 3.4f;

	struct FDish
	{
		const TCHAR* Name;
		int32 Francs;
		const TCHAR* Text;
		FMeal Meal;
		/** With everything, without onions, extra hot */
		bool bStyles;
		/** Comes from the spit */
		bool bMeat;
	};
	const FDish Dishes[] = {
		{ TEXT("Döner kebap"), 12, TEXT("In a quarter of a flat bread. The napkin is only decoration."), { EFood::Kebab, 45.f, 0.12f, 0.36f }, true, true },
		{ TEXT("Dürüm"), 13, TEXT("The same, but rolled. Can be eaten with one hand, the other one steers."), { EFood::Durum, 50.f, 0.13f, 0.38f }, true, true },
		{ TEXT("Falafel"), 11, TEXT("Without meat. The cook looks at him for one second longer than necessary."), { EFood::Kebab, 35.f, 0.05f, 0.3f }, true, false },
		{ TEXT("Fries"), 7, TEXT("Counted, so that nobody gets one too many."), { EFood::Fries, 22.f, 0.1f, 0.22f }, false, false },
		{ TEXT("Chef-Box"), 16, TEXT("Meat on fries on meat. The chef eats something else."), { EFood::Fries, 70.f, 0.2f, 0.55f }, true, true },
		{ TEXT("Ayran"), 4, TEXT("Salt, water, yoghurt. Breath for one long sprint, and for nobody who stands near him."), { EFood::Drink, 5.f, 0.f, 0.05f }, false, false },
		{ TEXT("Beer from the bottom drawer"), 5, TEXT("Officially it does not exist. Unofficially it is cold."), { EFood::Drink, 0.f, 0.015f, 0.05f, false, 1.f }, false, false } };
	constexpr int32 NumDishes = static_cast<int32>(UE_ARRAY_COUNT(Dishes));

	struct FDishStyle
	{
		const TCHAR* Name;
		const TCHAR* Text;
	};
	const FDishStyle DishStyles[] = {
		{ TEXT("With everything"), TEXT("The only right answer. The people behind him nod.") },
		{ TEXT("Without onions"), TEXT("Perhaps he wants to talk to somebody today.") },
		{ TEXT("Extra hot"), TEXT("For the instinct. For the day after tomorrow too.") } };
	constexpr int32 NumDishStyles = static_cast<int32>(UE_ARRAY_COUNT(DishStyles));
	constexpr int32 HotStyle = 2;

	const TCHAR* const CookHelloLines[] = {
		TEXT("Salü Chef! What will it be?"),
		TEXT("Hasan! The usual, or are you on a diet? ... So the usual."),
		TEXT("Chef! Best kebab in the whole valley! Second best, but the first one is closed!") };
	const TCHAR* const CookWindowLines[] = {
		TEXT("Dürüm Drive, one moment! ... So. Speak!"),
		TEXT("Engine off, please, my salad is breathing that."),
		TEXT("Nice car! The bumper too, wherever it is.") };
	const TCHAR* const CookStyleLines[] = {
		TEXT("Mit alles?"),
		TEXT("With everything? Say yes."),
		TEXT("Salad, onions, hot? It's all free. The napkin isn't.") };
	const TCHAR* const CookCutsLines[] = {
		TEXT("Look at this meat. LOOK at it. It has a better life than me."),
		TEXT("Twenty years I've been cutting here. The knife is older than you."),
		TEXT("Slowly. Good things need time. And bad knives too."),
		TEXT("The sauce? Family recipe. From the family of the wholesaler.") };
	const TCHAR* const CookGivesLines[] = {
		TEXT("Voilà, Chef! Eat while it drips!"),
		TEXT("En Guete! And not above the seats!"),
		TEXT("Here. If it's too hot, it wasn't me.") };
	const TCHAR* const CookFullLines[] = {
		TEXT("Chef... that's your third. I need customers who stay alive."),
		TEXT("No. Go for a walk first. Around the lake.") };
	const TCHAR* const CookPoorLines[] = {
		TEXT("Without money there's only the smell."),
		TEXT("Your card says no, and it says it very loudly.") };
	const TCHAR* const CookNothingLines[] = {
		TEXT("Just looking? This isn't a museum!"),
		TEXT("Fine. The spit turns without you too.") };
	const TCHAR* const CookWrongLines[] = {
		TEXT("Wrong way round! Are you going to shout through the whole car?"),
		TEXT("Other direction, Chef! The arrows aren't art!") };
	const TCHAR* const CookFarLines[] = {
		TEXT("Closer! My arm isn't two metres long!"),
		TEXT("Shall I throw it? I throw badly. Closer!") };

	const TCHAR* const CookSoldLines[] = {
		TEXT("Sold! From today you're the Chef, Chef. I stay the one who works."),
		TEXT("Thank you, Chef. The fat trap is yours now too. Congratulations.") };
	const TCHAR* const CookBossLines[] = {
		TEXT("Chef! The real one this time! What will it be?"),
		TEXT("Boss! Business is good! Don't look at the fridge!"),
		TEXT("Chef, somebody wanted to pay with a bus ticket. I gave change.") };
	const TCHAR* const CookTillLines[] = {
		TEXT("Here, Chef. It's all there. Almost all. It's most of it."),
		TEXT("Count it at home, not in front of the customers."),
		TEXT("Smells of onions, but the bank takes it.") };
	const TCHAR* const CookEmptyLines[] = { TEXT("Chef, you've only just emptied it. Let the people get hungry first.") };

	constexpr int32 StandFrancs = 14000;
	/** Per hour of the game clock. After two days the till is full, and the cook stops counting */
	constexpr float StandEarns = 60.f;
	constexpr float StandTillFull = 48.f * StandEarns;

	void AddKebabWall(AActor& Owner, const FVector& Low, const FVector& Top)
	{
		UBoxComponent* Wall = NewObject<UBoxComponent>(&Owner);
		Wall->SetupAttachment(Owner.GetRootComponent());
		Wall->SetRelativeLocation(0.5 * (Low + Top));
		Wall->InitBoxExtent(0.5 * (Top - Low));
		Wall->SetCollisionProfileName(TEXT("BlockAll"));
		Wall->SetGenerateOverlapEvents(false);
		Wall->RegisterComponent();
	}
}

AKebabStand::AKebabStand()
{
	PrimaryActorTick.bCanEverTick = true;
	const auto AddMesh = [this](const TCHAR* MeshName, const FVector& Place)
	{
		UProceduralMeshComponent* Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(MeshName);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (RootComponent)
		{
			Mesh->SetupAttachment(RootComponent);
			Mesh->SetRelativeLocation(Place);
		}
		else
		{
			RootComponent = Mesh;
		}
		return Mesh;
	};
	const auto AddLamp = [this](const TCHAR* LampName, const FVector& Place, float Radius)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(LampName);
		Light->SetupAttachment(RootComponent);
		Light->SetRelativeLocation(Place);
		Light->SetLightColor(FLinearColor(1.f, 0.88f, 0.68f));
		Light->SetAttenuationRadius(Radius);
		Light->SetIntensity(0.f);
		Light->SetCastShadows(false);
		return Light;
	};
	Hut = AddMesh(TEXT("Hut"), FVector::ZeroVector);
	Spit = AddMesh(TEXT("Spit"), KebabSpitFoot);
	Sign = AddMesh(TEXT("Sign"), KebabSignFoot);
	Lamp = AddLamp(TEXT("Lamp"), FVector(0.0, 0.0, 240.0), 600.f);
	Lamp->SetIntensity(5000.f);
	OutsideLamps.Add(AddLamp(TEXT("FrontLamp"), FVector(260.0, 0.0, 260.0), 900.f));
	OutsideLamps.Add(AddLamp(TEXT("BackLamp"), FVector(-260.0, 0.0, 260.0), 900.f));
	OutsideLamps.Add(AddLamp(TEXT("RoofLamp"), FVector(150.0, 0.0, 400.0), 500.f));
}

AKebabStand* AKebabStand::Put(UWorld* World, const FVector& Ground, float Yaw, const FString& NewName)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AKebabStand* Stand = World->SpawnActor<AKebabStand>(AKebabStand::StaticClass(), Ground, FRotator(0.0, Yaw, 0.0), Params);
	if (!Stand || NewName.IsEmpty())
	{
		return Stand;
	}
	Stand->Name = NewName;
	const TWeakObjectPtr<AKebabStand> Self(Stand);
	const FString Key = TEXT("Stand.") + NewName;
	AutoSaves::AddPart(Key,
		[Self, Key](UAutoSaveGame& Game)
		{
			if (Self.IsValid())
			{
				Game.Numbers.Add(Key, Self->bOwned ? 1.0 : 0.0);
				Game.Numbers.Add(Key + TEXT(".Till"), Self->Till);
			}
		},
		[Self, Key](const UAutoSaveGame& Game)
		{
			if (Self.IsValid())
			{
				Self->bOwned = Game.Numbers.FindRef(Key) > 0.5;
				Self->Till = static_cast<float>(Game.Numbers.FindRef(Key + TEXT(".Till")));
				// The clock has been set as well: that is not time that has passed
				Self->LastHour = -1.0;
			}
		});
	return Stand;
}

void AKebabStand::BeginPlay()
{
	Super::BeginPlay();
	AutoModels::Build(Hut, AutoData_KebabStand::Model);
	AutoModels::Build(Spit, AutoData_KebabSpit::Model);
	AutoModels::Build(Sign, AutoData_KebabSign::Model);

	// ---- The floor, four walls with two holes, the roof ----
	AddKebabWall(*this, FVector(-150.0, -260.0, -20.0), FVector(150.0, 260.0, 8.0));
	for (const double Side : { -1.0, 1.0 })
	{
		AddKebabWall(*this, FVector(-150.0, Side * 255.0 - 5.0, 0.0), FVector(150.0, Side * 255.0 + 5.0, 275.0));
	}
	const auto AddFront = [this](double X, double From, double To, double Sill, double Lintel)
	{
		AddKebabWall(*this, FVector(X - 5.0, -260.0, 0.0), FVector(X + 5.0, From, 275.0));
		AddKebabWall(*this, FVector(X - 5.0, To, 0.0), FVector(X + 5.0, 260.0, 275.0));
		AddKebabWall(*this, FVector(X - 5.0, From, 0.0), FVector(X + 5.0, To, Sill));
		AddKebabWall(*this, FVector(X - 5.0, From, Lintel), FVector(X + 5.0, To, 275.0));
	};
	AddFront(145.0, -110.0, 150.0, 104.0, 216.0);
	AddFront(-145.0, -62.0, 62.0, 98.0, 206.0);
	AddKebabWall(*this, FVector(-180.0, -280.0, 275.0), FVector(180.0, 280.0, 302.0));
	// The counter inside, and what stands around outside
	AddKebabWall(*this, FVector(69.0, -205.0, 0.0), FVector(145.0, 173.0, 98.0));
	for (const double Side : { -215.0, 215.0 })
	{
		AddKebabWall(*this, FVector(304.0, Side - 26.0, 0.0), FVector(356.0, Side + 26.0, 109.0));
	}
	AddKebabWall(*this, FVector(186.0, -326.0, 0.0), FVector(238.0, -274.0, 99.0));
	for (const double Post : { -90.0, 90.0 })
	{
		AddKebabWall(*this, FVector(-181.0, Post - 5.0, 0.0), FVector(-171.0, Post + 5.0, 60.0));
	}
	AddKebabWall(*this, FVector(-184.0, -345.0, 0.0), FVector(-172.0, -215.0, 230.0));

	const TWeakObjectPtr<AKebabStand> Self(this);
	FUsePlace Hatch;
	Hatch.Owner = this;
	Hatch.GetHint = [Self](const AHasanCharacter& Hasan) { return Self.IsValid() && Self->CanOrder(Hasan) ? FString(TEXT("E / D-pad right: order something to eat")) : FString(); };
	Hatch.Use = [Self](AHasanCharacter& Hasan) { return Self.IsValid() && Self->Use(Hasan); };
	UsePlaces::Add(Hatch);
}

// ---------------------------------------------------------------------------------------------
// The cook
// ---------------------------------------------------------------------------------------------

bool AKebabStand::HasCook() const
{
	return Cook.IsValid() && Cook->IsUpright();
}

void AKebabStand::SayOne(TArrayView<const TCHAR* const> Lines)
{
	if (HasCook())
	{
		Cook->Say(Lines[Topic++ % Lines.Num()], 3.4f);
		LinePause = 4.f;
	}
}

void AKebabStand::UpdateCook(const AHasanCharacter& Hasan)
{
	const double Far = (Hasan.GetActorLocation() - GetActorLocation()).Size2D();
	if (Cook.IsValid())
	{
		if (Far > CookGoes)
		{
			Cook->Destroy();
			Cook = nullptr;
		}
		return;
	}
	if (Far < CookComes)
	{
		Cook = AMate::Make(GetWorld(), PersonModels::Casual, ToWorld(CookHatch + FVector(0.0, 0.0, 8.0)), static_cast<float>(GetActorRotation().Yaw));
	}
}

bool AKebabStand::CanOrder(const AHasanCharacter& Hasan) const
{
	const FVector Local = ToLocal(Hasan.GetActorLocation());
	return Order == EOrder::None && HasCook() && Local.X > 150.0 && Local.X < 275.0 && Local.Y > -125.0 && Local.Y < 165.0 && Local.Z > 0.0 && Local.Z < 200.0
		&& !Hasan.IsFrozen() && !Hasan.Belly->IsEating() && !Hasan.Body->IsBusyWithCar();
}

bool AKebabStand::Use(AHasanCharacter& Hasan)
{
	if (!CanOrder(Hasan))
	{
		return false;
	}
	OpenList(Hasan, nullptr);
	return true;
}

// ---------------------------------------------------------------------------------------------
// The window for cars
// ---------------------------------------------------------------------------------------------

void AKebabStand::UpdateLane(AHasanCharacter& Hasan, float DeltaSeconds)
{
	AHasanCar* Driven = Missions->GetHisCar();
	const FVector Local = Driven ? ToLocal(Driven->GetActorLocation()) : FVector::ZeroVector;
	const bool bInLane = Driven && Local.X > -640.0 && Local.X < -190.0 && FMath::Abs(Local.Y) < 420.0 && FMath::Abs(Local.Z) < 250.0;
	if (!bInLane)
	{
		bAsked = false;
		WaitTime = 0.f;
		return;
	}
	const bool bStands = FMath::Abs(Driven->GetSpeedKmh()) < 2.f && FMath::Abs(Local.Y) < 130.0;
	WaitTime = bStands ? WaitTime + DeltaSeconds : 0.f;
	if (bAsked || WaitTime < 0.6f || !Driven->IsDriven() || Hasan.Belly->IsEating() || Hasan.GetDownTime() >= 0.f)
	{
		return;
	}
	const double Along = FVector::DotProduct(Driven->GetActorForwardVector(), GetActorRightVector());
	if (Along < 0.7 || Local.X < -440.0)
	{
		if (LinePause <= 0.f)
		{
			SayOne(Along < 0.7 ? MakeArrayView(CookWrongLines) : MakeArrayView(CookFarLines));
			LinePause = 7.f;
		}
		return;
	}
	bAsked = true;
	OpenList(Hasan, Driven);
}

// ---------------------------------------------------------------------------------------------
// One order
// ---------------------------------------------------------------------------------------------

void AKebabStand::OpenList(AHasanCharacter& Hasan, AHasanCar* NewCar)
{
	Car = NewCar;
	const FVector Customer = NewCar ? NewCar->GetActorLocation() + FVector(0.0, 0.0, 60.0) : Hasan.GetActorLocation() + FVector(0.0, 0.0, 60.0);
	Cook->LookTo(Customer, 8.f);
	if (Hasan.Belly->IsFull() && !HasBusiness())
	{
		SayOne(CookFullLines);
		Car = nullptr;
		return;
	}
	if (NewCar)
	{
		Cook->WalkTo({ ToWorld(CookWindow) }, CookSpeed);
		NewCar->Hold(0.4f);
		NewCar->PointCamera(-62.f);
	}
	else
	{
		Hasan.Freeze(true);
	}
	Order = EOrder::Dish;
	OrderTime = 0.f;
	Menu.Row = 0;
	Menu.Title = TEXT("Dürüm Drive");
	SayOne(bOwned ? MakeArrayView(CookBossLines) : NewCar ? MakeArrayView(CookWindowLines) : MakeArrayView(CookHelloLines));
	Describe(Hasan);
	FListMenu::Show(this, &Menu);
}

void AKebabStand::Describe(const AHasanCharacter& Hasan)
{
	const int32 Money = Hasan.Wallet->GetCash() + Hasan.Wallet->GetAccount();
	Menu.Purse = UHasanWalletComponent::ToText(Money);
	Menu.Rows.Reset();
	if (Order == EOrder::Dish)
	{
		for (int32 Which = 0; Which < NumDishes; ++Which)
		{
			FListRow OnList;
			OnList.Name = Dishes[Which].Name;
			OnList.State = UHasanWalletComponent::ToText(GetPrice(Which));
			OnList.Look = GetPrice(Which) > Money ? EListLook::Red : EListLook::Normal;
			Menu.Rows.Add(OnList);
		}
		if (HasBusiness())
		{
			FListRow Business;
			Business.Name = bOwned ? TEXT("Take the till") : TEXT("Buy the stand");
			Business.State = UHasanWalletComponent::ToText(bOwned ? GetTill() : StandFrancs);
			Business.Look = !bOwned && StandFrancs > Money ? EListLook::Red : EListLook::Normal;
			Menu.Rows.Add(Business);
		}
		Menu.Text = Menu.Row < NumDishes ? FString(Dishes[FMath::Max(0, Menu.Row)].Text)
			: bOwned ? FString::Printf(TEXT("About %s in an hour. After two days the till is full, and what comes then is eaten by the cook."), *UHasanWalletComponent::ToText(FMath::RoundToInt32(StandEarns)))
			: FString(TEXT("The hut, the spit, the cook and the smell. It earns money day and night, and the owner eats for half the price."));
		Menu.Keys = Car.IsValid() ? TEXT("Enter / A: order      Backspace / B: drive on") : TEXT("Enter / A: order      Backspace / B: leave");
		return;
	}
	for (const FDishStyle& Each : DishStyles)
	{
		FListRow OnList;
		OnList.Name = Each.Name;
		Menu.Rows.Add(OnList);
	}
	Menu.Text = DishStyles[FMath::Clamp(Menu.Row, 0, NumDishStyles - 1)].Text;
	Menu.Keys = TEXT("Enter / A: like that      Backspace / B: something else");
}

void AKebabStand::Confirm(AHasanCharacter& Hasan)
{
	if (Order == EOrder::Style)
	{
		Style = FMath::Clamp(Menu.Row, 0, NumDishStyles - 1);
		Pay(Hasan);
		return;
	}
	if (Menu.Row >= NumDishes)
	{
		DoBusiness(Hasan);
		return;
	}
	if (Hasan.Belly->IsFull())
	{
		SayOne(CookFullLines);
		return;
	}
	Dish = FMath::Clamp(Menu.Row, 0, NumDishes - 1);
	Style = 0;
	if (GetPrice(Dish) > Hasan.Wallet->GetCash() + Hasan.Wallet->GetAccount())
	{
		SayOne(CookPoorLines);
		return;
	}
	if (!Dishes[Dish].bStyles)
	{
		Pay(Hasan);
		return;
	}
	Order = EOrder::Style;
	Menu.Row = 0;
	SayOne(CookStyleLines);
	Describe(Hasan);
}

void AKebabStand::Pay(AHasanCharacter& Hasan)
{
	if (!Hasan.Wallet->Pay(GetPrice(Dish)))
	{
		SayOne(CookPoorLines);
		EndOrder(Hasan);
		return;
	}
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, ToWorld(CookHatch + FVector(60.0, 60.0, 100.0)), 0.5f);
	FListMenu::Show(this, nullptr);
	Order = EOrder::Making;
	OrderTime = 0.f;
	bSizzles = false;
	Cook->WalkTo({ ToWorld(Dishes[Dish].bMeat ? CookSpit : FVector(CookHatch.X, -60.0, 0.0)) }, CookSpeed);
	if (!Car.IsValid())
	{
		WatchSpit(true);
	}
}

int32 AKebabStand::GetPrice(int32 Which) const
{
	return bOwned ? (Dishes[Which].Francs + 1) / 2 : Dishes[Which].Francs;
}

void AKebabStand::DoBusiness(AHasanCharacter& Hasan)
{
	if (bOwned)
	{
		const int32 Francs = GetTill();
		if (Francs <= 0)
		{
			SayOne(CookEmptyLines);
			return;
		}
		Till -= Francs;
		Hasan.Wallet->AddCash(Francs);
		SayOne(CookTillLines);
	}
	else
	{
		if (!Hasan.Wallet->Pay(StandFrancs))
		{
			SayOne(CookPoorLines);
			return;
		}
		bOwned = true;
		Till = 0.f;
		SayOne(CookSoldLines);
		Hasan.Phone->Bring(EContact::Mama, TEXT("Zemi, the whole stairwell says you have bought a kebab stand. My son, a businessman! Papa asks if family eats for free."));
		UE_LOG(LogTemp, Log, TEXT("Bought: the stand %s"), *Name);
	}
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, ToWorld(CookHatch + FVector(60.0, 60.0, 100.0)), 0.7f);
	Describe(Hasan);
}

void AKebabStand::Earn()
{
	const double Hour = GameClock::GetHour(GetWorld());
	// A spit without a cook earns nothing
	if (bOwned && LastHour >= 0.0 && (!Cook.IsValid() || HasCook()))
	{
		Till = FMath::Min(StandTillFull, Till + StandEarns * static_cast<float>(FMath::Fmod(Hour - LastHour + 24.0, 24.0)));
	}
	LastHour = Hour;
}

void AKebabStand::WatchSpit(bool bWatch)
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player)
	{
		return;
	}
	if (!bWatch)
	{
		if (Camera && Player->GetPawn())
		{
			Player->SetViewTarget(Player->GetPawn());
		}
		return;
	}
	if (!Camera)
	{
		Camera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, FActorSpawnParameters());
	}
	if (Camera)
	{
		// Above the counter, past the bottles
		const FVector Eye = ToWorld(FVector(118.0, 22.0, 166.0));
		const FVector Look = ToWorld(FVector(66.0, -150.0, 143.0));
		Camera->GetCameraComponent()->bConstrainAspectRatio = false;
		Camera->GetCameraComponent()->SetFieldOfView(54.f);
		Camera->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
		Player->SetViewTarget(Camera);
	}
}

void AKebabStand::HandOver(AHasanCharacter& Hasan)
{
	FMeal Meal = Dishes[Dish].Meal;
	Meal.bHot = Dishes[Dish].bStyles && Style == HotStyle;
	SayOne(CookGivesLines);
	EndOrder(Hasan);
	Hasan.Belly->Eat(Meal);
}

void AKebabStand::EndOrder(AHasanCharacter& Hasan)
{
	const bool bWaits = Order == EOrder::Making || Order == EOrder::Brings;
	Order = EOrder::None;
	FListMenu::Show(this, nullptr);
	if (!Car.IsValid())
	{
		if (bWaits)
		{
			WatchSpit(false);
		}
		Hasan.Freeze(false);
	}
	Car = nullptr;
	if (HasCook())
	{
		Cook->Play(EPersonAct::None);
	}
}

void AKebabStand::UpdateOrder(AHasanCharacter& Hasan, float DeltaSeconds)
{
	if (Order == EOrder::None)
	{
		// ---- Nobody here: he looks out of the hatch ----
		if (HasCook() && Cook->IsThere() && LinePause <= 0.f)
		{
			const FVector Local = ToLocal(Cook->GetActorLocation());
			if (FVector::Dist2D(Local, CookHatch) > 40.0 && WaitTime <= 0.f)
			{
				Cook->WalkTo({ ToWorld(CookHatch) }, 110.f);
			}
			else if (WaitTime <= 0.f)
			{
				const FVector Street = ToWorld(FVector(900.0, 0.0, 150.0));
				Cook->Stay(&Street);
			}
		}
		return;
	}
	OrderTime += DeltaSeconds;
	AHasanCar* Waiting = Car.Get();
	const bool bCarGone = Waiting && !Waiting->IsDrivenBy(&Hasan);
	if (!HasCook() || Hasan.GetDownTime() >= 0.f || bCarGone)
	{
		EndOrder(Hasan);
		return;
	}
	if (Waiting)
	{
		Waiting->Hold(0.2f);
	}
	const FVector Customer = Waiting ? ToWorld(FVector(-330.0, 0.0, 130.0)) : ToWorld(FVector(230.0, 20.0, 150.0));
	switch (Order)
	{
	case EOrder::Dish:
	case EOrder::Style:
	{
		if (Cook->IsThere())
		{
			Cook->Stay(&Customer);
		}
		const EListKey Key = OrderTime > 0.15f ? FListMenu::ReadKeyOrLeave(Hasan) : EListKey::None;
		if (Key == EListKey::Up || Key == EListKey::Down)
		{
			Menu.Step(Key == EListKey::Up ? -1 : 1);
			Describe(Hasan);
		}
		else if (Key == EListKey::Ok)
		{
			Confirm(Hasan);
		}
		else if (Key == EListKey::Back && Order == EOrder::Style)
		{
			Order = EOrder::Dish;
			Menu.Row = Dish;
			Describe(Hasan);
		}
		else if (Key == EListKey::Back)
		{
			if (!bOwned)
			{
				SayOne(CookNothingLines);
			}
			EndOrder(Hasan);
		}
		return;
	}
	case EOrder::Making:
	{
		if (!Cook->IsThere())
		{
			OrderTime = 0.f;
			return;
		}
		const FVector Work = Dishes[Dish].bMeat ? ToWorld(KebabSpitFoot + FVector(0.0, 0.0, 40.0)) : ToWorld(FVector(100.0, -60.0, 100.0));
		Cook->Stay(&Work);
		Cook->Play(EPersonAct::Fiddle);
		if (!bSizzles)
		{
			bSizzles = true;
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Sizzle, ToWorld(KebabSpitFoot), 0.8f);
			SayOne(CookCutsLines);
		}
		if (OrderTime > (Dishes[Dish].bMeat ? CutTime : 0.5f * CutTime))
		{
			Order = EOrder::Brings;
			Cook->Play(EPersonAct::None);
			Cook->WalkTo({ ToWorld(Waiting ? CookWindow : CookHatch) }, CookSpeed);
		}
		return;
	}
	default:
		if (Cook->IsThere())
		{
			Cook->Stay(&Customer);
			HandOver(Hasan);
		}
		return;
	}
}

void AKebabStand::Tick(float DeltaSeconds)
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
	for (UPointLightComponent* Light : OutsideLamps)
	{
		Light->SetIntensity(GameClock::IsNight(GetWorld()) ? 7000.f : 0.f);
	}
	UpdateCook(*Hasan);
	Earn();
	if ((Hasan->GetActorLocation() - GetActorLocation()).Size2D() < 20000.0)
	{
		Turned = FMath::Fmod(Turned + DeltaSeconds, 3600.0);
		Sign->SetRelativeRotation(FRotator(0.0, 15.0 * Turned, 0.0));
		Spit->SetRelativeRotation(FRotator(0.0, 40.0 * Turned, 0.0));
	}
	LinePause = FMath::Max(0.f, LinePause - DeltaSeconds);
	if (Order == EOrder::None && HasCook())
	{
		UpdateLane(*Hasan, DeltaSeconds);
	}
	UpdateOrder(*Hasan, DeltaSeconds);
}
