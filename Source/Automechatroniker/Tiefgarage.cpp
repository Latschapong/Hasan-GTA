// Grand Theft Automechatroniker

#include "Tiefgarage.h"
#include "AutoModel.h"
#include "Citizen.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanHome.h"
#include "HasanWeapons.h"
#include "StreetPeople.h"
#include "UsePlace.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/HasansHome.inl"
#include "ModelData/Tiefgarage.inl"

namespace
{
	// The same numbers as in Tools/Blender/hall.py, with Y to the right
	constexpr double HallWall = 12.0;
	constexpr double HallGateHigh = 245.0;
	constexpr double HallLampX[] = { -690.0, -230.0, 230.0, 690.0 };
	constexpr double HallLampReach = 330.0;
	constexpr double HallBay = 250.0;
	constexpr double HallFirstBay = -900.0;
	const FVector HallFuses(-936.0, -180.0, 150.0);
	/** Seconds that a lamp stays on */
	constexpr float HallLampLength = 12.f;
	constexpr float HallLampPower = 9000.f;
}

ATiefgarage::ATiefgarage()
{
	PrimaryActorTick.bCanEverTick = true;

	Hall = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Hall"));
	RootComponent = Hall;
	Hall->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Home = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Home"));
	Home->SetupAttachment(RootComponent);
	Home->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	const auto MakeLight = [this](const TCHAR* Name, const FVector& Place, const FLinearColor& Color, float Reach)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(Name);
		Light->SetupAttachment(RootComponent);
		Light->SetRelativeLocation(Place);
		Light->SetLightColor(Color);
		Light->SetAttenuationRadius(Reach);
		Light->SetCastShadows(false);
		Light->SetIntensity(0.f);
		return Light;
	};
	static const TCHAR* const Names[] = { TEXT("Lamp1"), TEXT("Lamp2"), TEXT("Lamp3"), TEXT("Lamp4") };
	for (int32 Lamp = 0; Lamp < NumLamps; ++Lamp)
	{
		Lamps.Add(MakeLight(Names[Lamp], FVector(HallLampX[Lamp], 0.0, 236.0), FLinearColor(0.86f, 0.95f, 1.f), 1000.f));
	}
	HomeLamp = MakeLight(TEXT("HomeLamp"), FVector(-650.0, 640.0, 205.0), FLinearColor(1.f, 0.66f, 0.34f), 620.f);
}

ATiefgarage* ATiefgarage::Put(UWorld* World, const FVector& Ground, float Yaw)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<ATiefgarage>(ATiefgarage::StaticClass(), Ground, FRotator(0.0, Yaw, 0.0), Params);
}

ATiefgarage* ATiefgarage::Find(const UWorld* World)
{
	for (TActorIterator<ATiefgarage> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void ATiefgarage::AddWall(const FVector& Middle, const FVector& Half)
{
	UBoxComponent* Wall = NewObject<UBoxComponent>(this);
	Wall->SetupAttachment(RootComponent);
	Wall->SetRelativeLocation(Middle);
	Wall->InitBoxExtent(Half);
	Wall->SetCollisionProfileName(TEXT("BlockAll"));
	Wall->SetGenerateOverlapEvents(false);
	Wall->RegisterComponent();
}

void ATiefgarage::BeginPlay()
{
	Super::BeginPlay();

	AutoModels::Build(Hall, AutoData_Tiefgarage::Model);
	AutoModels::Build(Home, AutoData_HasansHome::Model);

	// ---- Walls, the roof, and what is above the gate ----
	const double Middle = 0.5 * High;
	AddWall(FVector(-HalfX - HallWall, 0.0, Middle), FVector(HallWall, HalfY + 2.0 * HallWall, Middle));
	const double Beside = 0.5 * (HalfY + 2.0 * HallWall - HalfGate);
	for (const double Side : { -1.0, 1.0 })
	{
		AddWall(FVector(0.0, Side * (HalfY + HallWall), Middle), FVector(HalfX + 2.0 * HallWall, HallWall, Middle));
		AddWall(FVector(HalfX + HallWall, Side * (HalfGate + Beside), Middle), FVector(HallWall, Beside, Middle));
		// The low walls around the lawn
		AddWall(FVector(0.0, Side * (HalfY + 15.0), High + Roof + 22.0), FVector(HalfX + 24.0, 9.0, 22.0));
		AddWall(FVector(Side * (HalfX + 15.0), 0.0, High + Roof + 22.0), FVector(9.0, HalfY + 24.0, 22.0));
		for (const double Along : { -650.0, -150.0, 350.0, 850.0 })
		{
			AddWall(FVector(Along, Side * 312.0, Middle), FVector(17.0, 17.0, Middle));
		}
	}
	AddWall(FVector(0.0, 0.0, High + 0.5 * Roof), FVector(HalfX + 24.0, HalfY + 24.0, 0.5 * Roof));
	AddWall(FVector(HalfX - 4.0, 0.0, 0.5 * (HallGateHigh + High)), FVector(28.0, HalfGate, 0.5 * (High - HallGateHigh)));

	// ---- On the roof: laundry room, air shafts, the dryer ----
	const double Top = High + Roof;
	AddWall(FVector(-620.0, -420.0, Top + 120.0), FVector(212.0, 192.0, 120.0));
	AddWall(FVector(640.0, 420.0, Top + 40.0), FVector(66.0, 66.0, 40.0));
	AddWall(FVector(-500.0, 460.0, Top + 40.0), FVector(66.0, 66.0, 40.0));
	AddWall(FVector(260.0, -260.0, Top + 60.0), FVector(5.0, 5.0, 60.0));

	// ---- Hasan's furniture, the bins, the shelf with the tyres ----
	AddWall(FVector(-650.0, 745.0, 24.0), FVector(100.0, 50.0, 24.0));
	AddWall(FVector(-650.0, 775.0, 60.0), FVector(98.0, 14.0, 40.0));
	AddWall(FVector(-655.0, 585.0, 25.0), FVector(38.0, 32.0, 25.0));
	AddWall(FVector(-866.0, 762.0, 66.0), FVector(28.0, 29.0, 66.0));
	AddWall(FVector(-858.0, 601.0, 108.0), FVector(42.0, 4.0, 108.0));
	AddWall(FVector(-447.0, 771.0, 92.0), FVector(42.0, 18.0, 92.0));
	AddWall(FVector(-905.0, -526.0, 55.0), FVector(36.0, 126.0, 55.0));
	AddWall(FVector(-275.0, -754.0, 95.0), FVector(92.0, 36.0, 95.0));

	const TWeakObjectPtr<ATiefgarage> Self(this);
	FUsePlace Fuses;
	Fuses.Owner = this;
	Fuses.GetHint = [Self](const AHasanCharacter& Hasan)
	{
		return Self.IsValid() && Self->IsAtFuses(Hasan) ? FString(Self->HasPower() ? TEXT("E / D-pad right: pull the fuse of the light") : TEXT("E / D-pad right: put the fuse back in")) : FString();
	};
	Fuses.Use = [Self](AHasanCharacter& Hasan)
	{
		if (!Self.IsValid() || !Self->IsAtFuses(Hasan))
		{
			return false;
		}
		Self->SetPower(!Self->HasPower());
		return true;
	};
	UsePlaces::Add(Fuses);

	AHasanHome::Put(this);
}

bool ATiefgarage::IsAtFuses(const AHasanCharacter& Hasan) const
{
	const FVector Here = ToLocal(Hasan.GetActorLocation());
	return Hasan.GetDownTime() < 0.f && FMath::Abs(Here.Z) < 200.0 && (Here - HallFuses).Size2D() < 120.0;
}

void ATiefgarage::SetPower(bool bOn)
{
	if (bPower == bOn)
	{
		return;
	}
	bPower = bOn;
	for (float& Time : LampTime)
	{
		Time = 0.f;
	}
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, ToWorld(HallFuses), 0.8f);
	if (!bOn)
	{
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Zap, ToWorld(HallFuses), 0.4f);
	}
}

bool ATiefgarage::IsInside(const FVector& Place) const
{
	const FVector Here = ToLocal(Place);
	return FMath::Abs(Here.X) < HalfX && FMath::Abs(Here.Y) < HalfY && Here.Z > -50.0 && Here.Z < High;
}

FTransform ATiefgarage::GetBay(int32 Number) const
{
	const double Side = Number < 7 ? 1.0 : -1.0;
	const FVector Local(HallFirstBay + (Number % 7 + 0.5) * HallBay, Side * 540.0, 0.0);
	return FTransform(FRotator(0.0, GetActorRotation().Yaw - 90.0 * Side, 0.0), ToWorld(Local));
}

bool ATiefgarage::IsLit(const FVector& Place) const
{
	if (!IsInside(Place))
	{
		return false;
	}
	const FVector Here = ToLocal(Place);
	for (int32 Lamp = 0; Lamp < NumLamps; ++Lamp)
	{
		if (IsLampOn(Lamp) && FMath::Abs(Here.X - HallLampX[Lamp]) < HallLampReach)
		{
			return true;
		}
	}
	return false;
}

FVector ATiefgarage::GetRoofPlace() const
{
	return ToWorld(FVector(HalfX - 60.0, 90.0, High + Roof + 2.0));
}

void ATiefgarage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// ---- Who walks below the sensors? ----
	const auto Notice = [this](const FVector& Place, double Speed)
	{
		if (!bPower || Speed < 35.0 || !IsInside(Place))
		{
			return;
		}
		const FVector Here = ToLocal(Place);
		for (int32 Lamp = 0; Lamp < NumLamps; ++Lamp)
		{
			if (FMath::Abs(Here.X - HallLampX[Lamp]) < HallLampReach)
			{
				if (LampTime[Lamp] <= 0.f)
				{
					UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, ToWorld(FVector(HallLampX[Lamp], 0.0, High)), 0.35f);
				}
				LampTime[Lamp] = HallLampLength;
			}
		}
	};
	const AHasanCharacter* Hasan = nullptr;
	for (TActorIterator<AHasanCharacter> It(GetWorld()); It; ++It)
	{
		Hasan = *It;
	}
	const bool bNear = Hasan && (Hasan->GetActorLocation() - GetActorLocation()).Size2D() < 9000.0;
	if (bNear)
	{
		if (!Hasan->IsSneaking())
		{
			Notice(Hasan->GetActorLocation(), Hasan->GetVelocity().Size2D());
		}
		if (const AStreetPeople* People = AStreetPeople::Find(GetWorld()))
		{
			for (const TObjectPtr<ACitizen>& Somebody : People->GetPeople())
			{
				if (IsValid(Somebody.Get()) && !Somebody->IsQuiet())
				{
					Notice(Somebody->GetActorLocation(), Somebody->GetVelocity().Size2D());
				}
			}
		}
		for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
		{
			Notice(It->GetActorLocation(), It->GetVelocity().Size2D());
		}
	}
	for (int32 Lamp = 0; Lamp < NumLamps; ++Lamp)
	{
		LampTime[Lamp] = FMath::Max(0.f, LampTime[Lamp] - DeltaSeconds);
		// Old tubes: they flicker before they burn
		const float Since = HallLampLength - LampTime[Lamp];
		const bool bFlickers = Lamp == 2 && LampTime[Lamp] > 0.f && Since > 0.02f && Since < 0.6f && FMath::Fmod(Since, 0.17f) < 0.08f;
		Lamps[Lamp]->SetIntensity(bNear && IsLampOn(Lamp) && !bFlickers ? HallLampPower : 0.f);
	}
	HomeLamp->SetIntensity(bNear && bPower ? 2200.f : 0.f);
}
