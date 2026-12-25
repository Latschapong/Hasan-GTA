// Grand Theft Automechatroniker

#include "HasanBalance.h"
#include "Automechatroniker.h"
#include "Gore.h"
#include "GunSounds.h"
#include "HasanBodyComponent.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanClimb.h"
#include "HasanHealth.h"
#include "HasanSwim.h"
#include "HasanVelo.h"
#include "HasanMelee.h"
#include "HasanWeapons.h"
#include "PersonRagdoll.h"
#include "StreetPeople.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	/** How fast a man of his height tips over (1/s): the root of gravity through the height of his weight */
	constexpr double Tipping = 3.2;
	/** Pushes below this one (cm/s) only make him sway */
	constexpr double SmallPush = 75.0;
	/** The longest step he can save himself with, and how far his weight may be beside his feet (cm) */
	constexpr double LongestStep = 60.0;
	constexpr double WeightTooFar = 64.0;
	constexpr int32 MostSteps = 10;
	/** His weight is this high above the ground (cm) */
	constexpr double WeightHeight = 95.0;
	/** The arm reaches this far (cm) */
	constexpr double HoldReach = 74.0;

	/** Hit by a car that comes faster than this (cm/s) he flies, slower ones only push him away */
	constexpr double CarKnock = 420.0;
	/** How long he stays down once he lies still, and how long getting up takes */
	constexpr float LieStill = 0.45f;
	constexpr float GettingUpTime = 1.15f;

	FVector FlatOf(const FVector& V)
	{
		return FVector(V.X, V.Y, 0.0);
	}
}

UHasanBalanceComponent::UHasanBalanceComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // Hasan calls Update
}

// ---------------------------------------------------------------------------------------------
// Pushed
// ---------------------------------------------------------------------------------------------

void UHasanBalanceComponent::Push(const FVector& NewSpeed)
{
	Hasan = Cast<AHasanCharacter>(GetOwner());
	if (!Hasan || !Hasan->GetController() || Hasan->Body->IsBusyWithCar())
	{
		return;
	}
	// Somebody who can hardly stand falls more easily
	const FVector Flat = FlatOf(NewSpeed) * (1.0 + 0.5 * FMath::Square(1.0 - static_cast<double>(Hasan->Health->GetPart())));
	if (bFallen)
	{
		Hasan->Body->GetRagdoll().PushAll(Flat);
		return;
	}
	UCharacterMovementComponent* MoveComp = Hasan->GetCharacterMovement();
	if (bReeling)
	{
		Speed += Flat;
		CalmTime = 0.f;
		return;
	}
	if (Hasan->Velo->IsRiding())
	{
		// On two wheels there is no step to the side
		if (Flat.Size() > 1.6 * SmallPush)
		{
			Fall(Hasan->GetVelocity() + NewSpeed + FVector(0.0, 0.0, 60.0));
		}
		return;
	}
	if (Flat.Size() < SmallPush || !MoveComp->IsMovingOnGround() || Hasan->Body->IsTumbling() || Hasan->IsRolling() || Hasan->IsClimbing())
	{
		MoveComp->Velocity += Flat;
		return;
	}

	bReeling = true;
	GettingUp = 0.f;
	Hasan->Melee->Interrupt();
	Hasan->LoseControl();
	Weight = FlatOf(Hasan->GetActorLocation());
	Speed = FlatOf(Hasan->GetVelocity()) + Flat;
	ToldSpeed = FlatOf(Hasan->GetVelocity());
	double Ground = Hasan->GetActorLocation().Z - Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FindGround(Hasan->GetActorLocation(), Ground);
	for (int32 Foot = 0; Foot < 2; ++Foot)
	{
		Feet[Foot] = Hasan->Body->GetFootPlace(Foot == 0);
		Feet[Foot].Z = Ground;
	}
	Support = FlatOf(Feet[0] + Feet[1]) * 0.5;
	Stepping = -1;
	NumSteps = 0;
	CalmTime = ReelTime = 0.f;
	HoldHand = -1;
	HoldPause = 0.f;
	Stick = FVector::ZeroVector;
	// The leg on the side to which he is pushed goes first
	const FVector Way = Speed.GetSafeNormal();
	StartStep(FVector::DotProduct(Feet[0] - Feet[1], Way) > 0.0 ? 0 : 1);
}

void UHasanBalanceComponent::StartStep(int32 Foot)
{
	Stepping = Foot;
	StepPart = 0.f;
	++NumSteps;
	const double Fast = Speed.Size();
	StepTime = FMath::GetMappedRangeValueClamped(FVector2f(60.f, 320.f), FVector2f(0.29f, 0.19f), static_cast<float>(Fast));
	StepFrom = Feet[Foot];
	StepTo = Feet[Foot];
	// A foot that hurries does not land where it should
	const double Miss = FMath::Min(17.0, 1.0 + Fast * 0.05);
	StepTo += FVector(FMath::FRandRange(-Miss, Miss), FMath::FRandRange(-Miss, Miss), 0.0);
	// The first time his weight is still on both feet
	Support = NumSteps == 1 ? FlatOf(Feet[1 - Foot] * 0.6 + Feet[Foot] * 0.4) : FlatOf(Feet[1 - Foot]);
	Support += Speed.GetSafeNormal() * 6.0;
}

void UHasanBalanceComponent::Land()
{
	Feet[Stepping] = StepTo;
	Stepping = -1;
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Thud, StepTo, 0.12f);
}

void UHasanBalanceComponent::Reel(float DeltaSeconds)
{
	ReelTime += DeltaSeconds;
	UCharacterMovementComponent* MoveComp = Hasan->GetCharacterMovement();

	// ---- What really happened since the last picture: walls and cars stop him ----
	Weight = FlatOf(Hasan->GetActorLocation());
	const FVector Real = FlatOf(MoveComp->Velocity);
	const double Stopped = (ToldSpeed - Real).Size();
	if (Stopped > 25.0)
	{
		Speed = Real;
		if (Stopped > 190.0)
		{
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Thud, Hasan->GetActorLocation(), 0.6f);
			Hasan->ShakeCamera(0.2f);
			Hasan->Health->Hurt(static_cast<float>(Stopped - 150.0) * 0.03f);
		}
	}
	if (MoveComp->IsFalling())
	{
		Fall(Hasan->GetVelocity());
		return;
	}
	LookForHold();

	// ---- An inverted pendulum: his weight runs away from the feet, and the feet run after it ----
	const FVector Start = Weight;
	double Left = DeltaSeconds;
	while (Left > 0.0)
	{
		const double Step = FMath::Min(Left, 1.0 / 120.0);
		Left -= Step;
		// Where he must put a foot to come to rest
		const FVector Catch = Weight + Speed / Tipping;
		if (Stepping >= 0)
		{
			const int32 Foot = Stepping;
			StepPart = FMath::Min(1.f, StepPart + static_cast<float>(Step) / StepTime);
			// He aims the foot at the place where he will need it, and a bit further
			const double Remaining = (1.0 - StepPart) * StepTime;
			const FVector Way = Speed.GetSafeNormal();
			const FVector Then = Support + (Catch - Support) * FMath::Exp(Tipping * Remaining);
			FVector Wanted = Then + Way * 9.0;
			// Left stays left: the feet do not end up in the same place
			const FVector Side = Hasan->GetActorRightVector() * (Foot == 0 ? -1.0 : 1.0);
			const double Beside = FVector::DotProduct(Wanted - FlatOf(Feet[1 - Foot]), Side);
			Wanted += Side * (FMath::Max(0.0, 15.0 - Beside) * 0.7);
			const FVector Hip = Weight + Speed * Remaining;
			Wanted = Hip + (Wanted - Hip).GetClampedToMaxSize(LongestStep);
			if (StepPart < 0.75f)
			{
				const FVector Aim = FMath::VInterpTo(FlatOf(StepTo), Wanted, static_cast<float>(Step), 16.f);
				StepTo = FVector(Aim.X, Aim.Y, StepTo.Z);
			}
			if (StepPart >= 1.f)
			{
				double Ground = StepTo.Z;
				if (!FindGround(FVector(StepTo.X, StepTo.Y, Hasan->GetActorLocation().Z), Ground))
				{
					Fall(Speed + FVector(0.0, 0.0, 20.0)); // stepped into nothing
					return;
				}
				StepTo.Z = Ground;
				Land();
			}
		}

		if (Stepping < 0)
		{
			// Both feet down: he can shift his weight between them, and only between them
			const FVector A = FlatOf(Feet[0]);
			const FVector B = FlatOf(Feet[1]);
			const FVector Middle = (A + B) * 0.5;
			const FVector Wish = Catch + (Catch - Middle) * 0.7;
			const FVector Between = FMath::ClosestPointOnSegment(Wish, A, B);
			Support = Between + (Wish - Between).GetClampedToMaxSize(7.0);
			const FVector Nearest = FMath::ClosestPointOnSegment(Catch, A, B);
			const FVector Missing = Catch - Nearest;
			if (Missing.Size() > 9.0)
			{
				if (NumSteps >= MostSteps)
				{
					Fall(Speed);
					return;
				}
				// The one that is further behind
				StartStep(FVector::DotProduct(A - B, Missing) > 0.0 ? 1 : 0);
			}
		}

		Speed += (Weight - Support) * (Tipping * Tipping * Step);
		// The player leans against it, and a hand on the wall is worth a leg
		Speed += Stick * (150.0 * Step);
		Speed *= FMath::Exp(-(0.8 + 5.0 * HoldPart) * Step);
		Weight += Speed * Step;
		if ((Weight - Support).Size() > WeightTooFar * (1.0 + 0.5 * HoldPart))
		{
			Fall(Speed);
			return;
		}
	}
	ToldSpeed = DeltaSeconds > 0.f ? (Weight - Start) / DeltaSeconds : FVector::ZeroVector;
	MoveComp->Velocity = FVector(ToldSpeed.X, ToldSpeed.Y, MoveComp->Velocity.Z);

	CalmTime = Stepping < 0 && Speed.Size() < 22.0 ? CalmTime + DeltaSeconds : 0.f;
	if (CalmTime > 0.12f || ReelTime > 5.f)
	{
		UE_LOG(LogAuto, Log, TEXT("Hasan keeps his balance after %d steps"), NumSteps);
		StopReeling();
	}
}

void UHasanBalanceComponent::LookForHold()
{
	HoldPause -= GetWorld()->GetDeltaSeconds();
	const FVector Way = Speed.GetSafeNormal();
	if (HoldHand >= 0)
	{
		const FVector Shoulder = Hasan->GetActorLocation() + Hasan->GetActorRightVector() * (HoldHand == 0 ? -21.0 : 21.0) + FVector(0.0, 0.0, 45.0);
		if ((HoldPlace - Shoulder).Size() > HoldReach)
		{
			HoldHand = -1; // it slips off
			HoldPause = 0.25f;
		}
		return;
	}
	if (HoldPause > 0.f || Speed.Size() < 40.0)
	{
		return;
	}
	HoldPause = 0.06f;
	FCollisionObjectQueryParams Solid(ECC_WorldStatic);
	Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
	Solid.AddObjectTypesToQuery(ECC_PhysicsBody);
	const FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(HasanHold), /*bTraceComplex*/ false, Hasan);
	// Shoulder height for walls, hip height for cars and railings
	for (const double Height : { 30.0, -12.0 })
	{
		const FVector From = Hasan->GetActorLocation() + FVector(0.0, 0.0, Height);
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByObjectType(Hit, From, From + Way * (HoldReach + 6.0), Solid, TraceParams) && FVector::DotProduct(Hit.ImpactNormal, Way) < -0.35)
		{
			HoldHand = FVector::DotProduct(Hit.ImpactPoint - From, Hasan->GetActorRightVector()) < 0.0 ? 0 : 1;
			HoldPlace = Hit.ImpactPoint + Hit.ImpactNormal * 2.0;
			return;
		}
	}
}

void UHasanBalanceComponent::StopReeling()
{
	bReeling = false;
	HoldHand = -1;
	Hasan->GetCharacterMovement()->Velocity = FVector::ZeroVector;
	Hasan->FindFeet();
}

// ---------------------------------------------------------------------------------------------
// Falling
// ---------------------------------------------------------------------------------------------

void UHasanBalanceComponent::Fall(const FVector& Velocity)
{
	Hasan = Cast<AHasanCharacter>(GetOwner());
	if (!Hasan || Hasan->Body->IsBusyWithCar() || Hasan->Swim->IsSwimming())
	{
		return; // the water holds him
	}
	if (bFallen)
	{
		Hasan->Body->GetRagdoll().PushAll(Velocity);
		FallenTime = FMath::Min(FallenTime, 0.3f);
		return;
	}
	Hasan->Velo->ThrowOff(Velocity);
	Hasan->Climb->Cancel();
	Hasan->Melee->Interrupt();
	Hasan->LoseControl();
	bReeling = false;
	bFallen = true;
	GettingUp = 0.f;
	HoldHand = -1;
	FallenTime = RestTime = 0.f;
	SinceImpact = 1.f;
	Hasan->Body->Collapse(Velocity);
	if (NumSteps > 0)
	{
		// The feet are stuck somewhere, the upper body goes on
		FPersonRagdoll& Doll = Hasan->Body->GetRagdoll();
		Doll.Push(Doll.GetPoint(FPersonRagdoll::Neck), FlatOf(Velocity).GetSafeNormal() * 90.0, 70.0);
	}
	NumSteps = 0;
	Hasan->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hasan->GetCharacterMovement()->StopMovementImmediately();
	Hasan->GetCharacterMovement()->DisableMovement();
	UE_LOG(LogAuto, Log, TEXT("Hasan falls at %d cm/s"), FMath::RoundToInt32(Velocity.Size()));
}

void UHasanBalanceComponent::Lie(float DeltaSeconds)
{
	const FPersonRagdoll& Doll = Hasan->Body->GetRagdoll();
	FallenTime += DeltaSeconds;
	SinceImpact += DeltaSeconds;

	// ---- The character goes along. Near the ground it stays as high as if he were standing, for the camera ----
	const double Half = Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Middle = Doll.GetMiddle();
	FVector Place = Middle;
	double Ground = 0.0;
	if (FindGround(Middle + FVector(0.0, 0.0, 30.0), Ground))
	{
		Place.Z = FMath::Max(Middle.Z, Ground + Half + 2.0);
	}
	const FVector Now = Hasan->GetActorLocation();
	Place.Z = FMath::Lerp(Now.Z, Place.Z, 1.0 - FMath::Exp(-14.0 * DeltaSeconds));
	Hasan->SetActorLocation(Place, false, nullptr, ETeleportType::TeleportPhysics);

	FVector HitPlace;
	FVector HitNormal;
	const float Impact = Doll.GetImpact(HitPlace, HitNormal);
	if (Impact > 330.f && SinceImpact > 0.2f)
	{
		SinceImpact = 0.f;
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Thud, HitPlace, FMath::Clamp(Impact / 900.f, 0.3f, 1.f));
		Hasan->ShakeCamera(FMath::Clamp(Impact / 2600.f, 0.1f, 0.5f));
		if (Impact > 640.f)
		{
			Hasan->Health->Hurt((Impact - 560.f) * 0.03f);
			Hasan->Body->AddWound(HitPlace, 2.6f);
			if (AGore* Gore = AGore::Get(GetWorld()))
			{
				Gore->Drip(HitPlace, HitNormal * 90.0, 4, 0.8f);
			}
		}
	}

	RestTime = Doll.GetSpeed() < 60.0 ? RestTime + DeltaSeconds : 0.f;
	if (Hasan->GetDownTime() < 0.f && !Hasan->Health->IsDown() && ((RestTime > LieStill && FallenTime > 0.9f) || FallenTime > 9.f))
	{
		GetUp();
	}
}

void UHasanBalanceComponent::GetUp()
{
	const FPersonRagdoll& Doll = Hasan->Body->GetRagdoll();
	const bool bOnBack = !Doll.LiesOnBelly();
	const FVector Spine = Doll.GetSpine();
	const double Yaw = (bOnBack ? -Spine : Spine).Rotation().Yaw;
	const double Half = Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FVector Stand = Doll.GetMiddle() + FVector(0.0, 0.0, Half);
	double Ground = 0.0;
	if (FindGround(Doll.GetMiddle() + FVector(0.0, 0.0, 40.0), Ground))
	{
		Stand.Z = Ground + Half + 2.0;
	}
	const FRotator Turned(0.0, Yaw, 0.0);
	Hasan->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	// Beside the car, not in it
	GetWorld()->FindTeleportSpot(Hasan, Stand, Turned);
	Hasan->SetActorLocationAndRotation(Stand, Turned, false, nullptr, ETeleportType::TeleportPhysics);
	Hasan->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Hasan->Body->Recover(GettingUpTime);
	bFallen = false;
	GettingUp = GettingUpTime;
}

void UHasanBalanceComponent::Stop()
{
	if (bFallen)
	{
		Hasan->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Hasan->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		Hasan->Body->Recover(0.f);
	}
	if (Hasan && IsBusy())
	{
		Hasan->FindFeet();
	}
	bFallen = bReeling = false;
	GettingUp = 0.f;
	Shown = 0.f;
	HoldHand = -1;
}

// ---------------------------------------------------------------------------------------------
// Every picture
// ---------------------------------------------------------------------------------------------

void UHasanBalanceComponent::Update(float DeltaSeconds)
{
	Hasan = Cast<AHasanCharacter>(GetOwner());
	if (!Hasan || DeltaSeconds <= 0.f)
	{
		return;
	}
	if (Hasan->Body->IsBusyWithCar())
	{
		SafeFromCars = FMath::Max(SafeFromCars, 0.7f);
	}
	UpdateCars(DeltaSeconds);
	if (bReeling)
	{
		Reel(DeltaSeconds);
		Stick = FVector::ZeroVector; // comes anew with every picture
	}
	if (bFallen)
	{
		Lie(DeltaSeconds);
	}
	else if (GettingUp > 0.f)
	{
		GettingUp -= DeltaSeconds;
		if (GettingUp <= 0.f)
		{
			Hasan->FindFeet();
		}
	}
	ShowPose(DeltaSeconds);
}

void UHasanBalanceComponent::ShowPose(float DeltaSeconds)
{
	Shown = bFallen ? 0.f : FMath::FInterpConstantTo(Shown, bReeling ? 1.f : 0.f, DeltaSeconds, bReeling ? 11.f : 3.6f);
	HoldPart = FMath::FInterpConstantTo(HoldPart, bReeling && HoldHand >= 0 ? 1.f : 0.f, DeltaSeconds, 8.f);
	if (Shown <= 0.f)
	{
		LeanNow = LeanChange = FVector2D::ZeroVector;
		Flail = 0.f;
		Hasan->Body->SetBalance(FBalancePose());
		return;
	}

	// The body leans from the feet to the weight; the chest gets there first and swings back
	FVector2D Wanted = FVector2D::ZeroVector;
	if (bReeling)
	{
		const FVector Local = Hasan->GetActorTransform().InverseTransformVectorNoScale((Weight - Support) * 0.8 + Speed * 0.07);
		Wanted = FVector2D(FMath::RadiansToDegrees(FMath::Atan2(Local.X, WeightHeight)), FMath::RadiansToDegrees(FMath::Atan2(Local.Y, WeightHeight)));
	}
	double Left = FMath::Min(DeltaSeconds, 0.1f);
	while (Left > 0.0)
	{
		const double Step = FMath::Min(Left, 1.0 / 120.0);
		Left -= Step;
		LeanChange += ((Wanted - LeanNow) * 190.0 - LeanChange * 15.0) * Step;
		LeanNow += LeanChange * Step;
	}
	const float Trouble = FMath::Clamp(static_cast<float>(LeanNow.Size() / 17.0 + Speed.Size() / 420.0), 0.f, 1.f);
	Flail = FMath::FInterpTo(Flail, bReeling ? Trouble : 0.f, DeltaSeconds, bReeling ? 13.f : 4.f);

	FBalancePose Pose;
	Pose.Amount = Shown;
	Pose.Lean = LeanNow;
	Pose.Flail = Flail;
	Pose.Seconds = ReelTime;
	for (int32 Foot = 0; Foot < 2; ++Foot)
	{
		Pose.Feet[Foot] = Feet[Foot];
		if (Foot == Stepping)
		{
			const double Part = FMath::SmoothStep(0.0, 1.0, static_cast<double>(StepPart));
			Pose.Feet[Foot] = FMath::Lerp(StepFrom, StepTo, Part);
			Pose.Lift[Foot] = FMath::Sin(UE_PI * StepPart) * FMath::Clamp(6.f + static_cast<float>(Speed.Size()) * 0.04f, 6.f, 17.f);
		}
	}
	Pose.HoldHand = HoldHand;
	Pose.HoldPart = HoldPart;
	Pose.HoldPlace = HoldPlace;
	Hasan->Body->SetBalance(Pose);
}

bool UHasanBalanceComponent::FindGround(const FVector& Place, double& OutZ) const
{
	FHitResult Hit;
	const FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(HasanGround), /*bTraceComplex*/ false, Hasan);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Place, Place - FVector(0.0, 0.0, 190.0), FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams))
	{
		OutZ = Hit.ImpactPoint.Z;
		return true;
	}
	return false;
}

// ---------------------------------------------------------------------------------------------
// Cars that do not brake for him
// ---------------------------------------------------------------------------------------------

void UHasanBalanceComponent::UpdateCars(float DeltaSeconds)
{
	SafeFromCars -= DeltaSeconds;
	SinceCar += DeltaSeconds;
	const AStreetPeople* People = AStreetPeople::Get(GetWorld());
	if (!People || SafeFromCars > 0.f || Hasan->GetDownTime() >= 0.f || Hasan->Body->IsSitting() || Hasan->Body->IsBusyWithCar() || !Hasan->GetController())
	{
		return;
	}
	const FVector Middle = bFallen ? Hasan->Body->GetRagdoll().GetMiddle() : Hasan->GetActorLocation();
	const double Half = Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	for (const TWeakObjectPtr<AHasanCar>& Pointer : People->GetFastCars())
	{
		AHasanCar* Car = Pointer.Get();
		if (!Car || (Car->GetActorLocation() - Middle).Size() > 420.0)
		{
			continue;
		}
		const FTransform Place = Car->GetActorTransform();
		const FVector CarSpeed = Car->GetVelocity();
		const FVector Local = Place.InverseTransformPositionNoScale(Middle);
		const FVector& Size = HasanCarShape::BodyExtent;
		const double Margin = bFallen ? 4.0 : 40.0;
		// On the bonnet or on the roof he only rides along
		const double Lowest = bFallen ? Local.Z : Local.Z - Half;
		if (FMath::Abs(Local.X) > Size.X + Margin || FMath::Abs(Local.Y) > Size.Y + Margin || Lowest > 5.0 || Local.Z < -140.0)
		{
			continue;
		}
		if (bFallen)
		{
			if (CarSpeed.Size() > 250.0 && SinceCar > 0.3f && FallenTime > 0.3f)
			{
				// Under the wheels
				SinceCar = 0.f;
				Hasan->Health->Hurt(24.f);
				Hasan->Body->AddWound(Middle, 5.f);
				Hasan->Body->GetRagdoll().PushAll(CarSpeed * 0.25 + FVector(0.0, 0.0, 70.0));
				UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Splat, Middle, 0.7f);
			}
			continue;
		}

		// ---- Which side of it hits him, and how fast does that side come? ----
		const FVector OwnSpeed = Place.InverseTransformVectorNoScale(CarSpeed - Hasan->GetVelocity());
		const FVector Side = Size.X - FMath::Abs(Local.X) < Size.Y - FMath::Abs(Local.Y) ? FVector(FMath::Sign(Local.X), 0.0, 0.0) : FVector(0.0, FMath::Sign(Local.Y), 0.0);
		// Running into a car is his own fault: only what the car itself does counts
		const double Closing = FMath::Min(FVector::DotProduct(OwnSpeed, Side), FVector::DotProduct(Place.InverseTransformVectorNoScale(CarSpeed), Side));
		if (Closing < 90.0 || SinceCar < 0.6f)
		{
			continue;
		}
		SinceCar = 0.f;
		const FVector Out = Place.TransformVectorNoScale(Side).GetSafeNormal2D();
		const FVector Contact = Middle - Out * 22.0 - FVector(0.0, 0.0, 20.0);
		if (Closing < CarKnock)
		{
			Push(Out * (Closing * 0.75 + 60.0));
			Hasan->Health->Hurt(static_cast<float>(Closing) * 0.014f);
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Thud, Contact, 0.6f);
			Hasan->ShakeCamera(0.25f);
			continue;
		}
		const float Hard = static_cast<float>(Closing / 2778.0); // 1 = 100 km/h
		Fall(CarSpeed * 0.62 + Out * 120.0 + FVector(0.0, 0.0, 150.0 + 280.0 * Hard));
		// The legs are taken away first
		Hasan->Body->GetRagdoll().Push(Middle - FVector(0.0, 0.0, 60.0), CarSpeed * 0.45, 55.0);
		Hasan->Body->AddWound(Contact, 4.f);
		if (AGore* Gore = AGore::Get(GetWorld()))
		{
			Gore->Hit(Contact, (Out + FVector(0.0, 0.0, 0.35)).GetSafeNormal(), 0.6f + Hard, Hasan);
		}
		UHasanWeaponsComponent::PlayAt(GetWorld(), Hard > 0.7f ? EGunSound::Splat : EGunSound::Thud, Contact, 1.f);
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::PainMale, Contact, 0.8f);
		Hasan->ShakeCamera(0.7f);
		Car->Chassis->AddImpulse(-Out * (95.0 * FMath::Min(1400.0, Closing) * 0.6));
		Hasan->Health->Hurt(5.f + 95.f * Hard);
		UE_LOG(LogAuto, Log, TEXT("Hasan was hit by %s at %d km/h"), *Car->GetName(), FMath::RoundToInt32(Closing * 0.036));
	}
}
