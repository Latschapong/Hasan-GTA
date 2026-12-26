// Grand Theft Automechatroniker

#include "Flat.h"
#include "AutoModel.h"
#include "AutoSave.h"
#include "GameClock.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanHome.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "Haul.h"
#include "Mission.h"
#include "Police.h"
#include "UsePlace.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/Flat0.inl"
#include "ModelData/Flat1.inl"
#include "ModelData/Flat2.inl"
#include "ModelData/FlatBay.inl"
#include "ModelData/FlatDoor.inl"
#include "ModelData/FlatSign.inl"

namespace
{
	// ---- The same numbers as in Tools/Blender/flats.py, with Y to the window ----
	constexpr double FlatX0 = -895.0;
	constexpr double FlatX1 = -250.0;
	constexpr double FlatY0 = 250.0;
	constexpr double FlatY1 = 795.0;
	constexpr double FlatHigh = 250.0;
	/** The door, from inside */
	const FVector FlatDoorInside(-375.0, 250.0, 0.0);
	/** So far below its door is the room */
	constexpr double FlatDeep = 6000.0;
	constexpr int32 NumFlatLevels = 3;

	const TCHAR* const FlatTexts[NumFlatLevels] = {
		TEXT("One room with a character of its own, and the smell of it. A shower, a fridge, a radiator with a mind. The parking space is the best part."),
		TEXT("A floor made of wood, a view of the railway, and neighbours who only write letters. With a parking space."),
		TEXT("Lake view, underfloor heating, a caretaker who also looks after the cars: whatever stands outside at night is like new in the morning.") };
	const FLinearColor FlatLight[NumFlatLevels] = { FLinearColor(1.f, 0.83f, 0.56f), FLinearColor(1.f, 0.92f, 0.8f), FLinearColor(1.f, 0.95f, 0.88f) };

	void AddFlatBox(AActor& Owner, const FTransform& Room, const FVector& Low, const FVector& Top)
	{
		UBoxComponent* Wall = NewObject<UBoxComponent>(&Owner);
		Wall->SetupAttachment(Owner.GetRootComponent());
		Wall->InitBoxExtent(0.5 * (Top - Low));
		Wall->SetCollisionProfileName(TEXT("BlockAll"));
		Wall->SetGenerateOverlapEvents(false);
		Wall->RegisterComponent();
		Wall->SetWorldLocationAndRotation(Room.TransformPosition(0.5 * (Low + Top)), Room.Rotator());
	}
}

AFlat::AFlat()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	const auto AddMesh = [this](const TCHAR* MeshName)
	{
		UProceduralMeshComponent* Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(MeshName);
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return Mesh;
	};
	DoorMesh = AddMesh(TEXT("Door"));
	Sign = AddMesh(TEXT("Sign"));
	BayMesh = AddMesh(TEXT("Bay"));
	RoomMesh = AddMesh(TEXT("Room"));
	Sky = AddMesh(TEXT("Sky"));
	Sky->SetCastShadow(false);
	const auto AddLamp = [this](const TCHAR* LampName, float Radius, TArray<TObjectPtr<UPointLightComponent>>& Lamps)
	{
		UPointLightComponent* Lamp = CreateDefaultSubobject<UPointLightComponent>(LampName);
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetAttenuationRadius(Radius);
		Lamp->SetCastShadows(false);
		Lamp->SetVisibility(false);
		Lamps.Add(Lamp);
	};
	AddLamp(TEXT("RoomLamp"), 900.f, RoomLamps);
	AddLamp(TEXT("KitchenLamp"), 500.f, RoomLamps);
	AddLamp(TEXT("SkyLampLeft"), 420.f, SkyLamps);
	AddLamp(TEXT("SkyLampRight"), 420.f, SkyLamps);
}

AFlat* AFlat::Put(UWorld* World, const FString& NewName, const FVector& Door, float Yaw, const FVector& Bay, float BayYaw, int32 NewLevel, int32 NewFrancs, bool bPainted)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AFlat* Flat = World ? World->SpawnActor<AFlat>(AFlat::StaticClass(), Door, FRotator(0.0, Yaw, 0.0), Params) : nullptr;
	if (!Flat)
	{
		return nullptr;
	}
	Flat->Name = NewName;
	Flat->Level = FMath::Clamp(NewLevel, 0, NumFlatLevels - 1);
	Flat->Francs = NewFrancs;
	Flat->BayPlace = FTransform(FRotator(0.0, BayYaw, 0.0), Bay);
	// He goes in with the window in front of him
	const FRotator Turn(0.0, Yaw + 90.0, 0.0);
	Flat->Room = FTransform(Turn, Door - FVector(0.0, 0.0, FlatDeep) - Turn.RotateVector(FlatDoorInside));
	AutoModels::Build(Flat->Sign, AutoData_FlatSign::Model);
	if (bPainted)
	{
		// To the other side: there are bells
		Flat->Sign->SetRelativeLocation(FVector(0.0, 256.0, 0.0));
	}
	else
	{
		AutoModels::Build(Flat->DoorMesh, AutoData_FlatDoor::Model);
		AutoModels::Build(Flat->BayMesh, AutoData_FlatBay::Model);
		Flat->BayMesh->SetWorldLocationAndRotation(Bay, FRotator(0.0, BayYaw, 0.0));
	}

	const TWeakObjectPtr<AFlat> Self(Flat);
	FUsePlace Entrance;
	Entrance.Owner = Flat;
	Entrance.GetHint = [Self](const AHasanCharacter& Hasan) { return Self.IsValid() ? Self->GetHint(Hasan) : FString(); };
	Entrance.Use = [Self](AHasanCharacter& Hasan) { return Self.IsValid() && Self->Use(Hasan); };
	UsePlaces::Add(Entrance);

	const FString Key = TEXT("Flat.") + NewName;
	AutoSaves::AddPart(Key,
		[Self, Key](UAutoSaveGame& Game)
		{
			if (Self.IsValid())
			{
				Game.Numbers.Add(Key, Self->bOwned ? 1.0 : 0.0);
				const AHasanCar* Car = Self->bOwned ? Self->Kept.Get() : nullptr;
				Game.Numbers.Add(Key + TEXT(".Car"), Car ? 1.0 : 0.0);
				if (Car)
				{
					Game.Numbers.Add(Key + TEXT(".Red"), Car->GetBodyColor().R);
					Game.Numbers.Add(Key + TEXT(".Green"), Car->GetBodyColor().G);
					Game.Numbers.Add(Key + TEXT(".Blue"), Car->GetBodyColor().B);
				}
			}
		},
		[Self, Key](const UAutoSaveGame& Game)
		{
			if (!Self.IsValid())
			{
				return;
			}
			Self->SetOwned(Game.Numbers.FindRef(Key) > 0.5);
			if (Game.Numbers.FindRef(Key + TEXT(".Car")) > 0.5)
			{
				Self->KeepCar(FLinearColor(static_cast<float>(Game.Numbers.FindRef(Key + TEXT(".Red"))), static_cast<float>(Game.Numbers.FindRef(Key + TEXT(".Green"))),
					static_cast<float>(Game.Numbers.FindRef(Key + TEXT(".Blue")))));
			}
		});
	return Flat;
}

const AFlat* AFlat::FindAround(const UWorld* World, const FVector& Place)
{
	for (TActorIterator<AFlat> It(World); It; ++It)
	{
		const FVector Local = It->ToRoom(Place);
		if (Local.X > FlatX0 - 60.0 && Local.X < FlatX1 + 60.0 && Local.Y > FlatY0 - 60.0 && Local.Y < FlatY1 + 60.0 && Local.Z > -60.0 && Local.Z < FlatHigh + 60.0)
		{
			return *It;
		}
	}
	return nullptr;
}

void AFlat::SetOwned(bool bNewOwned)
{
	bOwned = bNewOwned;
	Sign->SetVisibility(!bOwned);
}

FVector AFlat::GetDoorstep() const
{
	return GetActorTransform().TransformPosition(FVector(85.0, 0.0, 0.0));
}

// ---------------------------------------------------------------------------------------------
// In and out
// ---------------------------------------------------------------------------------------------

AFlat::EAct AFlat::FindAct(const AHasanCharacter& Hasan) const
{
	if (bListOpen || !Missions.IsValid() || Missions->GetPhase() != EMissionPhase::Free || Missions->IsInScene() || Hasan.IsFrozen() || Hasan.GetDownTime() >= 0.f)
	{
		return EAct::None;
	}
	const FVector Outside = GetActorTransform().InverseTransformPosition(Hasan.GetActorLocation());
	if (Outside.X > 0.0 && Outside.X < 150.0 && FMath::Abs(Outside.Y) < 100.0 && Outside.Z > 0.0 && Outside.Z < 200.0)
	{
		return bOwned ? EAct::GoIn : EAct::LookAtIt;
	}
	const FVector Inside = ToRoom(Hasan.GetActorLocation());
	const bool bAtDoor = FVector::Dist2D(Inside, FlatDoorInside + FVector(0.0, 50.0, 0.0)) < 75.0 && Inside.Z > 0.0 && Inside.Z < 200.0;
	return bAtDoor ? EAct::GoOut : EAct::None;
}

FString AFlat::GetHint(const AHasanCharacter& Hasan) const
{
	const EAct Act = FindAct(Hasan);
	switch (Act)
	{
	case EAct::LookAtIt:
		return FString::Printf(TEXT("E / D-pad right: a flat with a parking space, %s"), *UHasanWalletComponent::ToText(Francs));
	case EAct::GoOut:
		return FString(TEXT("E / D-pad right: go out"));
	case EAct::GoIn:
	{
		const APolice* Police = APolice::Find(GetWorld());
		return Police && Police->GetStars() > 0 ? FString(TEXT("Not now: first get rid of the police"))
			: Hasan.Haul->IsCarrying() ? FString(TEXT("Not with his hands full")) : FString(TEXT("E / D-pad right: go home"));
	}
	default:
		return FString();
	}
}

bool AFlat::Use(AHasanCharacter& Hasan)
{
	const EAct Act = FindAct(Hasan);
	if (Act == EAct::None)
	{
		return false;
	}
	if (Act == EAct::LookAtIt)
	{
		OpenList(Hasan);
		return true;
	}
	const APolice* Police = APolice::Find(GetWorld());
	if (Act == EAct::GoIn && ((Police && Police->GetStars() > 0) || Hasan.Haul->IsCarrying()))
	{
		return false;
	}
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, Hasan.GetActorLocation(), 0.6f);
	const TWeakObjectPtr<AFlat> Self(this);
	return Missions->FadeThrough([Self, Act]()
	{
		AFlat* Flat = Self.Get();
		if (!Flat || !Flat->Missions.IsValid())
		{
			return;
		}
		if (Act == EAct::GoIn)
		{
			Flat->Furnish();
			Flat->ShowRoom(true);
			Flat->Missions->PutHasan(Flat->Room.TransformPosition(FlatDoorInside + FVector(0.0, 75.0, 0.0)), static_cast<float>(Flat->Room.Rotator().Yaw + 90.0));
		}
		else
		{
			Flat->Missions->PutHasan(Flat->GetDoorstep(), static_cast<float>(Flat->GetActorRotation().Yaw));
			Flat->ShowRoom(false);
		}
	});
}

// ---------------------------------------------------------------------------------------------
// The room
// ---------------------------------------------------------------------------------------------

void AFlat::Furnish()
{
	if (bFurnished)
	{
		return;
	}
	bFurnished = true;
	AutoModels::Build(RoomMesh, Level == 0 ? AutoData_Flat0::Model : Level == 1 ? AutoData_Flat1::Model : AutoData_Flat2::Model);
	RoomMesh->SetWorldLocationAndRotation(Room.GetLocation(), Room.Rotator());
	AutoModels::BuildBox(Sky, FVector(430.0, 1.0, 190.0), FLinearColor(0.35f, 0.55f, 0.85f));
	Sky->SetWorldLocationAndRotation(Room.TransformPosition(FVector(-560.0, 875.0, 150.0)), Room.Rotator());
	RoomLamps[0]->SetWorldLocation(Room.TransformPosition(FVector(-560.0, 520.0, 196.0)));
	RoomLamps[1]->SetWorldLocation(Room.TransformPosition(FVector(-790.0, 640.0, 215.0)));
	for (UPointLightComponent* Lamp : RoomLamps)
	{
		Lamp->SetLightColor(FlatLight[Level]);
	}
	RoomLamps[0]->SetIntensity(5200.f);
	RoomLamps[1]->SetIntensity(1600.f);
	SkyLamps[0]->SetWorldLocation(Room.TransformPosition(FVector(-740.0, 822.0, 244.0)));
	SkyLamps[1]->SetWorldLocation(Room.TransformPosition(FVector(-420.0, 822.0, 244.0)));

	// ---- Walls ----
	const auto Add = [this](double LowX, double LowY, double LowZ, double TopX, double TopY, double TopZ)
	{
		AddFlatBox(*this, Room, FVector(LowX, LowY, LowZ), FVector(TopX, TopY, TopZ));
	};
	Add(FlatX0 - 30.0, FlatY0 - 30.0, -30.0, FlatX1 + 30.0, FlatY1 + 30.0, 0.0);
	Add(FlatX0 - 30.0, FlatY0 - 30.0, FlatHigh, FlatX1 + 30.0, FlatY1 + 30.0, FlatHigh + 30.0);
	Add(FlatX0 - 30.0, FlatY0 - 30.0, 0.0, FlatX0, FlatY1 + 30.0, FlatHigh);
	Add(FlatX1, FlatY0 - 30.0, 0.0, FlatX1 + 30.0, FlatY1 + 30.0, FlatHigh);
	Add(FlatX0, FlatY0 - 30.0, 0.0, FlatX1, FlatY0, FlatHigh);
	Add(FlatX0, FlatY1, 0.0, FlatX1, FlatY1 + 30.0, FlatHigh);
	// ---- Sofa, table, kitchen, the wall of the shower, basin, wardrobe, television ----
	Add(-765.0, 694.0, 0.0, -535.0, FlatY1, 95.0);
	Add(-705.0, 556.0, 0.0, -605.0, 614.0, 40.0);
	Add(FlatX0, 611.0, 0.0, -838.0, FlatY1, 124.0);
	Add(FlatX0, 601.0, 0.0, -800.0, 611.0, FlatHigh);
	Add(FlatX0, 404.0, 0.0, -853.0, 456.0, 90.0);
	Add(FlatX1 - (Level == 0 ? 48.0 : 60.0), 515.0, 0.0, FlatX1, 645.0, 216.0);
	const double Tv = Level == 0 ? 30.0 : Level == 1 ? 81.0 : 120.0;
	Add(-650.0 - Tv, FlatY0, 0.0, -650.0 + Tv, FlatY0 + (Level == 0 ? 51.0 : 40.0), Level == 0 ? 79.0 : 37.0);
	// ---- What only this one has ----
	if (Level == 0)
	{
		Add(-476.0, FlatY1 - 20.0, 0.0, -386.0, FlatY1, 78.0);
		Add(-332.0, 744.0, 0.0, -266.0, FlatY1, 72.0);
	}
	else if (Level == 1)
	{
		Add(-488.0, FlatY1 - 30.0, 0.0, -372.0, FlatY1, 190.0);
		Add(-320.0, 745.0, 0.0, -280.0, 785.0, 110.0);
	}
	else
	{
		Add(-310.0, 740.0, 0.0, -260.0, 790.0, 130.0);
		Add(-512.0, 733.0, 0.0, -488.0, 757.0, 150.0);
	}

	Home = AHasanHome::Put(GetWorld(), Room, Level);
	if (Home.IsValid())
	{
		const TWeakObjectPtr<AFlat> Self(this);
		Home->OnMorning = [Self]()
		{
			if (Self.IsValid())
			{
				Self->Morning();
			}
		};
	}
}

void AFlat::ShowRoom(bool bShow)
{
	bShown = bShow;
	RoomMesh->SetVisibility(bShow);
	Sky->SetVisibility(bShow);
	for (UPointLightComponent* Lamp : RoomLamps)
	{
		Lamp->SetVisibility(bShow);
	}
	for (UPointLightComponent* Lamp : SkyLamps)
	{
		Lamp->SetVisibility(bShow);
	}
	SkyPause = 0.f;
	if (bShow)
	{
		UpdateSky();
	}
}

void AFlat::UpdateSky()
{
	// Night, and red in between
	const float Sun = static_cast<float>(FMath::Sin((GameClock::GetHour(GetWorld()) - 6.0) / 12.0 * UE_DOUBLE_PI));
	const float Day = FMath::SmoothStep(-0.05f, 0.35f, Sun);
	const float Red = FMath::Max(0.f, 1.f - FMath::Abs(Sun - 0.05f) / 0.22f);
	const FLinearColor Night(0.06f, 0.08f, 0.2f);
	const FLinearColor Noon(0.36f, 0.58f, 0.92f);
	const FLinearColor Dusk(1.f, 0.48f, 0.22f);
	const FLinearColor Now = FMath::Lerp(FMath::Lerp(Night, Noon, Day), Dusk, 0.75f * Red);
	AutoModels::Paint(Sky, 0, Now);
	for (UPointLightComponent* Lamp : SkyLamps)
	{
		Lamp->SetLightColor(FMath::Lerp(FLinearColor(0.75f, 0.82f, 1.f), FLinearColor(1.f, 0.8f, 0.62f), Red));
		Lamp->SetIntensity(FMath::Lerp(500.f, 9000.f, FMath::Max(Day, 0.6f * Red)));
	}
}

void AFlat::Morning()
{
	if (Level < NumFlatLevels - 1)
	{
		return;
	}
	bool bAny = false;
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		if (IsInBay(**It) && !It->IsWrecked())
		{
			It->Repair();
			bAny = true;
		}
	}
	AHasanCharacter* Hasan = Missions.IsValid() ? Missions->GetHasan() : nullptr;
	if (bAny && Hasan)
	{
		Hasan->Weapons->Say(TEXT("The caretaker has repaired his car"));
	}
}

// ---------------------------------------------------------------------------------------------
// The parking space
// ---------------------------------------------------------------------------------------------

bool AFlat::IsInBay(const AHasanCar& Car) const
{
	const FVector Local = BayPlace.InverseTransformPosition(Car.GetActorLocation());
	return FMath::Abs(Local.X) < 150.0 && FMath::Abs(Local.Y) < 110.0 && FMath::Abs(Local.Z) < 200.0;
}

void AFlat::UpdateBay()
{
	AHasanCar* Found = nullptr;
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		// His own car is saved anyway, wherever it stands
		if (!It->IsOwnedByHasan() && !It->IsWrecked() && It->HasKey() && !It->IsDriven() && IsInBay(**It))
		{
			Found = *It;
			break;
		}
	}
	Kept = Found;
}

void AFlat::KeepCar(const FLinearColor& Color)
{
	AHasanCar* Car = Kept.Get();
	if (!Car || !IsInBay(*Car))
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FTransform Place(BayPlace.GetRotation(), BayPlace.GetLocation() + FVector(0.0, 0.0, 2.0 - HasanCarShape::GroundHeight));
		Car = GetWorld()->SpawnActor<AHasanCar>(AHasanCar::StaticClass(), Place.GetLocation(), Place.Rotator(), Params);
		if (!Car)
		{
			return;
		}
		Car->Park(Place);
	}
	Car->SetBodyColor(Color);
	Car->GiveKey();
	Kept = Car;
}

// ---------------------------------------------------------------------------------------------
// Buying it
// ---------------------------------------------------------------------------------------------

void AFlat::OpenList(AHasanCharacter& Hasan)
{
	bListOpen = true;
	ListTime = 0.f;
	Hasan.Freeze(true);
	const int32 Money = Hasan.Wallet->GetCash() + Hasan.Wallet->GetAccount();
	Menu.Title = Name;
	Menu.Purse = UHasanWalletComponent::ToText(Money);
	Menu.Row = 0;
	Menu.Rows.Reset();
	FListRow Buy;
	Buy.Name = TEXT("Buy the flat");
	Buy.State = UHasanWalletComponent::ToText(Francs);
	Buy.Look = Francs > Money ? EListLook::Red : EListLook::Normal;
	Menu.Rows.Add(Buy);
	Menu.Text = FlatTexts[Level];
	Menu.Said.Reset();
	Menu.Keys = TEXT("Enter / A: sign      Backspace / B: think about it");
	FListMenu::Show(this, &Menu);
}

void AFlat::UpdateList(AHasanCharacter& Hasan)
{
	const EListKey Key = ListTime > 0.15f ? FListMenu::ReadKeyOrLeave(Hasan) : EListKey::None;
	if (Key == EListKey::Ok && !Hasan.Wallet->Pay(Francs))
	{
		Menu.Said = TEXT("Bell panel: \"The bank says hello. The bank says no.\"");
		return;
	}
	if (Key != EListKey::Ok && Key != EListKey::Back)
	{
		return;
	}
	bListOpen = false;
	FListMenu::Show(this, nullptr);
	Hasan.Freeze(false);
	if (Key == EListKey::Ok)
	{
		SetOwned(true);
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, Hasan.GetActorLocation(), 0.7f);
		Hasan.Weapons->Say(TEXT("The keys are his. Three for the door, one for the laundry room, one that nobody knows"));
		UE_LOG(LogTemp, Log, TEXT("Bought: %s for %d francs"), *Name, Francs);
	}
}

void AFlat::Tick(float DeltaSeconds)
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
	if (bListOpen)
	{
		ListTime += DeltaSeconds;
		UpdateList(*Hasan);
	}
	if (bShown)
	{
		SkyPause -= DeltaSeconds;
		if (SkyPause <= 0.f)
		{
			SkyPause = 1.f;
			UpdateSky();
			// Knocked out, arrested, or whatever else has brought him somewhere else
			if (FindAround(GetWorld(), Hasan->GetActorLocation()) != this)
			{
				ShowRoom(false);
			}
		}
	}
	BayPause -= DeltaSeconds;
	if (bOwned && BayPause <= 0.f)
	{
		BayPause = 1.f;
		UpdateBay();
	}
}
