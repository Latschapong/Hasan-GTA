// Grand Theft Automechatroniker

#include "MissionCast.h"
#include "AutoModel.h"
#include "CrashEffects.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanWeapons.h"
#include "PersonActing.h"
#include "PersonModels.h"
#include "StreetPeople.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/GasBottle.inl"
#include "ModelData/Grinder.inl"
#include "ModelData/WeedBurner.inl"

namespace
{
	/** Through the door of a car (s) */
	constexpr float MateDoorTime = 1.05f;
	/** Middle of the body above the ground */
	constexpr double MateHalfHeight = 92.0;
	/** Front end of the weed burner, measured from the hand */
	const FVector BurnerNozzle(94.0, 0.0, -18.0);
	/** Beside the right door, measured from the middle of the car */
	const FVector MateDoorPlace(-66.0, 150.0, 0.0);
	constexpr float MateGroundTime = 20.f;
}

AMate* AMate::Make(UWorld* World, int32 Kind, const FVector& Ground, float Yaw, int32 InGun)
{
	AStreetPeople* Street = AStreetPeople::Get(World);
	if (!Street)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AMate* Mate = World->SpawnActor<AMate>(AMate::StaticClass(), Ground + FVector(0.0, 0.0, MateHalfHeight), FRotator(0.0, Yaw, 0.0), Params);
	if (!Mate)
	{
		return nullptr;
	}
	Mate->Setup(Street, Kind, 0, ETemper::Brave, InGun, FWalkway(), 0, 1);
	// Everybody else is a bit larger or smaller each time, but there is only one Kevin
	Mate->Size = 1.f;
	Mate->Body->SetPerson(Kind, 0, 1.f);
	Mate->Toughness = 5.f;
	Mate->GroundTime = MateGroundTime;
	Street->Adopt(Mate);
	return Mate;
}

bool AMate::IsKevin() const
{
	return &Body->GetPerson() == &PersonModels::Get(PersonModels::Kevin);
}

void AMate::Destroyed()
{
	if (AHasanCar* Car = Ride.Get())
	{
		if (Car->GetPassenger() == this)
		{
			Car->SetPassenger(nullptr);
		}
	}
	Super::Destroyed();
}

void AMate::Stay(const FVector* NewFace)
{
	Order = EOrder::Stay;
	bFaces = NewFace != nullptr;
	Face = NewFace ? *NewFace : FVector::ZeroVector;
	bAims = false;
}

void AMate::Follow()
{
	Order = EOrder::Follow;
	bAims = false;
}

void AMate::WalkTo(const TArray<FVector>& NewPoints, float Speed)
{
	Order = EOrder::Walk;
	Points = NewPoints;
	PointsSpeed = Speed;
	bAims = false;
}

void AMate::PutAt(const FVector& Ground, float Yaw)
{
	if (bInSeat)
	{
		StepOut();
	}
	GetCharacterMovement()->StopMovementImmediately();
	SetActorLocationAndRotation(Ground + FVector(0.0, 0.0, MateHalfHeight), FRotator(0.0, Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
	GroundTime = MateGroundTime;
	Stay();
	if (bSitsDown)
	{
		bSitsDown = false;
		StandAct = EPersonAct::None;
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
}

void AMate::SitAt(const FVector& Ground, float Yaw)
{
	if (!IsUpright())
	{
		return;
	}
	PutAt(Ground, Yaw);
	bSitsDown = true;
	StandAct = EPersonAct::Lounge;
	// The furniture would push him out
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
}

void AMate::PutInCar(AHasanCar* Car)
{
	if (!Car || !IsUpright())
	{
		return;
	}
	if (bInSeat)
	{
		StepOut();
	}
	Follow();
	Ride = Car;
	Car->SetPassenger(this);
	RideTime = -1.f;
	SitIn(Car, Car->GetSeatPlace(1.f));
}

void AMate::TakeWheel(AHasanCar* Car)
{
	if (!Car || !IsUpright())
	{
		return;
	}
	if (bInSeat)
	{
		StepOut();
	}
	Stay();
	Ride = Car;
	RideTime = -1.f;
	SitIn(Car, Car->GetSeatPlace(-1.f));
}

void AMate::GetOut()
{
	if (IsRiding() && Ride.IsValid())
	{
		bGetsOut = true;
		RideTime = 0.f;
		Ride->ThrowDoorOpen(1);
	}
}

void AMate::Talk(float Seconds, bool bLoud)
{
	TalkTime = Seconds;
	bLoudTalk = bLoud;
}

void AMate::LookTo(const FVector& Place, float Seconds)
{
	LookPlace = Place;
	LookTime = Seconds;
}

void AMate::Hold(EMateThing NewThing)
{
	if (Thing == NewThing)
	{
		return;
	}
	Thing = NewThing;
	bBurns = false;
	const auto MakeMesh = [this]()
	{
		UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this);
		Mesh->SetupAttachment(Body);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->RegisterComponent();
		return Mesh;
	};
	if (!ThingMesh)
	{
		ThingMesh = MakeMesh();
		BottleMesh = MakeMesh();
		AutoModels::Build(BottleMesh, AutoData_GasBottle::Model);
	}
	ThingMesh->SetVisibility(Thing != EMateThing::None);
	BottleMesh->SetVisibility(Thing == EMateThing::Burner);
	if (Thing != EMateThing::None)
	{
		ThingMesh->ClearAllMeshSections();
		AutoModels::Build(ThingMesh, Thing == EMateThing::Burner ? AutoData_WeedBurner::Model : Thing == EMateThing::Grinder ? AutoData_Grinder::Model : AutoModels::CarWheel());
	}
}

void AMate::Burn(const FVector* Target)
{
	const bool bNew = Target && !bBurns;
	bBurns = Target != nullptr && Thing == EMateThing::Burner;
	BurnTarget = Target ? *Target : FVector::ZeroVector;
	if (bNew && bBurns)
	{
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Ignite, GetActorLocation(), 0.9f);
		HissPause = 0.9f;
	}
}

void AMate::AimAt(const FVector& Target, bool bFire)
{
	if (GunSlot <= 0 || !IsUpright())
	{
		return;
	}
	if (bInSeat)
	{
		MakeGun();
		GunMesh->SetVisibility(true);
		bAims = true;
		AimTarget = Target;
		return;
	}
	if (!bGunOut)
	{
		PullOutGun();
		LineTime = 0.f;
	}
	bAims = true;
	AimTarget = Target;
	if (bFire)
	{
		FireGun(Target);
	}
}

void AMate::React(AActor* By, bool bWithGun)
{
	// Hurts, but the plan goes on
	if (IsUpright() && !bInSeat)
	{
		Enter(ECitizenState::Stroll);
	}
}

// ---------------------------------------------------------------------------------------------
// In Hasan's car
// ---------------------------------------------------------------------------------------------

void AMate::StepOut()
{
	AHasanCar* Car = Ride.Get();
	RideTime = -1.f;
	bInSeat = false;
	if (bAims)
	{
		bAims = false;
		GunMesh->SetVisibility(false);
	}
	if (Car && Car->GetPassenger() == this)
	{
		Car->SetPassenger(nullptr);
	}
	Ride = nullptr;
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	SetActorRotation(FRotator(0.0, GetActorRotation().Yaw, 0.0));
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Enter(ECitizenState::Stroll);
}

void AMate::MoveThroughDoor(float DeltaSeconds)
{
	const AHasanCar* Car = Ride.Get();
	RideTime += DeltaSeconds;
	if (!Car)
	{
		StepOut();
		return;
	}
	const float Part = FMath::Clamp(RideTime / MateDoorTime, 0.f, 1.f);
	const float In = bGetsOut ? 1.f - Part : Part;
	// Down under the roof while beside the car, then across onto the seat, and the legs come in last
	const FVector Seat = Car->GetSeatPlace(1.f);
	const FVector Outside(MateDoorPlace.X, MateDoorPlace.Y, HasanCarShape::GroundHeight + MateHalfHeight);
	const double Aside = FMath::SmoothStep(0.f, 0.72f, In);
	const double Down = FMath::SmoothStep(0.1f, 0.62f, In);
	const double LegsIn = FMath::SmoothStep(0.62f, 1.f, In);
	SetActorRelativeLocation(FVector(FMath::Lerp(Outside.X, Seat.X, Aside), FMath::Lerp(Outside.Y, Seat.Y, Aside), FMath::Lerp(Outside.Z, Seat.Z, Down)));
	SetActorRelativeRotation(FRotator(0.0, 86.0 * (1.0 - LegsIn), 0.0));
	Body->Acting.SetAct(In > 0.55f ? EPersonAct::Sit : EPersonAct::None);
	if (Part >= 1.f)
	{
		RideTime = -1.f;
		if (bGetsOut)
		{
			StepOut();
		}
	}
}

void AMate::FollowHasan(float DeltaSeconds)
{
	const AHasanCharacter* Hasan = GetHasan();
	if (!Hasan || !People.IsValid())
	{
		return;
	}
	AHasanCar* His = nullptr;
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		if (It->IsDrivenBy(Hasan))
		{
			His = *It;
			break;
		}
	}

	// ---- In the seat: stays there until he gets out ----
	if (bInSeat)
	{
		const AHasanCar* Car = Ride.Get();
		if (RideTime < 0.f && Car && His != Car && FMath::Abs(Car->GetSpeedKmh()) < 6.f && Car->GetActorUpVector().Z > 0.4)
		{
			bGetsOut = true;
			RideTime = 0.f;
			Ride->ThrowDoorOpen(1);
		}
		return;
	}

	FVector Goal = People->GetHasanPlace();
	double Near = 230.0;
	if (His && !His->IsWrecked() && !His->IsRidingAlong() && (!His->GetPassenger() || His->GetPassenger() == this))
	{
		// First beside the car, then along it to the right door
		const FTransform& Place = His->GetActorTransform();
		const FVector Local = Place.InverseTransformPosition(GetActorLocation());
		FVector Next = MateDoorPlace;
		if (Local.Y < 100.0)
		{
			Next = FVector(Local.X > 0.0 ? 290.0 : -290.0, FMath::Abs(Local.X) > 230.0 ? 160.0 : Local.Y, 0.0);
		}
		Goal = Place.TransformPosition(Next);
		Near = 25.0;
		if ((Local - MateDoorPlace).Size2D() < 75.0 && FMath::Abs(His->GetSpeedKmh()) < 7.f)
		{
			Ride = His;
			His->SetPassenger(this);
			His->ThrowDoorOpen(1);
			SitIn(His, FVector(MateDoorPlace.X, MateDoorPlace.Y, HasanCarShape::GroundHeight + MateHalfHeight));
			Body->Acting.SetAct(EPersonAct::None);
			bGetsOut = false;
			RideTime = 0.f;
			return;
		}
	}
	const FVector Way = Goal - GetActorLocation();
	const double Far = Way.Size2D();
	if (Far > Near)
	{
		WantedWay = Way.GetSafeNormal2D();
		WantedSpeed = bQuiet ? 130.f : Far > 700.0 ? 560.f : Far > 380.0 || (His && Far > 120.0) ? 380.f : 170.f;
	}
	else if (!His)
	{
		bFacing = true;
		FacePlace = People->GetHasanPlace();
	}
}

void AMate::WalkAlong()
{
	while (Points.Num() > 0 && (Points[0] - GetActorLocation()).Size2D() < (Points.Num() > 1 ? 60.0 : 28.0))
	{
		Points.RemoveAt(0);
	}
	if (Points.Num() == 0)
	{
		Order = EOrder::Stay;
		return;
	}
	const FVector Way = Points[0] - GetActorLocation();
	WantedWay = Way.GetSafeNormal2D();
	// The last steps slower, so that nobody runs past it
	WantedSpeed = Points.Num() > 1 ? PointsSpeed : FMath::Min(PointsSpeed, 90.f + 2.2f * static_cast<float>(Way.Size2D()));
}

// ---------------------------------------------------------------------------------------------

void AMate::WaitForGround(float DeltaSeconds)
{
	if (GroundTime <= 0.f)
	{
		return;
	}
	GroundTime -= DeltaSeconds;
	const FVector Here = GetActorLocation();
	const FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(MateGround), /*bTraceComplex*/ false, this);
	FHitResult Hit;
	const bool bGround = bSitsDown || GroundTime <= 0.f || GetWorld()->LineTraceSingleByObjectType(Hit, Here, Here - FVector(0.0, 0.0, 400.0), FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams);
	if (!bGround && !bHangs)
	{
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->DisableMovement();
		bHangs = true;
	}
	else if (bGround)
	{
		GroundTime = 0.f;
		if (bHangs && !bSitsDown)
		{
			GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		}
		bHangs = false;
	}
}

bool AMate::Act(float DeltaSeconds)
{
	TalkTime -= DeltaSeconds;
	LookTime -= DeltaSeconds;
	UpdateThing(DeltaSeconds);
	if (bInSeat)
	{
		if (RideTime >= 0.f)
		{
			MoveThroughDoor(DeltaSeconds);
			return true;
		}
		if (!Ride.IsValid() || Ride->IsWrecked() || State != ECitizenState::Held)
		{
			return false; // thrown out: see ACitizen
		}
		if (Order == EOrder::Follow)
		{
			FollowHasan(DeltaSeconds);
		}
		if (bAims)
		{
			// See ACitizen::UpdateGun, which knows nothing about seats
			GunRaised = 1.f;
			Danger = AimTarget;
			const FTransform Hand = Body->GetRightHand();
			GunMesh->SetWorldLocationAndRotation(Hand.GetLocation(), Hand.GetRotation());
		}
		if (LookTime > 0.f)
		{
			Body->LookAt(LookPlace);
		}
		else
		{
			Body->StopLooking();
		}
		return true;
	}
	if (!IsUpright() || State == ECitizenState::Held || State == ECitizenState::GetUp)
	{
		return false;
	}
	if (!bAims && State != ECitizenState::Stroll)
	{
		Enter(ECitizenState::Stroll);
	}
	WaitForGround(DeltaSeconds);

	bFacing = false;
	switch (Order)
	{
	case EOrder::Follow:
		FollowHasan(DeltaSeconds);
		break;
	case EOrder::Walk:
		WalkAlong();
		break;
	case EOrder::Stay:
		bFacing = bFaces;
		FacePlace = Face;
		break;
	}
	if (bBurns || bAims)
	{
		bFacing = true;
		FacePlace = bAims ? AimTarget : BurnTarget;
	}
	if (LookTime > 0.f)
	{
		Body->LookAt(LookPlace);
	}
	else
	{
		Body->StopLooking();
	}
	if (bAims)
	{
		GunRaised = 1.f;
		Body->AimGun(1.f, AimTarget);
	}
	else if (!bInSeat)
	{
		const bool bStands = WantedSpeed <= 0.f;
		const bool bWave = TalkTime > 0.f && bLoudTalk && !bSitsDown && Thing == EMateThing::None && StandAct == EPersonAct::None;
		Body->Acting.SetAct(Thing == EMateThing::Wheel ? EPersonAct::Fiddle : bWave ? EPersonAct::Scold : bStands ? StandAct : EPersonAct::None);
	}
	return true;
}

void AMate::UpdateThing(float DeltaSeconds)
{
	if (Thing == EMateThing::None || !ThingMesh)
	{
		return;
	}
	if (!IsUpright())
	{
		Hold(EMateThing::None);
		return;
	}
	const FQuat Turn = GetActorQuat();
	if (Thing == EMateThing::Wheel)
	{
		ThingMesh->SetWorldTransform(FTransform(Turn * FRotator(0.0, 90.0, 12.0).Quaternion(), GetActorLocation() + Turn.RotateVector(FVector(43.0, 0.0, 3.0))));
		return;
	}
	if (bBurns)
	{
		// The same as with a gun: the arm goes where they point it
		GunRaised = 1.f;
		Danger = BurnTarget;
	}
	const FTransform Hand = Body->GetRightHand();
	// Not in use, it hangs down in front of the leg
	const FQuat HandTurn = bBurns || Thing == EMateThing::Grinder ? Hand.GetRotation() : Turn * FRotator(-38.0, 0.0, 0.0).Quaternion();
	ThingMesh->SetWorldLocationAndRotation(Hand.GetLocation(), HandTurn);
	BottleMesh->SetWorldLocationAndRotation(GetActorLocation() + Turn.RotateVector(FVector(-3.0, 0.0, 46.0)), Turn);
	if (!bBurns)
	{
		return;
	}
	FlamePause -= DeltaSeconds;
	HissPause -= DeltaSeconds;
	if (HissPause <= 0.f)
	{
		HissPause = 0.75f;
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Ignite, GetActorLocation(), 0.5f);
	}
	if (ACrashEffects* Effects = FlamePause <= 0.f ? ACrashEffects::Get(GetWorld()) : nullptr)
	{
		FlamePause = 0.022f;
		const FVector Nozzle = Hand.GetLocation() + HandTurn.RotateVector(BurnerNozzle);
		const FVector Way = (HandTurn.GetForwardVector() + FMath::VRand() * 0.09).GetSafeNormal();
		Effects->AddFlame(Nozzle + Way * FMath::FRandRange(0.0, 60.0), Way * FMath::FRandRange(700.0, 1150.0) + GetVelocity(), FMath::FRandRange(9.f, 16.f));
	}
}
