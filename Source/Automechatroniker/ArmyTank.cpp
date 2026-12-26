// Grand Theft Automechatroniker

#include "ArmyTank.h"
#include "AutoModel.h"
#include "Citizen.h"
#include "CrashEffects.h"
#include "Explosive.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanWeapons.h"
#include "PersonHit.h"
#include "Police.h"
#include "PoliceCar.h"
#include "StreetPeople.h"
#include "TankSound.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/TankGun.inl"
#include "ModelData/TankHull.inl"
#include "ModelData/TankTurret.inl"
#include "ModelData/TankWheel.inl"

namespace
{
	// ---- The same numbers as in Tools/Blender/tank.py ----
	constexpr double TankTrackY = 143.0;
	constexpr double TankTrackHalf = 30.0;
	constexpr double TankWheelR = 34.0;
	constexpr double TankWheelZ = 41.0;
	const FVector TankRing(-20.0, 0.0, 158.0);
	const FVector TankGunPlace(118.0, 0.0, 36.0);
	constexpr double TankMuzzle = 440.0;

	const FVector TankHalf(336.0, 176.0, 62.0);
	/** The box ends above the ground, so that kerbs go below it */
	constexpr double TankBoxZ = 90.0;

	constexpr double TankTopPace = 1050.0;
	constexpr double TankPush = 420.0;
	constexpr double TankTurn = 38.0;
	constexpr double TankTurretTurn = 42.0;
	constexpr double TankGunReach = 13000.0;
	constexpr double TankSees = 11000.0;
	constexpr float TankLoads = 6.5f;
	constexpr double TankShellPace = 15000.0;
	constexpr float TankShellPower = 1.6f;
	/** So many rockets it takes, roughly */
	constexpr float TankHolds = 3.1f;

	constexpr int32 TankLinks = 72;
	constexpr int32 LinkCorners = 24;

	/** The way of a track around its wheels, seen from the side: X forward, Z up. It is a rubber band around circles */
	struct FTrackWay
	{
		TArray<FVector2D> At;
		TArray<double> Along;

		FTrackWay()
		{
			struct FCircle
			{
				double X;
				double Z;
				double R;
			};
			const FCircle Circles[] = { { -306.0, 74.0, 34.0 }, { -226.0, TankWheelZ, TankWheelR + 4.0 }, { 212.0, TankWheelZ, TankWheelR + 4.0 }, { 292.0, 78.0, 34.0 } };
			constexpr int32 Steps = 240;
			double Total = 0.0;
			for (int32 Step = 0; Step <= Steps; ++Step)
			{
				const double Angle = UE_TWO_PI * Step / Steps;
				const FVector2D Out(FMath::Cos(Angle), FMath::Sin(Angle));
				FVector2D Best(0.0, 0.0);
				double Furthest = -1.0e9;
				for (const FCircle& Circle : Circles)
				{
					const double Far = Circle.X * Out.X + Circle.Z * Out.Y + Circle.R;
					if (Far > Furthest)
					{
						Furthest = Far;
						Best = FVector2D(Circle.X, Circle.Z) + Out * Circle.R;
					}
				}
				Total += At.Num() > 0 ? (Best - At.Last()).Size() : 0.0;
				At.Add(Best);
				Along.Add(Total);
			}
		}

		double GetLength() const { return Along.Last(); }

		void Find(double Place, FVector2D& OutAt, FVector2D& OutWay) const
		{
			Place = FMath::Fmod(Place, GetLength());
			Place += Place < 0.0 ? GetLength() : 0.0;
			int32 Low = 0;
			int32 High = Along.Num() - 1;
			while (High - Low > 1)
			{
				const int32 Middle = (Low + High) / 2;
				(Along[Middle] <= Place ? Low : High) = Middle;
			}
			const double Part = (Place - Along[Low]) / FMath::Max(1.0e-6, Along[High] - Along[Low]);
			OutAt = At[Low] + (At[High] - At[Low]) * Part;
			OutWay = (At[High] - At[Low]).GetSafeNormal();
		}
	};

	const FTrackWay& GetTrackWay()
	{
		static const FTrackWay Way;
		return Way;
	}
}

AArmyTank::AArmyTank()
{
	PrimaryActorTick.bCanEverTick = true;

	Hull = CreateDefaultSubobject<UBoxComponent>(TEXT("Hull"));
	RootComponent = Hull;
	Hull->InitBoxExtent(TankHalf);
	// Not WorldStatic: nobody looks for a wall there, and the ground is found below it
	Hull->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Hull->SetGenerateOverlapEvents(false);

	const auto Dress = [](UProceduralMeshComponent* Mesh, USceneComponent* Parent, const FVector& Place)
	{
		Mesh->SetupAttachment(Parent);
		Mesh->SetRelativeLocation(Place);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
	};
	const FVector Floor(0.0, 0.0, -TankBoxZ);
	HullMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("HullMesh"));
	Dress(HullMesh, Hull, Floor);
	Turret = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Turret"));
	Dress(Turret, Hull, Floor + TankRing);
	Gun = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Gun"));
	Dress(Gun, Turret, TankGunPlace);
	TurretBox = CreateDefaultSubobject<UBoxComponent>(TEXT("TurretBox"));
	TurretBox->SetupAttachment(Turret);
	TurretBox->SetRelativeLocation(FVector(-40.0, 0.0, 38.0));
	TurretBox->InitBoxExtent(FVector(185.0, 118.0, 36.0));
	TurretBox->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	TurretBox->SetGenerateOverlapEvents(false);

	for (int32 Index = 0; Index < WheelsPerSide * 2; ++Index)
	{
		const double Side = Index < WheelsPerSide ? -1.0 : 1.0;
		Wheels[Index] = CreateDefaultSubobject<UProceduralMeshComponent>(*FString::Printf(TEXT("Wheel%d"), Index));
		Dress(Wheels[Index], HullMesh, FVector(-226.0 + 73.0 * (Index % WheelsPerSide), TankTrackY * Side, TankWheelZ));
	}
	static const TCHAR* const TrackNames[2] = { TEXT("TrackLeft"), TEXT("TrackRight") };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Tracks[Side] = CreateDefaultSubobject<UProceduralMeshComponent>(TrackNames[Side]);
		Dress(Tracks[Side], HullMesh, FVector(0.0, Side == 0 ? -TankTrackY : TankTrackY, 0.0));
	}
	Sound = CreateDefaultSubobject<UTankSoundComponent>(TEXT("Sound"));
}

AArmyTank* AArmyTank::Send(UWorld* World, const FVector& Road, float Yaw)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<AArmyTank>(AArmyTank::StaticClass(), Road + FVector(0.0, 0.0, TankBoxZ), FRotator(0.0, Yaw, 0.0), Params);
}

void AArmyTank::BeginPlay()
{
	Super::BeginPlay();
	AutoModels::Build(HullMesh, AutoData_TankHull::Model);
	AutoModels::Build(Turret, AutoData_TankTurret::Model);
	AutoModels::Build(Gun, AutoData_TankGun::Model);
	for (const TObjectPtr<UProceduralMeshComponent>& Wheel : Wheels)
	{
		AutoModels::Build(Wheel, AutoData_TankWheel::Model);
	}
	BuildTracks();
	Yaw = GetActorRotation().Yaw;
	Miss = FMath::VRand().GetSafeNormal2D() * 480.0;
	Settle(0.f, /*bAtOnce*/ true);
}

void AArmyTank::SendHome()
{
	if (!bGoesHome)
	{
		bGoesHome = true;
		bSeesHim = false;
		Points.Reset();
		RoutePause = 0.f;
	}
}

FVector AArmyTank::GetEye() const
{
	return Turret->GetComponentTransform().TransformPosition(FVector(50.0, 52.0, 95.0));
}

FVector AArmyTank::GetGunWay() const
{
	return Gun->GetComponentTransform().GetUnitAxis(EAxis::X);
}

void AArmyTank::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateShells(DeltaSeconds);
	if (Strength <= 0.f)
	{
		UpdateWreck(DeltaSeconds);
		return;
	}
	APolice* Police = APolice::Find(GetWorld());

	// ---- The gunner looks for him ----
	SinceSeen += DeltaSeconds;
	LookPause -= DeltaSeconds;
	if (LookPause <= 0.f)
	{
		LookPause = 0.2f;
		bSeesHim = !bGoesHome && Police && Police->GetStars() > 0 && Police->Recognises(GetEye(), GetGunWay(), TankSees);
	}
	SinceSeen = bSeesHim ? 0.f : SinceSeen;

	Drive(Police, DeltaSeconds);
	Settle(DeltaSeconds, /*bAtOnce*/ false);
	Crush(DeltaSeconds);
	UpdateTracks();
	Aim(Police, DeltaSeconds);
	Sound->Pace = static_cast<float>(FMath::Clamp((FMath::Abs(Pace) + 3.0 * FMath::Abs(TurnPace)) / TankTopPace, 0.0, 1.0));
}

// ---------------------------------------------------------------------------------------------
// Driving
// ---------------------------------------------------------------------------------------------

void AArmyTank::Drive(APolice* Police, float DeltaSeconds)
{
	const FVector Here = GetActorLocation();
	const FVector Ahead = FRotator(0.0, Yaw, 0.0).Vector();
	RoutePause -= DeltaSeconds;
	SearchTime = bSeesHim ? 0.f : SearchTime - DeltaSeconds;

	// ---- Where to ----
	FVector Goal = Here;
	double Wanted = 0.0;
	if (Police && !bGoesHome)
	{
		const FVector Him = bSeesHim ? Police->GetHisPlace() : Police->GetLastPlace();
		const double Far = (Him - Here).Size2D();
		const bool bInFront = FVector::DotProduct((Him - Here).GetSafeNormal2D(), Ahead) > 0.5;
		if (bSeesHim && Far < 950.0 && bInFront)
		{
			// So close that the gun is no use: over him
			Goal = Him;
			Wanted = 620.0;
			Points.Reset();
		}
		else if (!bSeesHim || Far > 3600.0)
		{
			if (RoutePause <= 0.f && SearchTime <= 0.f)
			{
				RoutePause = 2.6f;
				FVector There = Him;
				FTransform Corner;
				if (!bSeesHim && Far < 900.0 && Police->FindRoad(Him, 15.0, 70.0, Corner))
				{
					There = Corner.GetLocation();
					SearchTime = 11.f;
				}
				TArray<float> Paces;
				TArray<FVector> Fresh;
				if (Police->FindWay(Here, Ahead, There, Fresh, Paces) && Fresh.Num() > 1)
				{
					Points = MoveTemp(Fresh);
					Next = 0;
				}
			}
			Wanted = SearchTime > 0.f ? 0.5 * TankTopPace : Far > 700.0 ? TankTopPace : 0.0;
			Goal = Him;
		}
		else
		{
			Points.Reset();
		}
	}
	else if (Police && bGoesHome)
	{
		if (Points.Num() == 0 && RoutePause <= 0.f)
		{
			RoutePause = 3.f;
			FTransform Away;
			TArray<float> Paces;
			if (Police->FindRoad(Here, 150.0, 280.0, Away))
			{
				Police->FindWay(Here, Ahead, Away.GetLocation(), Points, Paces);
				Next = 0;
			}
		}
		Wanted = Points.Num() > 0 ? 0.7 * TankTopPace : 0.0;
	}
	if (Points.Num() > 0 && Wanted > 0.0)
	{
		while (Next < Points.Num() - 1 && (Points[Next] - Here).Size2D() < 620.0)
		{
			++Next;
		}
		if (Next >= Points.Num() - 1 && (Points.Last() - Here).Size2D() < 620.0)
		{
			Points.Reset();
			Wanted = bGoesHome || SearchTime > 0.f ? 0.0 : Wanted;
		}
		else
		{
			Goal = Points[Next];
		}
	}

	// ---- Tracks: it turns on the spot if it has to ----
	double WantedTurn = 0.0;
	if (Wanted > 0.0)
	{
		const double Off = FRotator::NormalizeAxis((Goal - Here).Rotation().Yaw - Yaw);
		WantedTurn = FMath::Clamp(Off * 1.6, -TankTurn, TankTurn);
		Wanted *= FMath::Clamp(1.25 - FMath::Abs(Off) / 55.0, 0.0, 1.0);
	}
	BackTime -= DeltaSeconds;
	if (BackTime > 0.f)
	{
		Wanted = -350.0;
		WantedTurn *= -0.5;
	}
	else if (Wanted > 0.0)
	{
		// A house. Everything smaller is not worth a stop
		FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(TankWall), /*bTraceComplex*/ false, this);
		FHitResult Wall;
		const FVector Low = Here + FVector(0.0, 0.0, 40.0);
		if (GetWorld()->LineTraceSingleByObjectType(Wall, Low, Low + GetActorForwardVector() * (TankHalf.X + 120.0 + 0.4 * FMath::Max(0.0, Pace)), FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams) && Wall.ImpactNormal.Z < 0.4)
		{
			BackTime = Pace < 60.0 ? 1.8f : 0.f;
			Wanted = 0.0;
			RoutePause = FMath::Min(RoutePause, 0.5f);
		}
	}
	Pace = FMath::FInterpConstantTo(Pace, Wanted, static_cast<double>(DeltaSeconds), Wanted > Pace ? TankPush : 2.0 * TankPush);
	TurnPace = FMath::FInterpConstantTo(TurnPace, WantedTurn, static_cast<double>(DeltaSeconds), 90.0);
	Yaw = FRotator::NormalizeAxis(Yaw + TurnPace * DeltaSeconds);
	const double Turned = FMath::DegreesToRadians(TurnPace * DeltaSeconds) * TankTrackY;
	Run[0] += Pace * DeltaSeconds + Turned;
	Run[1] += Pace * DeltaSeconds - Turned;
	SetActorLocation(Here + FRotator(0.0, Yaw, 0.0).Vector() * (Pace * DeltaSeconds));
}

bool AArmyTank::FindGround(const FVector& Place, double& OutHeight) const
{
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(TankGround), /*bTraceComplex*/ false, this);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Place + FVector(0.0, 0.0, 160.0), Place - FVector(0.0, 0.0, 600.0), FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams) && Hit.ImpactNormal.Z > 0.5)
	{
		OutHeight = Hit.ImpactPoint.Z;
		return true;
	}
	return false;
}

void AArmyTank::Settle(float DeltaSeconds, bool bAtOnce)
{
	const FVector Here = GetActorLocation();
	const FVector Ahead = FRotator(0.0, Yaw, 0.0).Vector();
	const FVector Right(-Ahead.Y, Ahead.X, 0.0);
	double Heights[4];
	for (int32 Corner = 0; Corner < 4; ++Corner)
	{
		Heights[Corner] = Here.Z - TankBoxZ;
		FindGround(Here + Ahead * (Corner < 2 ? 220.0 : -220.0) + Right * (Corner % 2 == 0 ? -130.0 : 130.0), Heights[Corner]);
	}
	const double Front = 0.5 * (Heights[0] + Heights[1]);
	const double Rear = 0.5 * (Heights[2] + Heights[3]);
	const double Pitch = FMath::RadiansToDegrees(FMath::Atan2(Front - Rear, 440.0));
	const double Roll = FMath::RadiansToDegrees(FMath::Atan2(0.5 * (Heights[0] + Heights[2] - Heights[1] - Heights[3]), 260.0));
	const FRotator Now = GetActorRotation();
	const double Softly = bAtOnce ? 1.0 : 1.0 - FMath::Exp(-7.0 * DeltaSeconds);
	SetActorLocationAndRotation(FVector(Here.X, Here.Y, FMath::Lerp(Here.Z, 0.5 * (Front + Rear) + TankBoxZ, Softly)),
		FRotator(FMath::Lerp(static_cast<double>(Now.Pitch), FMath::Clamp(Pitch, -35.0, 35.0), Softly), Yaw, FMath::Lerp(static_cast<double>(Now.Roll), FMath::Clamp(Roll, -30.0, 30.0), Softly)));
}

void AArmyTank::Crush(float DeltaSeconds)
{
	for (FCrushed& Each : Crushed)
	{
		Each.Pause -= DeltaSeconds;
	}
	Crushed.RemoveAll([](const FCrushed& Each) { return !Each.Car.IsValid() || Each.Pause < -8.f; });
	if (FMath::Abs(Pace) < 60.0)
	{
		return;
	}
	const FTransform& Here = GetActorTransform();
	const FVector Way = GetActorForwardVector() * FMath::Sign(Pace);

	// ---- Cars. Their own they push aside, the others get smaller ----
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		const FTransform& Theirs = It->GetActorTransform();
		if ((Theirs.GetLocation() - Here.GetLocation()).SizeSquared() > FMath::Square(700.0) || UPoliceCarComponent::Of(*It))
		{
			continue;
		}
		FVector Touch = FVector::ZeroVector;
		bool bTouches = false;
		for (int32 Point = 0; Point < 9 && !bTouches; ++Point)
		{
			Touch = Theirs.TransformPosition(FVector(HasanCarShape::BodyExtent.X * (Point / 3 - 1), HasanCarShape::BodyExtent.Y * (Point % 3 - 1), 0.0));
			const FVector Local = Here.InverseTransformPosition(Touch);
			bTouches = FMath::Abs(Local.X) < TankHalf.X + 25.0 && FMath::Abs(Local.Y) < TankHalf.Y + 15.0 && FMath::Abs(Local.Z) < 170.0;
		}
		if (!bTouches)
		{
			continue;
		}
		FCrushed* Known = Crushed.FindByPredicate([&It](const FCrushed& Each) { return Each.Car.Get() == *It; });
		if (!Known)
		{
			Known = &Crushed.AddDefaulted_GetRef();
			Known->Car = *It;
		}
		if (Known->Pause <= 0.f)
		{
			Known->Pause = 0.4f;
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitMetal, Touch, 1.f);
			It->TakeBlast(Touch - Way * 40.0 - FVector(0.0, 0.0, 30.0), 0.42f, 260.0);
			if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
			{
				Effects->AddSparks(Touch, -Way + FVector(0.0, 0.0, 0.5), It->GetVelocity(), 14, 0.9f);
			}
		}
	}

	// ---- People ----
	const auto IsBelow = [&Here](const FVector& Middle)
	{
		const FVector Local = Here.InverseTransformPosition(Middle);
		return FMath::Abs(Local.X) < TankHalf.X + 30.0 && FMath::Abs(Local.Y) < TankHalf.Y + 12.0 && FMath::Abs(Local.Z) < 140.0;
	};
	FPersonHit Blow;
	Blow.Kind = EHitKind::Car;
	Blow.Way = Way;
	Blow.Damage = 160.f;
	Blow.Push = static_cast<float>(FMath::Abs(Pace)) * 0.5f;
	Blow.bHeavy = true;
	Blow.By = this;
	for (TActorIterator<ACitizen> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && IsBelow(It->GetMiddle()))
		{
			Blow.Point = It->GetMiddle();
			It->TakeHit(Blow);
		}
	}
	for (TActorIterator<AHasanCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->GetAttachParentActor() && It->GetDownTime() < 0.f && IsBelow(It->GetActorLocation()))
		{
			Blow.Point = It->GetActorLocation();
			It->TakeHit(Blow);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// The gun
// ---------------------------------------------------------------------------------------------

void AArmyTank::Aim(const APolice* Police, float DeltaSeconds)
{
	LoadTime -= DeltaSeconds;
	Recoil = FMath::Max(0.0, Recoil - 55.0 * DeltaSeconds);
	Gun->SetRelativeLocation(TankGunPlace - Gun->GetRelativeRotation().Vector() * Recoil);

	// Looks left and right as long as nobody is there
	double WantedYaw = bGoesHome ? 0.0 : 48.0 * FMath::Sin(0.55 * SinceSeen);
	double WantedPitch = 1.0;
	FVector Target = FVector::ZeroVector;
	const FVector Pivot = Gun->GetComponentLocation();
	const bool bAims = Police && !bGoesHome && SinceSeen < 3.5f;
	if (bAims)
	{
		const FVector Him = SinceSeen < 0.5f ? Police->GetHisPlace() : Police->GetLastPlace();
		const double Flight = (Him - Pivot).Size() / TankShellPace;
		Target = Him + Police->GetHisSpeed() * (SinceSeen < 0.5f ? Flight : 0.0) + Miss - FVector(0.0, 0.0, 70.0);
		const FRotator Way = GetActorTransform().InverseTransformVectorNoScale(Target - Pivot).Rotation();
		WantedYaw = Way.Yaw;
		WantedPitch = FMath::Clamp(static_cast<double>(Way.Pitch), -9.0, 24.0);
	}
	const double Off = FRotator::NormalizeAxis(WantedYaw - TurretYaw);
	TurretYaw = FRotator::NormalizeAxis(TurretYaw + FMath::Clamp(Off, -TankTurretTurn * DeltaSeconds, TankTurretTurn * DeltaSeconds));
	GunPitch = FMath::FInterpConstantTo(GunPitch, WantedPitch, static_cast<double>(DeltaSeconds), 14.0);
	Turret->SetRelativeRotation(FRotator(0.0, TurretYaw, 0.0));
	Gun->SetRelativeRotation(FRotator(GunPitch, 0.0, 0.0));

	const double Far = (Target - Pivot).Size();
	if (bAims && LoadTime <= 0.f && FMath::Abs(Off) < 1.2 && FMath::Abs(GunPitch - WantedPitch) < 1.0 && Far > 700.0 && Far < TankGunReach)
	{
		Fire(Target);
	}
}

void AArmyTank::Fire(const FVector& Target)
{
	LoadTime = TankLoads + FMath::FRandRange(0.f, 1.5f);
	Recoil = 34.0;
	++Shots;
	const FVector Way = GetGunWay();
	const FVector Muzzle = Gun->GetComponentLocation() + Way * TankMuzzle;
	FShell& Shell = Shells.AddDefaulted_GetRef();
	Shell.At = Muzzle - Way * 60.0;
	Shell.Way = (Target - Shell.At).GetSafeNormal();
	// The first one is a warning, and then they get better
	Miss = FMath::VRand().GetSafeNormal2D() * (Shots < 2 ? 330.0 : Shots < 4 ? 220.0 : 130.0);

	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Cannon, Muzzle);
	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		Effects->AddMuzzleFlash(Muzzle, Way, 6.f);
		for (int32 Puff = 0; Puff < 6; ++Puff)
		{
			const FVector Aside = FMath::VRand() * 60.0;
			Effects->AddSmoke(Muzzle + Aside, Way * 500.0 + Aside * 3.0, 0.25f);
			Effects->AddDust(GetActorLocation() + GetActorForwardVector() * (300.0 + 60.0 * Puff) + FVector(Aside.X, Aside.Y, 20.0 - TankBoxZ), FVector(0.0, 0.0, 1.0), 30.f);
		}
	}
	for (TActorIterator<AHasanCharacter> It(GetWorld()); It; ++It)
	{
		It->ShakeCamera(static_cast<float>(FMath::Clamp(1.0 - (It->GetActorLocation() - Muzzle).Size() / 6000.0, 0.0, 0.8)));
	}
	AStreetPeople::Report(GetWorld(), EStreetNoise::Explosion, Muzzle, this);
}

void AArmyTank::UpdateShells(float DeltaSeconds)
{
	for (int32 Index = Shells.Num() - 1; Index >= 0; --Index)
	{
		FShell& Shell = Shells[Index];
		Shell.Age += DeltaSeconds;
		const FVector Then = Shell.At + Shell.Way * (TankShellPace * DeltaSeconds);
		const FBulletHit Hit = UHasanWeaponsComponent::Trace(GetWorld(), Shell.At, Then, this);
		if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
		{
			Effects->AddTracer(Shell.At, Hit.bHit ? Hit.Point : Then);
			Effects->AddTrail(Shell.At, -Shell.Way);
		}
		if (Hit.bHit)
		{
			AExplosive::Explode(GetWorld(), Hit.Point + Hit.Normal * 25.0, TankShellPower, this);
			Shells.RemoveAt(Index);
		}
		else if (Shell.Age > 1.6f)
		{
			Shells.RemoveAt(Index);
		}
		else
		{
			Shell.At = Then;
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Until it is a wreck
// ---------------------------------------------------------------------------------------------

void AArmyTank::TakeBlast(const FVector& Location, float Power, double Radius)
{
	const FVector Local = GetActorTransform().InverseTransformPosition(Location);
	const FVector Nearest(FMath::Clamp(Local.X, -TankHalf.X, TankHalf.X), FMath::Clamp(Local.Y, -TankHalf.Y, TankHalf.Y), FMath::Clamp(Local.Z, -TankHalf.Z, 150.0));
	const double Hurt = Power * FMath::Clamp(1.0 - (Local - Nearest).Size() / Radius, 0.0, 1.0);
	// Something that bursts beside it only scratches the paint
	if (Strength <= 0.f || Hurt < 0.45)
	{
		return;
	}
	Strength -= static_cast<float>(Hurt) / TankHolds;
	Pace *= 0.4;
	if (Strength <= 0.f)
	{
		BlowUp();
	}
}

void AArmyTank::BlowUp()
{
	Strength = 0.f;
	Pace = 0.0;
	TurnPace = 0.0;
	WreckTime = 0.f;
	bSeesHim = false;
	Sound->bRuns = false;
	Sound->Pace = 0.f;
	const FLinearColor Burnt[] = { FLinearColor(0.012f, 0.010f, 0.009f), FLinearColor(0.030f, 0.020f, 0.014f), FLinearColor(0.018f, 0.017f, 0.016f) };
	const auto Char = [&Burnt](UProceduralMeshComponent* Mesh)
	{
		for (int32 Section = 0; Section < Mesh->GetNumSections(); ++Section)
		{
			AutoModels::Paint(Mesh, Section, Burnt[Section % UE_ARRAY_COUNT(Burnt)]);
		}
	};
	Char(HullMesh);
	Char(Turret);
	Char(Gun);
	for (const TObjectPtr<UProceduralMeshComponent>& Wheel : Wheels)
	{
		Char(Wheel);
	}
	// The shells inside go off, and the lid comes off the pot
	bTurretFlies = true;
	TurretSpeed = GetActorRightVector() * FMath::FRandRange(150.0, 330.0) * (FMath::RandBool() ? 1.0 : -1.0) - GetActorForwardVector() * FMath::FRandRange(0.0, 180.0) + FVector(0.0, 0.0, 950.0);
	TurretBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AExplosive::Explode(GetWorld(), GetActorLocation() + FVector(0.0, 0.0, 90.0), 2.2f, this);
}

void AArmyTank::UpdateWreck(float DeltaSeconds)
{
	WreckTime += DeltaSeconds;
	if (bTurretFlies)
	{
		TurretSpeed.Z -= 981.0 * DeltaSeconds;
		FVector Place = Turret->GetComponentLocation() + TurretSpeed * DeltaSeconds;
		Turret->SetWorldRotation((Turret->GetComponentQuat() * FRotator(35.0 * DeltaSeconds, 60.0 * DeltaSeconds, 95.0 * DeltaSeconds).Quaternion()).Rotator());
		double Ground = GetActorLocation().Z - TankBoxZ;
		FindGround(FVector(Place.X, Place.Y, GetActorLocation().Z), Ground);
		if (TurretSpeed.Z < 0.0 && Place.Z < Ground + 62.0)
		{
			// Upside down or on its feet, whatever is nearer, and a little crooked
			bTurretFlies = false;
			Place.Z = Ground + 62.0;
			const FRotator Lies = Turret->GetComponentRotation();
			const bool bOnHead = Turret->GetComponentTransform().GetUnitAxis(EAxis::Z).Z < 0.0;
			Place.Z = Ground + (bOnHead ? 84.0 : 14.0);
			Turret->SetWorldRotation(FRotator(6.0, Lies.Yaw, bOnHead ? 171.0 : 7.0));
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitMetal, Place, 1.f);
			if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
			{
				Effects->AddSparks(Place, FVector(0.0, 0.0, 1.0), TurretSpeed * 0.3, 30, 1.2f);
			}
		}
		Turret->SetWorldLocation(Place);
	}
	FlamePause -= DeltaSeconds;
	ACrashEffects* Effects = ACrashEffects::Get(GetWorld());
	if (Effects && FlamePause <= 0.f && WreckTime < 50.f)
	{
		FlamePause = 0.07f;
		const FVector Hole = GetActorTransform().TransformPosition(TankRing + FVector(FMath::FRandRange(-60.0, 60.0), FMath::FRandRange(-60.0, 60.0), -TankBoxZ - 10.0));
		Effects->AddFlame(Hole, FVector(0.0, 0.0, 240.0), 62.f * (1.f - WreckTime / 70.f));
		if (FMath::FRand() < 0.5f)
		{
			Effects->AddSmoke(Hole + FVector(0.0, 0.0, 130.0), FVector::ZeroVector, 1.f);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Tracks
// ---------------------------------------------------------------------------------------------

void AArmyTank::BuildTracks()
{
	TArray<FVector> Corners;
	TArray<FVector> Outs;
	TArray<int32> Triangles;
	Corners.Init(FVector::ZeroVector, TankLinks * LinkCorners);
	Outs.Init(FVector(0.0, 0.0, 1.0), TankLinks * LinkCorners);
	for (int32 Face = 0; Face < TankLinks * LinkCorners / 4; ++Face)
	{
		const int32 First = Face * 4;
		Triangles.Append({ First, First + 1, First + 2, First, First + 2, First + 3 });
	}
	for (const TObjectPtr<UProceduralMeshComponent>& Track : Tracks)
	{
		Track->CreateMeshSection(0, Corners, Triangles, Outs, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
		AutoModels::Paint(Track, 0, FLinearColor(0.045f, 0.042f, 0.038f));
	}
	UpdateTracks();
}

void AArmyTank::UpdateTracks()
{
	const FTrackWay& Way = GetTrackWay();
	const double Step = Way.GetLength() / TankLinks;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (int32 Index = 0; Index < WheelsPerSide; ++Index)
		{
			// The outside of the wheel is its left in the model, so the right one is turned round
			const double Angle = FMath::Fmod(-FMath::RadiansToDegrees(Run[Side] / TankWheelR), 360.0);
			Wheels[Side * WheelsPerSide + Index]->SetRelativeRotation(Side == 0 ? FRotator(Angle, 0.0, 0.0) : FRotator(-Angle, 180.0, 0.0));
		}
		TArray<FVector> Corners;
		TArray<FVector> Outs;
		Corners.Reserve(TankLinks * LinkCorners);
		Outs.Reserve(TankLinks * LinkCorners);
		const auto AddFace = [&Corners, &Outs](const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Out)
		{
			// Seen from outside always in the same direction
			const bool bTurned = FVector::DotProduct(FVector::CrossProduct(B - A, C - A), Out) > 0.0;
			Corners.Append({ A, bTurned ? D : B, C, bTurned ? B : D });
			Outs.Append({ Out, Out, Out, Out });
		};
		for (int32 Link = 0; Link < TankLinks; ++Link)
		{
			// On the ground the track lies still while the tank goes over it: it runs backwards below
			FVector2D At;
			FVector2D Along;
			Way.Find(Link * Step - Run[Side], At, Along);
			const FVector Long(Along.X, 0.0, Along.Y);
			const FVector Out(Along.Y, 0.0, -Along.X);
			const FVector Middle(At.X, 0.0, At.Y);
			const FVector Wide(0.0, 1.0, 0.0);
			const auto At3 = [&](double L, double W, double O) { return Middle + Long * L + Wide * W + Out * O; };
			const double L = Step * 0.44;
			const double W = TankTrackHalf;
			AddFace(At3(-L, -W, 0.0), At3(L, -W, 0.0), At3(L, W, 0.0), At3(-L, W, 0.0), Out);
			AddFace(At3(-L, -W, -5.0), At3(L, -W, -5.0), At3(L, W, -5.0), At3(-L, W, -5.0), -Out);
			AddFace(At3(-L, W, -5.0), At3(L, W, -5.0), At3(L, W, 0.0), At3(-L, W, 0.0), Wide);
			AddFace(At3(-L, -W, -5.0), At3(L, -W, -5.0), At3(L, -W, 0.0), At3(-L, -W, 0.0), -Wide);
			// A bar across it
			AddFace(At3(-3.0, -W + 3.0, 3.0), At3(3.0, -W + 3.0, 3.0), At3(3.0, W - 3.0, 3.0), At3(-3.0, W - 3.0, 3.0), Out);
			AddFace(At3(3.0, -W + 3.0, 0.0), At3(3.0, W - 3.0, 0.0), At3(3.0, W - 3.0, 3.0), At3(3.0, -W + 3.0, 3.0), Long);
		}
		Tracks[Side]->UpdateMeshSection(0, Corners, Outs, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
	}
}
