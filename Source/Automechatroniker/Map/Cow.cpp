// Grand Theft Automechatroniker

#include "Cow.h"
#include "AutoMaterials.h"
#include "AutoModel.h"
#include "Gore.h"
#include "HasanCar.h"
#include "IslandMap.h"
#include "Meadows.h"
#include "StreetPeople.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/Cow.inl"
#include "ModelData/Goat.inl"

namespace
{
	/** Half of the box around a cow, and how high its middle is. A goat is half as big. */
	const FVector CowBox(84.0, 27.0, 67.0);
	constexpr double CowBoxMiddle = 71.0;
	constexpr float GoatSize = 0.5f;

	constexpr float CowWalk = 75.f, CowRun = 520.f;      // cm/s
	constexpr float DeadlyKnock = 420.f;                 // change of speed in cm/s that no cow survives

	/** Shortest way from one angle to another */
	float ShortTurn(float From, float To)
	{
		return FRotator::NormalizeAxis(To - From);
	}
}

ACow::ACow()
{
	PrimaryActorTick.bCanEverTick = true;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetBoxExtent(CowBox);
	Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);   // wheels do not climb over it
	Box->SetNotifyRigidBodyCollision(true);
	Box->SetCanEverAffectNavigation(false);
	Box->SetGenerateOverlapEvents(false);

	Body = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Box);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->SetCanEverAffectNavigation(false);
}

void ACow::Setup(AIslandMap* InMap, bool bNewGoat, int32 Look, const FVector& NewHome, float NewRange, int32 Seed)
{
	Map = InMap;
	bGoat = bNewGoat;
	Home = NewHome;
	Range = NewRange;
	Dice.Initialize(Seed);
	Heading = static_cast<float>(GetActorRotation().Yaw);
	Health = bGoat ? 90.f : 320.f;

	Model = bGoat ? &AutoData_Goat::Model : &AutoData_Cow::Model;
	Joints = bGoat ? AutoData_Goat::Joints : AutoData_Cow::Joints;
	const TCHAR* const* Looks = bGoat ? AutoData_Goat::Looks : AutoData_Cow::Looks;
	const int32 NumLooks = bGoat ? static_cast<int32>(UE_ARRAY_COUNT(AutoData_Goat::Looks)) : static_cast<int32>(UE_ARRAY_COUNT(AutoData_Cow::Looks));

	const float Size = bGoat ? GoatSize : 1.f;
	Box->SetBoxExtent(CowBox * Size);
	Body->SetRelativeLocation(FVector(0.0, 0.0, -CowBoxMiddle * Size));
	AutoModels::ReadSection(*Model, 0, RestPositions, RestNormals);
	AutoModels::Build(Body, *Model);
	if (UMaterialInterface* Hide = AutoMaterials::Person(Body, Looks[FMath::Clamp(Look, 0, NumLooks - 1)]))
	{
		Body->SetMaterial(0, Hide);
	}
	Box->OnComponentHit.AddDynamic(this, &ACow::OnBoxHit);

	// Not all of them do the same at the beginning
	Acting.Time = Dice.FRandRange(0.f, 60.f);
	Doing = Dice.FRand() < 0.25f ? EDoing::Lie : EDoing::Graze;
	Acting.Lie = Doing == EDoing::Lie ? 1.f : 0.f;
	Acting.Graze = Doing == EDoing::Graze ? 1.f : 0.f;
	DoingTime = Dice.FRandRange(3.f, 25.f);
	Frame = Dice.RandRange(0, 7);
	BendSkin(CattlePose::Make(Acting));
}

FVector ACow::GetMiddle() const
{
	return Box->GetComponentLocation();
}

void ACow::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Map || !Model || DeltaSeconds <= 0.f)
	{
		return;
	}
	if (bResting)
	{
		// Only a car can still move it
		WatchPause -= DeltaSeconds;
		if (WatchPause <= 0.f)
		{
			WatchCars();
		}
		return;
	}

	if (bLoose)
	{
		// ---- The physics has it: thrown by a car, or falling over ----
		LooseTime += DeltaSeconds;
		const FVector Speed = Box->GetPhysicsLinearVelocity();
		const FVector Knock = Speed - SpeedBefore - FVector(0.0, 0.0, GetWorld()->GetGravityZ() * DeltaSeconds);
		SpeedBefore = Speed;
		if (!bDead && (Knock.Size() > DeadlyKnock || Box->GetUpVector().Z < 0.45))
		{
			if (AGore* Gore = Knock.Size() > DeadlyKnock ? AGore::Get(GetWorld()) : nullptr)
			{
				Gore->Hit(GetMiddle(), Knock.GetSafeNormal(), bGoat ? 1.f : 1.8f, this);
			}
			Die();
		}
		if (!bDead && LooseTime > 0.9f)
		{
			Stand();
		}
		else if (bDead && LooseTime > 2.f && (Speed.Size() < 6.0 || LooseTime > 14.f) && Acting.Dead > 0.97f)
		{
			Box->SetSimulatePhysics(false);
			bLoose = false;
			bResting = true;
			if (AGore* Gore = bBled ? AGore::Get(GetWorld()) : nullptr)
			{
				Gore->AddPool(GetMiddle(), bGoat ? 45.f : 95.f, 16.f);
				bBled = false;
			}
		}
	}
	else
	{
		DoingTime -= DeltaSeconds;
		WatchPause -= DeltaSeconds;
		if (WatchPause <= 0.f)
		{
			WatchPause = 0.f;
			WatchCars();
		}
		if (!bLoose)
		{
			if (DoingTime <= 0.f)
			{
				Think();
			}
			Move(DeltaSeconds);
		}
	}
	Animate(DeltaSeconds);
}

// ---- What to do ----

bool ACow::IsMeadow(double X, double Y) const
{
	return Meadows::IsFree(Map->GetData(), X, Y);
}

void ACow::Think()
{
	const float Luck = Dice.FRand();
	Pace = 0.f;
	if (Doing == EDoing::Graze && Luck < 0.6f)
	{
		// A few steps further the grass is greener
		const float Angle = Dice.FRandRange(0.f, UE_TWO_PI);
		const float Far = Range * FMath::Sqrt(Dice.FRand());
		if (SetOff(Home + FVector(FMath::Cos(Angle) * Far, FMath::Sin(Angle) * Far, 0.0), EDoing::Walk))
		{
			return;
		}
	}
	if (Doing == EDoing::Look && Luck < 0.18f)
	{
		Doing = EDoing::Lie;
		DoingTime = Dice.FRandRange(40.f, 120.f);
	}
	else if (Doing == EDoing::Graze || Doing == EDoing::Flee)
	{
		Doing = EDoing::Look;
		DoingTime = Dice.FRandRange(4.f, 14.f);
	}
	else
	{
		Doing = EDoing::Graze;
		DoingTime = Dice.FRandRange(10.f, 45.f);
	}
}

bool ACow::SetOff(const FVector& MapTarget, EDoing NewDoing)
{
	const FVector From = Map->MapPosition(GetActorLocation());
	const FVector2D Way(MapTarget.X - From.X, MapTarget.Y - From.Y);
	const double Far = Way.Size();
	if (Far < 1.5)
	{
		return false;
	}
	for (double Along = 1.5; Along < Far + 1.5; Along += 1.5)
	{
		const double Share = FMath::Min(1.0, Along / Far);
		if (!IsMeadow(From.X + Way.X * Share, From.Y + Way.Y * Share))
		{
			return false;
		}
	}
	Target = MapTarget;
	Doing = NewDoing;
	DoingTime = 40.f;
	return true;
}

void ACow::Startle(const FVector& Place)
{
	if (bDead || bLoose || !Map || (Doing == EDoing::Flee && DoingTime > 36.f))
	{
		return;
	}
	const FVector Here = Map->MapPosition(GetActorLocation());
	const FVector From = Map->MapPosition(Place);
	const double Away = FMath::Atan2(Here.Y - From.Y, Here.X - From.X);
	// Straight away from there, or a bit to the side if something is in the way
	for (int32 Try = 0; Try < 12; ++Try)
	{
		const double Angle = Away + Dice.FRandRange(-0.25f, 0.25f) + (Try % 2 == 0 ? 0.22 : -0.22) * Try;
		const double Far = Dice.FRandRange(16.f, 34.f) * (1.0 - 0.05 * Try);
		if (SetOff(Here + FVector(FMath::Cos(Angle) * Far, FMath::Sin(Angle) * Far, 0.0), EDoing::Flee))
		{
			return;
		}
	}
	Doing = EDoing::Look;
	DoingTime = 8.f;
	Pace = 0.f;
}

void ACow::WatchCars()
{
	const AStreetPeople* People = AStreetPeople::Find(GetWorld());
	if (!People)
	{
		WatchPause = 1.f;
		return;
	}
	const FVector Here = GetMiddle();
	double Nearest = 1.0e9;
	for (const TWeakObjectPtr<AHasanCar>& Entry : People->GetFastCars())
	{
		const AHasanCar* Car = Entry.Get();
		if (!Car)
		{
			continue;
		}
		const FVector Way = Here - Car->GetActorLocation();
		const FVector Speed = Car->GetVelocity();
		const double Far = Way.Size();
		Nearest = FMath::Min(Nearest, Far);
		const double Fast = Speed.Size();
		if (Far > 3000.0 || Fast < 150.0)
		{
			continue;
		}
		const double Along = FVector::DotProduct(Way, Speed) / Fast;
		const double Beside = FMath::Sqrt(FMath::Max(0.0, Far * Far - Along * Along));
		if (Along > -100.0 && Along < 340.0 + Fast * 0.1 && Beside < 260.0)
		{
			LetGo();
			return;
		}
		if (Doing != EDoing::Flee && Along > 0.0 && Along < Fast * 1.8 && Beside < 700.0 && Fast > 500.0)
		{
			Startle(Car->GetActorLocation());
		}
	}
	// Nobody near: no need to look every frame
	WatchPause = Nearest > 9000.0 ? 0.4f : Nearest > 4500.0 ? 0.1f : 0.f;

	// Looks at whoever comes close
	const FVector ToHasan = People->GetHasanPlace() - Here;
	const float Aside = ShortTurn(Heading, static_cast<float>(ToHasan.Rotation().Yaw));
	const bool bCurious = ToHasan.Size() < 1400.0 && FMath::Abs(Aside) < 125.f && Acting.Graze < 0.5f;
	WantedLook = bCurious ? FMath::Clamp(Aside, -65.f, 65.f) : 0.f;
	if (ToHasan.Size() < 320.0 && !People->IsHasanDriving() && (Doing == EDoing::Graze || Doing == EDoing::Walk))
	{
		Doing = EDoing::Look;
		DoingTime = 6.f;
	}
}

void ACow::Move(float DeltaSeconds)
{
	const float Size = bGoat ? GoatSize : 1.f;
	const bool bGoes = (Doing == EDoing::Walk || Doing == EDoing::Flee) && Acting.Lie < 0.05f;
	float Wanted = 0.f;
	const FVector Here = Map->MapPosition(GetActorLocation());
	if (bGoes)
	{
		const FVector2D Way(Target.X - Here.X, Target.Y - Here.Y);
		if (Way.Size() < 0.7)
		{
			DoingTime = 0.f;
		}
		else
		{
			// Unreal turns the other way round than the map
			const float Turn = ShortTurn(Heading, static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(-Way.Y, Way.X))));
			const float Fastest = (Doing == EDoing::Flee ? 150.f : 38.f) * DeltaSeconds;
			Heading += FMath::Clamp(Turn, -Fastest, Fastest);
			Wanted = (Doing == EDoing::Flee ? CowRun * (bGoat ? 0.85f : 1.f) : CowWalk * (bGoat ? 0.8f : 1.f)) * FMath::Clamp(1.2f - FMath::Abs(Turn) / 75.f, 0.2f, 1.f);
		}
	}
	Pace = FMath::FInterpConstantTo(Pace, Wanted, DeltaSeconds, Doing == EDoing::Flee ? 700.f : 90.f);
	if (Pace < 0.5f)
	{
		return;
	}
	const double Radians = FMath::DegreesToRadians(static_cast<double>(Heading));
	const FVector Ahead(FMath::Cos(Radians), -FMath::Sin(Radians), 0.0);   // on the map
	FVector Next = Here + Ahead * (Pace * 0.01 * DeltaSeconds);
	const FIslandData& Data = Map->GetData();
	const double Half = 0.6 * Size;
	Next.Z = Data.GroundHeight(Next.X, Next.Y);
	const double Rise = Data.GroundHeight(Next.X + Ahead.X * Half, Next.Y + Ahead.Y * Half) - Data.GroundHeight(Next.X - Ahead.X * Half, Next.Y - Ahead.Y * Half);
	const FRotator Turned(FMath::RadiansToDegrees(FMath::Atan2(Rise, 2.0 * Half)), Heading, 0.0);
	SetActorLocationAndRotation(Map->WorldPosition(Next) + Turned.RotateVector(FVector(0.0, 0.0, CowBoxMiddle * Size)), Turned);

	const float Run = FMath::Clamp((Pace / Size - 110.f) / 260.f, 0.f, 1.f);
	Acting.Steps += Pace * DeltaSeconds / (CattlePose::StepLength(Run) * Size);
}

// ---- Getting hurt ----

void ACow::OnBoxHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	// Slowly pushed by a car: it gives way
	if (!bLoose && !bDead && Cast<AHasanCar>(OtherActor) && Doing != EDoing::Flee)
	{
		Startle(OtherActor->GetActorLocation());
	}
}

void ACow::LetGo()
{
	if (bLoose)
	{
		return;
	}
	bLoose = true;
	bResting = false;
	LooseTime = 0.f;
	const FVector Speed = GetActorForwardVector() * Pace;
	Box->SetSimulatePhysics(true);
	Box->SetMassOverrideInKg(NAME_None, bGoat ? 55.f : 520.f, true);
	Box->SetLinearDamping(0.1f);
	Box->SetAngularDamping(1.2f);
	Box->SetPhysicsLinearVelocity(Speed);
	SpeedBefore = Speed;
	Pace = 0.f;
}

void ACow::Stand()
{
	// Nothing happened after all
	Box->SetSimulatePhysics(false);
	bLoose = false;
	Heading = static_cast<float>(GetActorRotation().Yaw);
	const float Size = bGoat ? GoatSize : 1.f;
	const FRotator Turned(0.0, Heading, 0.0);
	FVector Place = Map->MapPosition(GetActorLocation());
	Place.Z = Map->GetData().GroundHeight(Place.X, Place.Y);
	SetActorLocationAndRotation(Map->WorldPosition(Place) + FVector(0.0, 0.0, CowBoxMiddle * Size), Turned, false, nullptr, ETeleportType::ResetPhysics);
	Doing = EDoing::Look;
	DoingTime = 2.f;
}

void ACow::Die()
{
	if (bDead)
	{
		return;
	}
	bDead = true;
	bBled = true;
	LetGo();
	LooseTime = 0.f;
	// Over to the side
	const double Side = Dice.FRand() < 0.5f ? 1.0 : -1.0;
	Box->AddAngularImpulseInDegrees(GetActorForwardVector() * (Side * 130.0), NAME_None, /*bVelChange*/ true);
}

void ACow::TakeHit(const FVector& Point, const FVector& Way, float Damage)
{
	if (AGore* Gore = AGore::Get(GetWorld()))
	{
		Gore->Hit(Point, Way, FMath::Clamp(Damage / 45.f, 0.3f, 1.6f), this);
	}
	bBled = true;
	if (bDead)
	{
		return;
	}
	Health -= Damage;
	if (Health <= 0.f)
	{
		Die();
	}
	else
	{
		Startle(Point - Way * 1500.0);
	}
}

void ACow::TakeBlast(const FVector& Location, float Power, double Radius)
{
	const FVector Way = GetMiddle() - Location;
	const double Share = Power * FMath::Clamp(1.0 - Way.Size() / Radius, 0.0, 1.0);
	if (Share <= 0.05)
	{
		return;
	}
	Health -= static_cast<float>(Share) * 500.f;
	if (Health <= 0.f)
	{
		Die();
		LetGo();
		Box->AddImpulse(Way.GetSafeNormal() * (900.0 * Share) + FVector(0.0, 0.0, 550.0 * Share), NAME_None, /*bVelChange*/ true);
		if (AGore* Gore = AGore::Get(GetWorld()))
		{
			Gore->Hit(GetMiddle(), Way.GetSafeNormal(), 2.f, this);
		}
	}
}

// ---- The body ----

void ACow::Animate(float DeltaSeconds)
{
	const float Size = bGoat ? GoatSize : 1.f;
	Acting.Time += DeltaSeconds;
	const auto Ease = [DeltaSeconds](float& Value, float Wanted, float Rate) { Value = FMath::FInterpTo(Value, Wanted, DeltaSeconds, Rate); };
	Ease(Acting.Dead, bDead ? 1.f : 0.f, 3.f);
	Ease(Acting.Lie, Doing == EDoing::Lie && !bLoose ? 1.f : 0.f, 1.1f);
	Ease(Acting.Graze, Doing == EDoing::Graze && !bLoose ? 1.f : 0.f, 1.4f);
	Ease(Acting.Walk, FMath::Clamp(Pace / (55.f * Size), 0.f, 1.f), 6.f);
	Ease(Acting.Run, FMath::Clamp((Pace / Size - 110.f) / 260.f, 0.f, 1.f), 5.f);
	Ease(Acting.LookYaw, WantedLook, 2.f);

	// The further away, the less often. Behind the camera only now and then
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	int32 Every = 1;
	if (Player && Player->PlayerCameraManager)
	{
		const FVector Way = GetMiddle() - Player->PlayerCameraManager->GetCameraLocation();
		const double Far = Way.Size();
		const bool bBehind = Far > 400.0 && FVector::DotProduct(Way, Player->PlayerCameraManager->GetCameraRotation().Vector()) < 0.35 * Far;
		Every = bBehind ? 20 : Far > 14000.0 ? 10 : Far > 6500.0 ? 5 : Far > 3000.0 ? 2 : 1;
	}
	if (++Frame % Every == 0)
	{
		BendSkin(CattlePose::Make(Acting));
	}
}

void ACow::BendSkin(const FCattlePose& Pose)
{
	constexpr int32 NumBones = FCattlePose::NumBones;
	const double Size = bGoat ? GoatSize : 1.0;
	FQuat Rotation[NumBones];
	FVector Place[NumBones];
	for (int32 Bone = 0; Bone < NumBones; ++Bone)
	{
		const FQuat Own = FRotator(Pose.Pitch[Bone], Pose.Yaw[Bone], Pose.Roll[Bone]).Quaternion();
		const FVector Joint(Joints[Bone]);
		const int32 Parent = CattlePose::ParentOf(Bone);
		if (Parent < 0)
		{
			Rotation[Bone] = Own;
			Place[Bone] = Joint - FVector(0.0, 0.0, Pose.Down * Size);
			continue;
		}
		FVector Way = Joint - FVector(Joints[Parent]);
		if (Bone == static_cast<int32>(ECattleBone::Neck))
		{
			Way += FVector(0.7, 0.0, -0.7) * (Pose.Stretch * Size);
		}
		else if (Bone == static_cast<int32>(ECattleBone::Head))
		{
			Way += FVector(0.9, 0.0, 0.43) * (Pose.Stretch * Size);
		}
		Rotation[Bone] = Rotation[Parent] * Own;
		Place[Bone] = Place[Parent] + Rotation[Parent].RotateVector(Way);
	}

	// Whoever stands, stands on the hoof that is lowest
	if (Acting.Dead < 0.02f && Acting.Lie < 0.02f)
	{
		double Lowest = UE_BIG_NUMBER;
		for (const ECattleBone Bone : { ECattleBone::FrontLowL, ECattleBone::FrontLowR, ECattleBone::BackLowL, ECattleBone::BackLowR })
		{
			const int32 Leg = static_cast<int32>(Bone);
			const FVector Hoof(3.0 * Size, 0.0, -static_cast<double>(Joints[Leg].Z));
			Lowest = FMath::Min(Lowest, (Place[Leg] + Rotation[Leg].RotateVector(Hoof)).Z);
		}
		for (FVector& Each : Place)
		{
			Each.Z -= Lowest;
		}
	}

	// Every bone as three axes and a place: a few multiplications for each vertex
	FVector AxisX[NumBones], AxisY[NumBones], AxisZ[NumBones], Offset[NumBones];
	for (int32 Bone = 0; Bone < NumBones; ++Bone)
	{
		AxisX[Bone] = Rotation[Bone].RotateVector(FVector(1.0, 0.0, 0.0));
		AxisY[Bone] = Rotation[Bone].RotateVector(FVector(0.0, 1.0, 0.0));
		AxisZ[Bone] = Rotation[Bone].RotateVector(FVector(0.0, 0.0, 1.0));
		const FVector Joint(Joints[Bone]);
		Offset[Bone] = Place[Bone] - (AxisX[Bone] * Joint.X + AxisY[Bone] * Joint.Y + AxisZ[Bone] * Joint.Z);
	}
	const int32 NumVertices = RestPositions.Num();
	BentPositions.SetNum(NumVertices);
	BentNormals.SetNum(NumVertices);
	for (int32 Index = 0; Index < NumVertices; ++Index)
	{
		const uint8* Skin = Model->Skin + Index * 3;
		const int32 BoneA = Skin[0], BoneB = Skin[1];
		const FVector& P = RestPositions[Index];
		const FVector& N = RestNormals[Index];
		BentPositions[Index] = Offset[BoneA] + AxisX[BoneA] * P.X + AxisY[BoneA] * P.Y + AxisZ[BoneA] * P.Z;
		BentNormals[Index] = AxisX[BoneA] * N.X + AxisY[BoneA] * N.Y + AxisZ[BoneA] * N.Z;
		if (Skin[2] > 0)
		{
			const double Part = Skin[2] / 255.0;
			const FVector InB = Offset[BoneB] + AxisX[BoneB] * P.X + AxisY[BoneB] * P.Y + AxisZ[BoneB] * P.Z;
			const FVector NormalB = AxisX[BoneB] * N.X + AxisY[BoneB] * N.Y + AxisZ[BoneB] * N.Z;
			BentPositions[Index] += (InB - BentPositions[Index]) * Part;
			BentNormals[Index] += (NormalB - BentNormals[Index]) * Part;
		}
	}
	Body->UpdateMeshSection(0, BentPositions, BentNormals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
}
