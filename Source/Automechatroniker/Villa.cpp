// Grand Theft Automechatroniker

#include "Villa.h"
#include "AutoModel.h"
#include "Citizen.h"
#include "GameClock.h"
#include "GunSounds.h"
#include "HasanBodyComponent.h"
#include "HasanCharacter.h"
#include "HasanWeapons.h"
#include "Haul.h"
#include "LockPicking.h"
#include "Loot.h"
#include "Mission.h"
#include "MissionCast.h"
#include "PersonActing.h"
#include "PersonModels.h"
#include "Police.h"
#include "StreetPeople.h"
#include "UsePlace.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/SqueakyDuck.inl"
#include "ModelData/Villa.inl"
#include "ModelData/VillaBlanket.inl"
#include "ModelData/VillaDoor.inl"

// The numbers are the same as in Tools/Blender/villa.py, only with Y to the right
namespace
{
	struct FVillaDoor
	{
		FVector Hinge;
		float Yaw;
		/** The lock, X points out */
		FVector Lock;
		/** Where he stands to pick it */
		FVector Stand;
		/** 0 = safe, 1 = a joke */
		float Ease;
	};
	const FVillaDoor VillaDoors[] = {
		{ FVector(504.0, 44.0, 2.0), 0.f, FVector(508.8, -34.0, 100.0), FVector(585.0, -34.0, 0.0), 0.3f },
		{ FVector(-504.0, -149.0, 2.0), 180.f, FVector(-508.8, -71.0, 100.0), FVector(-585.0, -71.0, 0.0), 0.75f }
	};

	struct FVillaLoot
	{
		ELoot Kind;
		FVector Place;
		float Yaw;
	};
	const FVillaLoot VillaLoot[] = {
		{ ELoot::Tv, FVector(-200.0, -622.0, 87.0), 90.f },
		{ ELoot::Coffee, FVector(466.0, -300.0, 111.0), 180.f },
		{ ELoot::Painting, FVector(76.0, 400.0, 150.0), 0.f },
		{ ELoot::Jewels, FVector(-476.0, 215.0, 93.5), 0.f },
		{ ELoot::Laptop, FVector(458.0, 370.0, 77.0), 0.f },
		{ ELoot::Tin, FVector(466.0, -440.0, 99.0), 0.f }
	};

	/** Living room, corridor, kitchen, bedroom, study */
	const FVector VillaLamps[] = { FVector(-200.0, -400.0, 180.0), FVector(230.0, 0.0, 200.0), FVector(250.0, -480.0, 170.0), FVector(-230.0, 340.0, 210.0), FVector(250.0, 370.0, 195.0) };

	/** Where the neighbours' children leave them */
	const FVector VillaDuckSpots[] = { FVector(-120.0, -60.0, 2.0), FVector(125.0, -15.0, 2.0), FVector(-215.0, 40.0, 2.0), FVector(290.0, 10.0, 2.0), FVector(-330.0, -90.0, 2.0), FVector(-190.0, 260.0, 2.0), FVector(170.0, -390.0, 2.0) };

	/** The bed: where the feet of a standing one would be, for him and for her */
	constexpr double VillaBedHigh = 57.0;
	const FVector VillaBed(-230.0, 545.0, 0.0);
	const FVector VillaBedroom(-215.0, 200.0, 0.0);
	const FVector VillaBedroomDoor(-215.0, 60.0, 0.0);

	constexpr double VillaHalfX = 500.0;
	constexpr double VillaHalfY = 650.0;
	constexpr double VillaHigh = 255.0;
	constexpr double VillaPeopleCome = 5000.0;
	constexpr double VillaPeopleGo = 7000.0;

	/** They go to bed and get up (hours) */
	constexpr double VillaBedTime = 22.0;
	constexpr double VillaMorning = 6.0;

	/** The meter falls so fast (1/s) */
	constexpr float NoiseFades = 0.055f;
	/** Nobody sleeps through that */
	constexpr float NoiseWakes = 0.98f;
	/** Seconds until they sleep again without a light */
	constexpr float VillaRest = 1500.f;

	const TCHAR* const VillaSleepWords[] = { TEXT("Herr Zürcher is snoring"), TEXT("Herr Zürcher has stopped snoring"), TEXT("Herr Zürcher feels for the light switch") };
	const TCHAR* const VillaEmptyWords[] = { TEXT("The neighbour watches television"), TEXT("The neighbour turns the volume down"), TEXT("The neighbour looks for the phone") };
	const TCHAR* const VillaSnoreLines[] = { TEXT("Chrrrrr..."), TEXT("Chrrr... püüü..."), TEXT("Chrrr... nei, Muetti... chrrr...") };
	const TCHAR* const VillaStirLines[] = { TEXT("Hm? ... Schatz? Isch öpper da?"), TEXT("Beat... Beat! Ha öppis ghört!"), TEXT("Mm... isch sicher nur d'Chatz...") };
	const TCHAR* const VillaWakeLines[] = { TEXT("WER ISCH DA?! Ich ha es Gwehr!"), TEXT("ISCH DA ÖPPER?! I ha d'RS gmacht!"), TEXT("Ruth! Lüüt de Polizei a!") };

	/** Kinds of people who share a house: him, her */
	constexpr int32 VillaCouples[][2] = { { PersonModels::Manager, PersonModels::Office }, { PersonModels::Senior, PersonModels::Grandma }, { PersonModels::Heavy, PersonModels::Office } };

	UBoxComponent* AddVillaBox(AActor& Owner, const FVector& Middle, const FVector& Half)
	{
		UBoxComponent* Wall = NewObject<UBoxComponent>(&Owner);
		Wall->SetupAttachment(Owner.GetRootComponent());
		Wall->SetRelativeLocation(Middle);
		Wall->InitBoxExtent(Half);
		Wall->SetCollisionProfileName(TEXT("BlockAll"));
		Wall->SetGenerateOverlapEvents(false);
		Wall->RegisterComponent();
		return Wall;
	}
}

AVilla::AVilla()
{
	PrimaryActorTick.bCanEverTick = true;
	const auto AddMesh = [this](const TCHAR* Name)
	{
		UProceduralMeshComponent* Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(Name);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (RootComponent)
		{
			Mesh->SetupAttachment(RootComponent);
		}
		else
		{
			RootComponent = Mesh;
		}
		return Mesh;
	};
	House = AddMesh(TEXT("House"));
	for (int32 Index = 0; Index < NumDoors; ++Index)
	{
		UProceduralMeshComponent* Door = AddMesh(*FString::Printf(TEXT("Door%d"), Index));
		Door->SetRelativeLocation(VillaDoors[Index].Hinge);
		Door->SetRelativeRotation(FRotator(0.0, VillaDoors[Index].Yaw, 0.0));
		Doors.Add(Door);
	}
	for (int32 Index = 0; Index < NumDucks; ++Index)
	{
		Ducks.Add(AddMesh(*FString::Printf(TEXT("Duck%d"), Index)));
	}
	Blanket = AddMesh(TEXT("Blanket"));
	Blanket->SetRelativeLocation(FVector(VillaBed.X, VillaBed.Y, 0.0));

	static_assert(UE_ARRAY_COUNT(VillaLamps) == NumRooms);
	const auto AddLamp = [this](const TCHAR* Name, const FVector& Place, float Reach)
	{
		UPointLightComponent* Lamp = CreateDefaultSubobject<UPointLightComponent>(Name);
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetRelativeLocation(Place);
		Lamp->SetLightColor(FLinearColor(1.f, 0.86f, 0.66f));
		Lamp->SetAttenuationRadius(Reach);
		Lamp->SetIntensity(0.f);
		Lamp->SetCastShadows(false);
		return Lamp;
	};
	for (int32 Index = 0; Index < NumRooms; ++Index)
	{
		Lamps.Add(AddLamp(*FString::Printf(TEXT("Lamp%d"), Index), VillaLamps[Index], 620.f));
	}
	PorchLamp = AddLamp(TEXT("PorchLamp"), FVector(545.0, -90.0, 178.0), 600.f);
}

AVilla* AVilla::Put(UWorld* World, const FVector& Ground, float Yaw)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<AVilla>(AVilla::StaticClass(), Ground, FRotator(0.0, Yaw, 0.0), Params);
}

void AVilla::BeginPlay()
{
	Super::BeginPlay();
	AutoModels::Build(House, AutoData_Villa::Model);
	AutoModels::Build(Blanket, AutoData_VillaBlanket::Model);
	for (UProceduralMeshComponent* Door : Doors)
	{
		AutoModels::Build(Door, AutoData_VillaDoor::Model);
	}
	for (UProceduralMeshComponent* Duck : Ducks)
	{
		AutoModels::Build(Duck, AutoData_SqueakyDuck::Model);
	}
	const auto AddAll = [this](TArrayView<const FAutoBox> Boxes)
	{
		for (const FAutoBox& Box : Boxes)
		{
			AddVillaBox(*this, FVector(Box.Center[0], Box.Center[1], Box.Center[2]), 0.5 * FVector(Box.Size[0], Box.Size[1], Box.Size[2]));
		}
	};
	AddAll(AutoData_Villa::Walls);
	AddAll(AutoData_Villa::Furniture);
	for (const FVillaDoor& Door : VillaDoors)
	{
		const double Side = Door.Yaw == 0.f ? -1.0 : 1.0;
		DoorWalls.Add(AddVillaBox(*this, Door.Hinge + FVector(0.0, Side * 44.0, 102.0), FVector(4.0, 45.0, 103.0)));
	}

	const TWeakObjectPtr<AVilla> Self(this);
	FUsePlace Lock;
	Lock.Owner = this;
	Lock.GetHint = [Self](const AHasanCharacter& Hasan) { return Self.IsValid() ? Self->FindHint(Hasan) : FString(); };
	Lock.Use = [Self](AHasanCharacter& Hasan) { return Self.IsValid() && Self->Use(Hasan); };
	UsePlaces::Add(Lock);
	Settle();
}

void AVilla::Settle()
{
	RemovePeople();
	for (const TWeakObjectPtr<ALoot>& Each : Loot)
	{
		if (Each.IsValid())
		{
			Each->Destroy();
		}
	}
	Loot.Reset();
	for (const FVillaLoot& Each : VillaLoot)
	{
		const FLootInfo& Info = ALoot::GetInfo(Each.Kind);
		Loot.Add(ALoot::Put(GetWorld(), Each.Kind, ToWorld(Each.Place), static_cast<float>(GetActorRotation().Yaw) + Each.Yaw, 10 * FMath::RandRange(Info.Lowest / 10, Info.Highest / 10)));
	}
	NumLoot = Loot.Num();

	const int32 First = FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(VillaDuckSpots)) - 1);
	for (int32 Index = 0; Index < NumDucks; ++Index)
	{
		const int32 Spot = (First + Index * FMath::RandRange(1, 3)) % static_cast<int32>(UE_ARRAY_COUNT(VillaDuckSpots));
		Ducks[Index]->SetRelativeLocation(VillaDuckSpots[Spot]);
		Ducks[Index]->SetRelativeRotation(FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0));
		DuckPause[Index] = 0.f;
	}
	const int32 Couple = FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(VillaCouples)) - 1);
	Kinds[0] = VillaCouples[Couple][0];
	Kinds[1] = VillaCouples[Couple][1];
	GunSlot = FMath::FRand() < 0.45f ? 4 : 0;
	bForgotten = FMath::FRand() < 0.25f;
	for (bool& bEach : bOpen)
	{
		bEach = false;
	}
	Night = ENight::Quiet;
	Noise = 0.f;
	bStirred = false;
	CallTime = -1.f;
	AwakeTime = 0.f;
	RestTime = 0.f;
	Blanket->SetVisibility(false);
}

void AVilla::RemovePeople()
{
	for (int32 Index = 0; Index < 2; ++Index)
	{
		if (Sleepers[Index].IsValid())
		{
			Sleepers[Index]->Destroy();
		}
		if (Residents[Index].IsValid())
		{
			Residents[Index]->Destroy();
		}
		Sleepers[Index] = nullptr;
		Residents[Index] = nullptr;
	}
	Blanket->SetVisibility(false);
}

// ---------------------------------------------------------------------------------------------
// From outside
// ---------------------------------------------------------------------------------------------

bool AVilla::TakeTip(const AMissions& Story)
{
	const AHasanCharacter* Hasan = Story.GetHasan();
	AVilla* Best = nullptr;
	double BestFar = 0.0;
	for (TActorIterator<AVilla> It(Story.GetWorld()); It && Hasan; ++It)
	{
		if (It->bEmpty)
		{
			return true;
		}
		const double Far = (It->GetActorLocation() - Hasan->GetActorLocation()).Size2D();
		// Not the one that he is standing in
		if (It->Night == ENight::Quiet && Far > 1500.0 && (!Best || Far < BestFar))
		{
			Best = *It;
			BestFar = Far;
		}
	}
	if (!Best)
	{
		return false;
	}
	Best->bEmpty = true;
	Best->RemovePeople();
	return true;
}

void AVilla::HearBang(const UWorld* World, const FVector& Place)
{
	for (TActorIterator<AVilla> It(World); It; ++It)
	{
		if (It->Night == ENight::Quiet && (It->GetActorLocation() - Place).Size() < 3500.0)
		{
			It->MakeNoise(1.f);
		}
	}
}

bool AVilla::IsTimeForIt() const
{
	const double Hour = GameClock::GetHour(GetWorld());
	return bEmpty || Hour >= VillaBedTime || Hour < VillaMorning;
}

bool AVilla::IsWorthIt() const
{
	return Night == ENight::Quiet && IsTimeForIt() && CountTaken() < NumLoot;
}

int32 AVilla::CountTaken() const
{
	int32 Taken = 0;
	for (int32 Index = 0; Index < Loot.Num(); ++Index)
	{
		Taken += Loot[Index].IsValid() ? 0 : 1;
	}
	return Taken;
}

bool AVilla::IsInside(const FVector& Local) const
{
	return FMath::Abs(Local.X) < VillaHalfX && FMath::Abs(Local.Y) < VillaHalfY && Local.Z > 0.0 && Local.Z < VillaHigh;
}

// ---------------------------------------------------------------------------------------------
// The doors
// ---------------------------------------------------------------------------------------------

int32 AVilla::FindDoor(const AHasanCharacter& Hasan) const
{
	const FVector Local = ToLocal(Hasan.GetActorLocation());
	for (int32 Index = 0; Index < NumDoors; ++Index)
	{
		const FVillaDoor& Door = VillaDoors[Index];
		const FVector Way = Local - Door.Lock;
		if (!bOpen[Index] && FMath::Abs(Way.Y) < 95.0 && FMath::Abs(Way.X) < 130.0 && FMath::Abs(Way.Z) < 120.0)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

FString AVilla::FindHint(const AHasanCharacter& Hasan) const
{
	const int32 Index = Work.IsValid() || Hasan.IsFrozen() || Hasan.GetDownTime() >= 0.f ? INDEX_NONE : FindDoor(Hasan);
	if (Index == INDEX_NONE)
	{
		return FString();
	}
	if (IsInside(ToLocal(Hasan.GetActorLocation())))
	{
		return TEXT("E / D-pad right: open the door");
	}
	if (Night == ENight::Over)
	{
		return TEXT("They sleep with the light on now. Give them some time");
	}
	if (Night == ENight::Awake)
	{
		return FString();
	}
	if (!IsTimeForIt())
	{
		return TEXT("Somebody is at home, and awake. Come back after 22:00");
	}
	return Hasan.Haul->IsCarrying() ? FString(TEXT("Not with his hands full")) : FString(TEXT("E / D-pad right: pick the lock"));
}

bool AVilla::Use(AHasanCharacter& Hasan)
{
	const int32 Index = Work.IsValid() || Hasan.IsFrozen() || Hasan.GetDownTime() >= 0.f ? INDEX_NONE : FindDoor(Hasan);
	if (Index == INDEX_NONE)
	{
		return false;
	}
	if (IsInside(ToLocal(Hasan.GetActorLocation())))
	{
		OpenDoor(Index);
		return true;
	}
	const APolice* Police = APolice::Find(GetWorld());
	if (Night != ENight::Quiet || !IsTimeForIt() || Hasan.Haul->IsCarrying() || !Missions.IsValid())
	{
		return false;
	}
	if (Police && Police->IsSeen())
	{
		Hasan.Weapons->Say(TEXT("Not while the police are watching"));
		return true;
	}
	if (Index == 1 && bForgotten)
	{
		Hasan.Weapons->Say(TEXT("They have forgotten to lock this one"));
		OpenDoor(Index);
		return true;
	}
	const FVillaDoor& Door = VillaDoors[Index];
	const float HouseYaw = static_cast<float>(GetActorRotation().Yaw);
	Missions->PutHasan(Missions->FindGround(ToWorld(Door.Stand + FVector(0.0, 0.0, 60.0))), HouseYaw + Door.Yaw + 180.f);
	const TWeakObjectPtr<AVilla> Self(this);
	Work = ALockPicking::Begin(Hasan, FTransform(FRotator(0.0, HouseYaw + Door.Yaw, 0.0), ToWorld(Door.Lock)), Door.Ease, Index == 0 ? TEXT("Fam. Zürcher, front door") : TEXT("Fam. Zürcher, terrace"),
		[Self](float Loud)
		{
			if (Self.IsValid())
			{
				Self->MakeNoise(0.17f * Loud);
			}
		},
		[Self, Index](bool bIsOpen)
		{
			if (Self.IsValid() && bIsOpen)
			{
				Self->OpenDoor(Index);
			}
		});
	return true;
}

void AVilla::OpenDoor(int32 Index)
{
	bOpen[Index] = true;
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, ToWorld(VillaDoors[Index].Lock), 0.3f);
}

void AVilla::UpdateDoors(float DeltaSeconds)
{
	for (int32 Index = 0; Index < NumDoors; ++Index)
	{
		const float Wanted = bOpen[Index] ? 1.f : 0.f;
		if (DoorSwing[Index] == Wanted)
		{
			continue;
		}
		DoorSwing[Index] = FMath::FInterpConstantTo(DoorSwing[Index], Wanted, DeltaSeconds, 1.3f);
		Doors[Index]->SetRelativeRotation(FRotator(0.0, VillaDoors[Index].Yaw - 96.f * FMath::SmoothStep(0.f, 1.f, DoorSwing[Index]), 0.0));
		DoorWalls[Index]->SetCollisionEnabled(DoorSwing[Index] > 0.4f ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	}
}

// ---------------------------------------------------------------------------------------------
// The night
// ---------------------------------------------------------------------------------------------

void AVilla::Tick(float DeltaSeconds)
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
	const bool bDark = GameClock::IsNight(GetWorld());
	PorchLamp->SetIntensity(bDark && !bEmpty ? 2500.f : 0.f);
	UpdateDoors(DeltaSeconds);

	const double Far = (Hasan->GetActorLocation() - GetActorLocation()).Size2D();
	if (Far > VillaPeopleGo)
	{
		RemovePeople();
		// What he has taken is gone for a while. With a visit it takes longer than without
		if (Night == ENight::Quiet && CountTaken() > 0)
		{
			Night = ENight::Over;
			bEmpty = false;
			Missions->Decide(TEXT("EmptyHouse"), 0);
		}
		if (Night == ENight::Awake)
		{
			Night = ENight::Over;
		}
	}
	if (!bEmpty && Missions->GetDecision(TEXT("EmptyHouse")) == 1)
	{
		TakeTip(*Missions); // he has heard it in an earlier game
	}
	if (Night == ENight::Over)
	{
		RestTime += DeltaSeconds;
		if (RestTime > VillaRest && Far > VillaPeopleGo)
		{
			Settle();
		}
	}
	for (int32 Index = 0; Index < NumRooms; ++Index)
	{
		// A little comes in from the street, also at night
		const bool bOn = Night == ENight::Awake || (Night == ENight::Over && bDark && Index == 3);
		Lamps[Index]->SetIntensity(bOn ? 5200.f : bDark ? 130.f : 700.f);
		Lamps[Index]->SetLightColor(bOn ? FLinearColor(1.f, 0.86f, 0.66f) : FLinearColor(0.6f, 0.75f, 1.f));
	}
	if (Far > VillaPeopleGo)
	{
		return;
	}
	UpdateSleepers(*Hasan, DeltaSeconds);
	UpdateNoise(*Hasan, DeltaSeconds);
	UpdateAwake(*Hasan, DeltaSeconds);
}

void AVilla::UpdateSleepers(const AHasanCharacter& Hasan, float DeltaSeconds)
{
	if (Night != ENight::Quiet)
	{
		return;
	}
	const bool bInBed = !bEmpty && IsTimeForIt();
	const bool bHere = Sleepers[0].IsValid() || Sleepers[1].IsValid();
	if (!bInBed)
	{
		if (bHere && IsInside(ToLocal(Hasan.GetActorLocation())))
		{
			WakeUp(Hasan); // six o'clock, and he is still in their house
		}
		else if (bHere)
		{
			RemovePeople();
		}
		return;
	}
	if (!bHere && (Hasan.GetActorLocation() - GetActorLocation()).Size2D() < VillaPeopleCome)
	{
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const FVector Place = VillaBed + FVector(Index == 0 ? 46.0 : -46.0, 0.0, VillaBedHigh);
			const float Yaw = static_cast<float>(GetActorRotation().Yaw) - 90.f;
			Sleepers[Index] = AMate::Make(GetWorld(), Kinds[Index], ToWorld(Place), Yaw, 0);
			if (AMate* Mate = Sleepers[Index].Get())
			{
				Mate->SitAt(ToWorld(Place), Yaw);
				Mate->Play(EPersonAct::Sleep);
			}
		}
		Blanket->SetVisibility(true);
	}
	AMate* Mate = Sleepers[0].Get();
	if (!Mate)
	{
		return;
	}
	for (const TWeakObjectPtr<AMate>& Each : Sleepers)
	{
		if (Each.IsValid() && (!Each->IsUpright() || Each->GetHealth() < 100.f))
		{
			WakeUp(Hasan);
			return;
		}
	}
	// ---- As long as he snores everything is fine ----
	SnorePause -= DeltaSeconds;
	if (Noise < 0.55f)
	{
		bStirred = false;
		if (SnorePause <= 0.f)
		{
			SnorePause = FMath::FRandRange(3.6f, 4.6f);
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Snore, Mate->GetActorLocation(), 0.55f);
			if (++SaidLine % 3 == 0)
			{
				Mate->Say(VillaSnoreLines[SaidLine / 3 % UE_ARRAY_COUNT(VillaSnoreLines)], 2.f);
			}
		}
	}
	else if (!bStirred)
	{
		bStirred = true;
		SnorePause = 5.f;
		Mate->Say(VillaStirLines[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(VillaStirLines)) - 1)], 3.f);
	}
}

void AVilla::UpdateNoise(const AHasanCharacter& Hasan, float DeltaSeconds)
{
	const FVector Local = ToLocal(Hasan.GetActorLocation());
	const bool bInside = IsInside(Local);
	const FVector Velocity = GetActorTransform().InverseTransformVectorNoScale(Hasan.GetVelocity());
	const double Before = LastVelocity.Size2D();
	const double Speed = Velocity.Size2D();
	const bool bFalling = Hasan.GetVelocity().Z < -120.0;
	BumpPause = FMath::Max(0.f, BumpPause - DeltaSeconds);
	if (Night == ENight::Quiet)
	{
		Noise = FMath::Max(0.f, Noise - NoiseFades * DeltaSeconds);
	}
	if (bInside && Night == ENight::Quiet)
	{
		// ---- Nearer to the bed it counts more ----
		const double ToBed = (Local - VillaBed).Size2D();
		const float Near = bEmpty ? 0.6f : FMath::Lerp(1.7f, 0.7f, FMath::SmoothStep(0.f, 1.f, static_cast<float>((ToBed - 250.0) / 650.0)));
		if (Speed > 40.0)
		{
			// Barely more than what fades again if he sneaks
			const float Steps = Hasan.IsSneaking() ? 0.032f : Speed < 260.0 ? 0.13f : 0.36f;
			MakeNoise(Steps * Near * DeltaSeconds);
		}
		if (bWasFalling && !bFalling)
		{
			MakeNoise(0.16f * Near);
		}
		const bool bWide = Hasan.Haul->IsCarrying();
		const double Reach = bWide ? 52.0 : 41.0;
		if (BumpPause <= 0.f && Before > (bWide ? 90.0 : 135.0))
		{
			for (const FAutoBox& Box : AutoData_Villa::Furniture)
			{
				const FVector Middle(Box.Center[0], Box.Center[1], Box.Center[2]);
				const FVector Half = 0.5 * FVector(Box.Size[0], Box.Size[1], Box.Size[2]);
				const FVector Nearest(FMath::Clamp(Local.X, Middle.X - Half.X, Middle.X + Half.X), FMath::Clamp(Local.Y, Middle.Y - Half.Y, Middle.Y + Half.Y), Local.Z);
				const FVector Way = Nearest - Local;
				if (Way.Size2D() < Reach && FVector::DotProduct(LastVelocity.GetSafeNormal2D(), Way.GetSafeNormal2D()) > 0.62)
				{
					BumpPause = 1.1f;
					MakeNoise((Hasan.IsSneaking() ? 0.1f : Before > 260.0 ? 0.4f : 0.24f) * Near);
					UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Thud, ToWorld(Nearest), 0.45f);
					UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitWood, ToWorld(Nearest), 0.35f);
					AHasanCharacter::Rumble(GetWorld(), 0.5f, 0.12f);
					break;
				}
			}
		}
		for (int32 Index = 0; Index < NumDucks; ++Index)
		{
			const bool bOnIt = (Ducks[Index]->GetRelativeLocation() - Local).Size2D() < 24.0;
			DuckPause[Index] = bOnIt ? DuckPause[Index] : FMath::Max(0.f, DuckPause[Index] - DeltaSeconds);
			// Pressed flat as long as he stands on it
			Ducks[Index]->SetRelativeScale3D(FVector(1.0, 1.0, bOnIt ? 0.35 : 1.0));
			if (bOnIt && DuckPause[Index] <= 0.f)
			{
				DuckPause[Index] = 1.f;
				MakeNoise(0.34f);
				UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Squeak, ToWorld(Local), 0.8f);
			}
		}
	}
	bWasFalling = bFalling;
	LastVelocity = Velocity;

	// ---- The meter: as soon as it matters ----
	const bool bShow = Night == ENight::Quiet && Missions->GetPhase() == EMissionPhase::Free && (bInside || Work.IsValid() || (Noise > 0.02f && FindDoor(Hasan) != INDEX_NONE));
	if (bShow)
	{
		Missions->SetNoise(Noise, bEmpty ? VillaEmptyWords : VillaSleepWords);
	}
	else if (bShowsNoise)
	{
		Missions->SetNoise(-1.f);
	}
	bShowsNoise = bShow;
	if (Night == ENight::Quiet && Noise >= NoiseWakes && (bInside || Work.IsValid() || (Hasan.GetActorLocation() - GetActorLocation()).Size2D() < 3500.0))
	{
		WakeUp(Hasan);
	}
}

void AVilla::WakeUp(const AHasanCharacter& Hasan)
{
	if (bEmpty)
	{
		// Nobody comes. But somebody phones
		if (CallTime < 0.f)
		{
			CallTime = 18.f;
			Hasan.Weapons->Say(TEXT("A light goes on next door. Better be quick"));
		}
		return;
	}
	const bool bPeople = Sleepers[0].IsValid() || Sleepers[1].IsValid();
	if (!bPeople)
	{
		return;
	}
	Night = ENight::Awake;
	AwakeTime = 0.f;
	WayPause = 0.f;
	Blanket->SetVisibility(false);
	const float Yaw = static_cast<float>(GetActorRotation().Yaw) - 90.f;
	const auto IsWell = [](const TWeakObjectPtr<AMate>& Each) { return Each.IsValid() && Each->IsUpright(); };
	if (IsWell(Sleepers[0]))
	{
		// The rifle hangs in the wardrobe, beside the uniform
		Sleepers[0]->PutAt(ToWorld(VillaBed + FVector(140.0, -120.0, 0.0)), Yaw);
		Sleepers[0]->Say(VillaWakeLines[GunSlot > 0 ? 0 : FMath::RandRange(1, static_cast<int32>(UE_ARRAY_COUNT(VillaWakeLines)) - 1)], 3.5f);
	}
	if (IsWell(Sleepers[1]))
	{
		// She has the phone, and the number of the police in it
		const FVector Beside = ToWorld(VillaBed + FVector(-150.0, -90.0, 0.0));
		Sleepers[1]->Destroy();
		Sleepers[1] = nullptr;
		if (AStreetPeople* Street = AStreetPeople::Get(GetWorld()))
		{
			Residents[1] = Street->Make(Beside, Yaw, Kinds[1], 0, static_cast<int32>(ETemper::Scared), 0);
			CallTime = Residents[1].IsValid() && Residents[1]->StartCall(Hasan.GetActorLocation()) ? 11.f : -1.f;
		}
	}
}

FVector AVilla::FindNext(const FVector& FromSpot, const FVector& ToSpot) const
{
	/** Living room and corridor are one: everything else has a door to them */
	enum ERoom { Middle, Kitchen, Bedroom, Study, Outside };
	const auto FindRoom = [this](const FVector& Spot)
	{
		return !IsInside(Spot) ? Outside : Spot.Y > 135.0 ? (Spot.X < 65.0 ? Bedroom : Study) : Spot.X > 65.0 && Spot.Y < -135.0 ? Kitchen : Middle;
	};
	const FVector From = ToLocal(FromSpot);
	const FVector Goal = ToLocal(ToSpot);
	const ERoom Here = FindRoom(From);
	const ERoom There = FindRoom(Goal);
	const auto OnGround = [this, &FromSpot](const FVector& Local)
	{
		const FVector Spot = ToWorld(Local);
		return FVector(Spot.X, Spot.Y, FromSpot.Z);
	};
	if (Here == There)
	{
		// From the corridor into the living room: not through the corner
		const bool bCorner = Here == Middle && (From.X < 65.0) != (Goal.X < 65.0) && FMath::Max(FMath::Abs(From.Y), FMath::Abs(Goal.Y)) > 110.0 && FMath::Abs(From.X - 30.0) > 40.0;
		return bCorner ? OnGround(FVector(30.0, -20.0, 0.0)) : ToSpot;
	}
	const ERoom Behind = Here == Middle ? There : Here;
	const FVector& Other = Here == Middle ? From : Goal;
	/** Before and behind the door, seen from the middle */
	FVector Before;
	FVector After;
	if (Behind == Bedroom)
	{
		Before = VillaBedroomDoor;
		After = VillaBedroom;
	}
	else if (Behind == Study)
	{
		Before = FVector(275.0, 40.0, 0.0);
		After = FVector(275.0, 200.0, 0.0);
	}
	else if (Behind == Kitchen)
	{
		const bool bFromLiving = Other.X < 40.0 && Other.Y < -100.0;
		Before = bFromLiving ? FVector(0.0, -390.0, 0.0) : FVector(295.0, -40.0, 0.0);
		After = bFromLiving ? FVector(140.0, -390.0, 0.0) : FVector(295.0, -200.0, 0.0);
	}
	else
	{
		const FVector& Out = Here == Outside ? From : Goal;
		const int32 Index = bOpen[1] && (Out.X < 0.0 || !bOpen[0]) ? 1 : 0;
		Before = Index == 1 ? FVector(-430.0, -104.0, 0.0) : FVector(430.0, 0.0, 0.0);
		After = Index == 1 ? FVector(-620.0, -104.0, 0.0) : FVector(620.0, 0.0, 0.0);
	}
	const FVector& Near = Here == Middle ? Before : After;
	const FVector& Far = Here == Middle ? After : Before;
	const bool bAlongY = FMath::Abs(Before.Y - After.Y) > FMath::Abs(Before.X - After.X);
	const double Aside = bAlongY ? FMath::Abs(From.X - Near.X) : FMath::Abs(From.Y - Near.Y);
	return OnGround(Aside < 24.0 ? Far : Near);
}

void AVilla::UpdateAwake(const AHasanCharacter& Hasan, float DeltaSeconds)
{
	// ---- The police: only if somebody still holds the phone ----
	if (CallTime >= 0.f)
	{
		CallTime -= DeltaSeconds;
		const bool bStops = !bEmpty && (!Residents[1].IsValid() || !Residents[1]->IsUpright() || Residents[1]->IsFighting() || Residents[1]->GetState() == ECitizenState::HandsUp);
		if (bStops)
		{
			CallTime = -1.f;
		}
		else if (CallTime < 0.f)
		{
			APolice* Police = APolice::Get(GetWorld());
			if (Police && Hasan.GetDownTime() < 0.f)
			{
				Police->TakeAlarm(GetActorLocation());
			}
			if (bEmpty)
			{
				bEmpty = false;
				Night = ENight::Over;
				RestTime = 0.f;
				Missions->Decide(TEXT("EmptyHouse"), 0);
			}
		}
	}
	if (Night != ENight::Awake)
	{
		return;
	}
	AwakeTime += DeltaSeconds;
	AMate* Mate = Sleepers[0].Get();
	if (Mate && Mate->IsUpright())
	{
		WayPause -= DeltaSeconds;
		if (WayPause <= 0.f)
		{
			WayPause = 0.25f;
			// Not further than to the door, in these pyjamas
			const FVector Next = FindNext(Mate->GetActorLocation(), Hasan.GetActorLocation());
			Mate->WalkTo({ IsInside(ToLocal(Next)) ? Next - FVector(0.0, 0.0, 92.0) : ToWorld(FVector(430.0, 0.0, 0.0)) }, 330.f);
		}
		// ---- He sees him: from now on he is somebody who wants to fight ----
		const double Far = (Mate->GetActorLocation() - Hasan.GetActorLocation()).Size2D();
		if (AwakeTime > 1.2f && Far < 1400.0 && Mate->Sees(Hasan.GetActorLocation()))
		{
			const FVector Ground = Mate->GetActorLocation() - FVector(0.0, 0.0, 92.0);
			const float Yaw = static_cast<float>(Mate->GetActorRotation().Yaw);
			Mate->Destroy();
			Sleepers[0] = nullptr;
			if (AStreetPeople* Street = AStreetPeople::Get(GetWorld()))
			{
				Residents[0] = Street->Make(Ground, Yaw, Kinds[0], 0, static_cast<int32>(ETemper::Aggressive), GunSlot);
				if (Residents[0].IsValid())
				{
					const TWeakObjectPtr<AVilla> Self(this);
					Residents[0]->SetGuide([Self](const FVector& From, const FVector& To) { return Self.IsValid() ? Self->FindNext(From, To) : To; });
					Residents[0]->Attack(const_cast<AHasanCharacter*>(&Hasan));
				}
			}
		}
	}
}
