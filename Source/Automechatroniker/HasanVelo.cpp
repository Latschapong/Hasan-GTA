// Grand Theft Automechatroniker

#include "HasanVelo.h"
#include "Automechatroniker.h"
#include "Citizen.h"
#include "GunSounds.h"
#include "HasanBalance.h"
#include "HasanBelly.h"
#include "HasanBodyComponent.h"
#include "HasanCharacter.h"
#include "HasanCover.h"
#include "HasanDrunk.h"
#include "HasanHealth.h"
#include "HasanMelee.h"
#include "HasanSkills.h"
#include "HasanSwim.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "Haul.h"
#include "PersonHit.h"
#include "Police.h"
#include "StreetPeople.h"
#include "Velo.h"
#include "WaterSound.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"

namespace
{
	constexpr float VeloMountTime = 0.45f;
	/** One tap on the button, and how fast it is gone again (per second) */
	constexpr float VeloTap = 0.4f;
	constexpr float VeloFade = 1.15f;
	/** Air and tyres (1/cm, cm/s2) */
	constexpr float VeloAir = 0.000036f;
	constexpr float VeloRolling = 9.f;
	constexpr float VeloBrake = 520.f;
	constexpr float VeloFrontBrake = 980.f;
	/** Holding the front brake for so long above that speed is a flying lesson */
	constexpr float VeloFlipTime = 0.3f;
	constexpr float VeloFlipSpeed = 640.f;
	/** Sideways, in a curve (cm/s2) */
	constexpr float VeloGrip = 640.f;
	/** A wall at this speed throws him off (cm/s) */
	constexpr float VeloCrashSpeed = 430.f;
	constexpr float VeloJumpOff = 330.f;
	/** The renting starts again after so many seconds */
	constexpr float VeloMinute = 60.f;
	/** Metres until his legs cannot get any better */
	constexpr float VeloToLearn = 26000.f;

	const TCHAR* const VeloCrashLines[] = {
		TEXT("Hasan: \"That is why cars have doors.\""),
		TEXT("Hasan: \"The brake works. I do not.\""),
		TEXT("Hasan: \"Nobody tells Kevin.\""),
		TEXT("Hasan: \"I want a crumple zone. I AM the crumple zone.\""),
	};
}

void UHasanVeloComponent::BeginPlay()
{
	Super::BeginPlay();
	Hasan = Cast<AHasanCharacter>(GetOwner());
	Sound = NewObject<UWaterSoundComponent>(GetOwner());
	Sound->RegisterComponent();
}

// ---------------------------------------------------------------------------------------------
// On and off
// ---------------------------------------------------------------------------------------------

FString UHasanVeloComponent::GetHint() const
{
	if (!Hasan || Velo || !Hasan->GetController() || Hasan->IsFrozen() || Hasan->IsHelpless() || Hasan->GetDownTime() >= 0.f || Hasan->Swim->IsSwimming())
	{
		return FString();
	}
	const AVelo* Near = AVelo::FindNear(GetWorld(), Hasan->GetActorLocation());
	if (!Near)
	{
		return FString();
	}
	if (Near->GetKind() == EVelo::Rent)
	{
		return TEXT("F / Y: hire the FLITZI scooter, CHF 1 and CHF 1 per minute");
	}
	return FString::Printf(TEXT("F / Y: %s %s"), Near->bIsOwned ? TEXT("steal") : TEXT("ride"), Near->GetName());
}

bool UHasanVeloComponent::TryMount()
{
	if (!Hasan || Velo || Hasan->Haul->IsCarrying() || Hasan->Melee->IsCarrying() || !Hasan->GetCharacterMovement()->IsMovingOnGround())
	{
		return false;
	}
	AVelo* Near = AVelo::FindNear(GetWorld(), Hasan->GetActorLocation());
	if (Near)
	{
		Mount(*Near);
	}
	return Near != nullptr;
}

void UHasanVeloComponent::Mount(AVelo& NewVelo)
{
	Hasan->Cover->Leave();
	Hasan->Melee->Interrupt();
	Hasan->LoseControl(); // nothing brakes him any more but this
	Hasan->Weapons->PutAwayFor(0.6f);

	Velo = &NewVelo;
	Velo->Park(); // picks it up, if it lies there
	const FTransform Place = Velo->GetPlace();
	Velo->SetRidden(true);
	RideTime = 0.f;
	MountFrom = Hasan->GetActorLocation();
	MountYaw = Hasan->GetActorRotation().Yaw;
	Yaw = Place.GetRotation().Rotator().Yaw;
	Speed = TurnRate = Lean = Effort = Pedalling = 0.f;
	Pitch = static_cast<float>(Place.GetRotation().Rotator().Pitch);
	Rise = 0.f;
	Way = 0.0;
	AirTime = FrontTime = RentTime = 0.f;
	DrunkTime = FMath::FRandRange(6.f, 14.f);
	bFrontBrake = false;
	bBlocked = false;
	Paid = 0;
	SinceLook = 10.f;
	Hasan->GetCharacterMovement()->StopMovementImmediately();
	Hasan->GetCharacterMovement()->DisableMovement();

	if (Velo->bIsOwned)
	{
		Velo->bIsOwned = false;
		if (AStreetPeople* People = AStreetPeople::Find(GetWorld()))
		{
			People->ReportCrime(ECrime::Theft, Velo->GetActorLocation(), nullptr);
		}
	}
	const int32 Sort = Velo->GetShape().bScooter ? 1 : 0;
	if (Velo->GetKind() == EVelo::Rent)
	{
		if (Hasan->Wallet->Pay(1, false))
		{
			Paid = 1;
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Beep, Velo->GetActorLocation(), 0.5f);
		}
		else
		{
			bBlocked = true;
			Hasan->Weapons->Say(TEXT("FLITZI: your card was refused. You may push the scooter for free"));
		}
	}
	if (!bExplained[Sort] && !bBlocked)
	{
		bExplained[Sort] = true;
		Hasan->Weapons->Say(Sort == 0 ? TEXT("Stick: pedal, brake, steer. Tap Shift / A: step harder. Right mouse / LT: front brake, careful!") : TEXT("Stick: gas, brake, steer. Right mouse / LT: front brake, careful! Left mouse / RT: bell"));
	}
	UE_LOG(LogAuto, Log, TEXT("Hasan rides %s"), Velo->GetName());
}

void UHasanVeloComponent::LetGo()
{
	LastPlace = Velo->GetPlace();
	LastVelo = Velo.Get();
	const int32 Bill = Paid;
	Paid = 0;
	Velo->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Velo = nullptr;
	Speed = 0.f;
	Effort = 0.f;
	bFrontBrake = false;
	UCharacterMovementComponent* MoveComp = Hasan->GetCharacterMovement();
	if (MoveComp->MovementMode == MOVE_None && !Hasan->Balance->IsFallen())
	{
		MoveComp->SetMovementMode(MOVE_Walking);
	}
	Hasan->FindFeet();
	if (Bill > 0)
	{
		Hasan->Weapons->Say(*FString::Printf(TEXT("FLITZI: that was CHF %d. Thank you for leaving it in the middle of the pavement"), Bill));
	}
}

void UHasanVeloComponent::GetOff()
{
	if (!Velo || RideTime < VeloMountTime)
	{
		return;
	}
	AVelo* Left = Velo;
	const float Fast = Speed;
	const FVector Heading = FRotator(0.0, Yaw, 0.0).Vector();
	const FVector Side = FRotator(0.0, Yaw, 0.0).RotateVector(FVector(0.0, -1.0, 0.0));
	if (Fast > VeloJumpOff)
	{
		// It goes on alone for a bit, and he has to run after his own weight
		LetGo();
		Left->Drop(Heading * Fast + Side * -40.0, Heading * 0.5);
		Hasan->GetCharacterMovement()->Velocity = Heading * (0.8 * Fast);
		Hasan->SetActorLocation(Hasan->GetActorLocation() + Side * 62.0, true);
		if (Fast > 560.f)
		{
			Hasan->Balance->Fall(Heading * (0.9 * Fast) + Side * 60.0 + FVector(0.0, 0.0, 130.0));
		}
		else
		{
			Hasan->Balance->Push(Heading * (0.35 * Fast));
		}
		return;
	}
	LetGo();
	Left->Park();
	// To the left of it. If there is a wall, to the right
	const FVector Before = Hasan->GetActorLocation();
	Hasan->SetActorLocation(Before + Side * 62.0, true);
	if ((Hasan->GetActorLocation() - Before).Size2D() < 45.0)
	{
		Hasan->SetActorLocation(Before, false);
		Hasan->SetActorLocation(Before - Side * 62.0, true);
	}
	Hasan->GetCharacterMovement()->Velocity = Heading * Fast;
}

void UHasanVeloComponent::ThrowOff(const FVector& Velocity)
{
	if (!Velo)
	{
		return;
	}
	AVelo* Left = Velo;
	const FVector Heading = FRotator(0.0, Yaw, 0.0).Vector();
	LetGo();
	const FVector Over = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), Heading);
	Left->Drop(Velocity * 0.45 + FVector(0.0, 0.0, 90.0), Over * FMath::FRandRange(1.0, 3.5) + Heading * FMath::FRandRange(-2.5, 2.5));
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::VeloCrash, Left->GetActorLocation(), FMath::Clamp(static_cast<float>(Velocity.Size()) / 900.f, 0.4f, 1.f));
}

void UHasanVeloComponent::Stop()
{
	Amount = 0.f;
	if (Velo)
	{
		AVelo* Left = Velo;
		LetGo();
		Left->Park();
	}
}

void UHasanVeloComponent::Crash(const FVector& Velocity)
{
	const float Fast = Speed;
	// Fall throws him off
	Hasan->Balance->Fall(Velocity);
	Hasan->Health->Hurt((Fast - VeloCrashSpeed) * 0.022f);
	Hasan->ShakeCamera(FMath::Clamp(Fast / 1800.f, 0.2f, 0.7f));
	if (FMath::FRand() < 0.6f)
	{
		Hasan->Weapons->Say(VeloCrashLines[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(VeloCrashLines)) - 1)]);
	}
}

// ---------------------------------------------------------------------------------------------
// The buttons
// ---------------------------------------------------------------------------------------------

void UHasanVeloComponent::Tap()
{
	if (!Velo || Velo->GetShape().bScooter || RideTime < VeloMountTime)
	{
		return;
	}
	Effort = FMath::Min(1.f, Effort + (Hasan->Health->IsExhausted() ? 0.12f : VeloTap));
	Hasan->Health->UseStamina(1.7f * Hasan->Belly->GetEffort() * Hasan->Skills->GetEffort());
}

void UHasanVeloComponent::Hop()
{
	if (Velo && RideTime > VeloMountTime && Hasan->GetCharacterMovement()->IsMovingOnGround() && !Hasan->IsFrozen())
	{
		// Lower than on foot: there are twenty kilos below him
		Hasan->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		Hasan->GetCharacterMovement()->Velocity.Z = Velo->GetShape().bScooter ? 230.0 : 300.0;
		Hasan->Health->UseStamina(5.f);
	}
}

void UHasanVeloComponent::RingBell()
{
	if (Velo && BellPause <= 0.f)
	{
		BellPause = 0.45f;
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Bell, Velo->GetActorLocation() + FVector(0.0, 0.0, 50.0), 0.7f);
		AStreetPeople::Report(GetWorld(), EStreetNoise::Horn, Hasan->GetActorLocation(), Hasan);
	}
}

// ---------------------------------------------------------------------------------------------
// Riding
// ---------------------------------------------------------------------------------------------

void UHasanVeloComponent::Update(float DeltaSeconds)
{
	if (!Hasan || DeltaSeconds <= 0.f)
	{
		return;
	}
	BellPause -= DeltaSeconds;
	if (Velo && (!IsValid(Velo.Get()) || !Hasan->GetController() || Hasan->Body->IsBusyWithCar() || Hasan->GetDownTime() >= 0.f || Hasan->Swim->IsSwimming()))
	{
		if (IsValid(Velo.Get()))
		{
			AVelo* Left = Velo;
			LetGo();
			Left->Drop(FVector::ZeroVector, FVector::ZeroVector);
		}
		Velo = nullptr;
	}
	if (Velo)
	{
		RideTime += DeltaSeconds;
		Hasan->Weapons->PutAwayFor(0.3f);
		if (RideTime < VeloMountTime)
		{
			Climb(DeltaSeconds);
		}
		else
		{
			Ride(DeltaSeconds);
		}
	}
	ShowPose(DeltaSeconds);
	UpdateSound();
	Stick = FVector2D::ZeroVector;
}

void UHasanVeloComponent::Climb(float DeltaSeconds)
{
	const float Part = FMath::SmoothStep(0.f, 1.f, FMath::Min(1.f, (RideTime + DeltaSeconds) / VeloMountTime));
	const double Half = Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FTransform Place = Velo->GetPlace();
	const FVector Seat = Place.GetLocation() + FVector(0.0, 0.0, Half + 2.0);
	const double Turn = FRotator::NormalizeAxis(Yaw - MountYaw);
	Hasan->SetActorLocationAndRotation(FMath::Lerp(MountFrom, Seat, static_cast<double>(Part)), FRotator(0.0, MountYaw + Turn * Part, 0.0));
	const FRotator Now = Place.GetRotation().Rotator();
	Velo->SetPlace(FTransform(FRotator(Now.Pitch, Now.Yaw, Now.Roll * (1.0 - FMath::Min(1.0, 8.0 * DeltaSeconds))), Place.GetLocation()));
	if (RideTime + DeltaSeconds >= VeloMountTime)
	{
		RideTime = VeloMountTime;
		Hasan->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		Velo->AttachToActor(Hasan, FAttachmentTransformRules::KeepWorldTransform);
		Rise = -2.f;
		Hold();
	}
}

void UHasanVeloComponent::Ride(float DeltaSeconds)
{
	UCharacterMovementComponent* MoveComp = Hasan->GetCharacterMovement();
	const bool bGround = MoveComp->IsMovingOnGround();
	const FVector Heading = FRotator(0.0, Yaw, 0.0).Vector();
	if (Hasan->IsFrozen())
	{
		// Somebody wants to talk to him
		Stick = FVector2D(0.0, -1.0);
		if (FMath::Abs(Speed) < 60.f)
		{
			GetOff();
			return;
		}
	}

	// ---- Did something hold him up since the last picture? ----
	const float Real = static_cast<float>(FVector::DotProduct(Hasan->GetVelocity(), Heading));
	if (RideTime > VeloMountTime + 0.2f && Speed - Real > 90.f && bGround)
	{
		if (Speed > VeloCrashSpeed && Real < 0.55f * Speed)
		{
			Crash(Heading * (0.7 * Speed) + FVector(0.0, 0.0, 150.0 + 0.16 * Speed));
			return;
		}
		Speed = FMath::Max(0.f, Real);
	}
	if (LookAhead(DeltaSeconds))
	{
		return;
	}

	AirTime = bGround ? 0.f : AirTime + DeltaSeconds;
	Pedal(DeltaSeconds, bGround);
	FrontTime = bFrontBrake && bGround && Speed > VeloFlipSpeed ? FrontTime + DeltaSeconds : 0.f;
	if (FrontTime > VeloFlipTime)
	{
		Crash(FRotator(0.0, Yaw, 0.0).Vector() * (0.85 * Speed) + FVector(0.0, 0.0, 330.0));
		return;
	}
	Steer(DeltaSeconds, bGround);
	if (Hasan->Drunk->GetLevel() > 0.55f && Speed > 260.f)
	{
		DrunkTime -= DeltaSeconds * (0.4f + Hasan->Drunk->GetLevel());
		if (DrunkTime < 0.f)
		{
			// The road came up
			Crash(FRotator(0.0, Yaw + (Lean > 0.f ? 35.0 : -35.0), 0.0).Vector() * (0.8 * Speed) + FVector(0.0, 0.0, 60.0));
			return;
		}
	}
	const FVector Ahead = FRotator(0.0, Yaw, 0.0).Vector();
	MoveComp->bOrientRotationToMovement = false;
	MoveComp->GroundFriction = 0.f;
	MoveComp->BrakingDecelerationWalking = 0.f;
	MoveComp->MaxWalkSpeed = 5000.f;
	MoveComp->Velocity = FVector(Ahead.X * Speed, Ahead.Y * Speed, MoveComp->Velocity.Z);
	Hasan->SetActorRotation(FRotator(0.0, Yaw, 0.0));

	const double Rolled = Speed * DeltaSeconds;
	Way += Rolled;
	Hasan->Skills->Count(EHasanCount::MetresPedalled, 0.01 * FMath::Abs(Rolled));
	if (Pedalling > 0.5f && Speed > 250.f)
	{
		Hasan->Skills->Practise(ESkill::Stamina, static_cast<float>(0.01 * Rolled) / VeloToLearn * (1.f + 2.f * Effort));
	}
	FindGround(DeltaSeconds, bGround);
	Hold();
	PayRent(DeltaSeconds);
	UpdateCamera(DeltaSeconds);
}

void UHasanVeloComponent::Pedal(float DeltaSeconds, bool bGround)
{
	const FVeloShape& Shape = Velo->GetShape();
	const bool bExhausted = Hasan->Health->IsExhausted();
	Effort = FMath::Max(0.f, Effort - VeloFade * DeltaSeconds);
	if (Hasan->IsSprinting() && !Shape.bScooter)
	{
		Effort = FMath::Max(Effort, 0.22f); // whoever only holds the button gets a little of it
	}
	const float Gas = bBlocked ? 0.f : FMath::Clamp(static_cast<float>(Stick.Y), 0.f, 1.f);
	const float Back = FMath::Clamp(static_cast<float>(-Stick.Y) - 0.15f, 0.f, 0.85f) / 0.85f;

	float Force = 0.f;
	bool bSteps = false;
	if (Back > 0.f || bFrontBrake)
	{
		const float Brakes = VeloBrake * Back + (bFrontBrake ? VeloFrontBrake : 0.f);
		if (Speed > 0.f)
		{
			Force = -FMath::Min(Brakes, Speed / FMath::Max(DeltaSeconds, 0.001f));
		}
		else if (Back > 0.4f && !bFrontBrake)
		{
			Force = 240.f * (-90.f - Speed) / 90.f; // pushes it back with his feet
		}
		Effort = 0.f;
	}
	else if (Gas > 0.05f || Effort > 0.02f)
	{
		float Best = Shape.Hard;
		if (!Shape.bScooter)
		{
			Best = FMath::Lerp(Shape.Hard, Shape.Fittest, Hasan->Skills->Get(ESkill::Stamina)) * Hasan->Belly->GetPace();
			Best = FMath::Lerp(Shape.Easy * FMath::Max(Gas, 0.4f), Best, bExhausted ? FMath::Min(Effort, 0.3f) : Effort);
		}
		const float Pull = Shape.Pull * (Shape.bScooter ? Gas : 0.55f + 0.75f * Effort);
		// Kevin's motor does not get weaker, only quieter in its protest
		Force = Pull * FMath::Clamp(1.6f * (1.f - Speed / Best), 0.f, 1.f);
		bSteps = Speed < 1.04f * Best;
	}
	if (bGround)
	{
		const float Slope = static_cast<float>(FMath::Sin(FMath::DegreesToRadians(static_cast<double>(Pitch))));
		Force -= 980.f * Slope;
		const float Drag = VeloRolling + VeloAir * Speed * Speed;
		Force -= FMath::Clamp(Speed / 20.f, -1.f, 1.f) * Drag;
		if (FMath::Abs(Speed) < 25.f && Gas < 0.05f && Effort < 0.02f && Back < 0.4f)
		{
			Speed = FMath::FInterpTo(Speed, 0.f, DeltaSeconds, 9.f); // a foot on the ground
			Force = 0.f;
		}
		Speed = FMath::Clamp(Speed + Force * DeltaSeconds, -90.f, 2600.f);
	}
	Pedalling = FMath::FInterpTo(Pedalling, bSteps && !Shape.bScooter ? 1.f : 0.f, DeltaSeconds, 7.f);
	// One turn of the crank is a bit more than four metres
	Crank = FMath::Fmod(Crank + Pedalling * FMath::Max(0.f, Speed) / 68.f * DeltaSeconds + UE_TWO_PI, UE_TWO_PI);
}

void UHasanVeloComponent::Steer(float DeltaSeconds, bool bGround)
{
	const float Fast = FMath::Abs(Speed);
	const float Sharpest = Fast < 30.f ? 55.f : FMath::Min(125.f, static_cast<float>(FMath::RadiansToDegrees(VeloGrip / Fast)));
	float Wish = FMath::Clamp(static_cast<float>(Stick.X), -1.f, 1.f);
	Wish = Wish * FMath::Abs(Wish) * 0.45f + Wish * 0.55f;
	Wish += 0.9f * Hasan->Drunk->GetSteerError() + 0.035f * Effort * FMath::Sin(Crank);
	if (Fast < 15.f && FMath::Abs(Stick.Y) < 0.1)
	{
		Wish = 0.f; // does not turn on the spot, only the handlebar
	}
	TurnRate = FMath::FInterpTo(TurnRate, Wish * Sharpest * (Speed < 0.f ? -1.f : 1.f), DeltaSeconds, bGround ? 5.5f : 0.6f);
	Yaw = FRotator::NormalizeAxis(Yaw + TurnRate * DeltaSeconds * (bGround ? 1.f : 0.4f) * FMath::Min(1.f, Fast / 60.f));
	const float Wanted = FMath::RadiansToDegrees(FMath::Atan(Speed * FMath::DegreesToRadians(TurnRate) / 980.f));
	Lean = FMath::FInterpTo(Lean, FMath::Clamp(Wanted, -38.f, 38.f), DeltaSeconds, 9.f);
}

bool UHasanVeloComponent::LookAhead(float DeltaSeconds)
{
	if (Speed < 20.f)
	{
		return false;
	}
	// The character is as long as he is thick, but there is a wheel in front of him
	const FVector Heading = FRotator(0.0, Yaw, 0.0).Vector();
	const double Half = Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector From = Hasan->GetActorLocation() + FVector(0.0, 0.0, 52.0 - Half);
	const double Long = Velo->GetShape().FrontWheel + Velo->GetShape().WheelSize + Speed * DeltaSeconds;
	FCollisionQueryParams Ray(SCENE_QUERY_STAT(HasanVelo), false, Hasan);
	Ray.AddIgnoredActor(Velo);
	FHitResult Hit;
	const FVector Climbs = FVector(0.0, 0.0, FMath::Tan(FMath::DegreesToRadians(FMath::Max(0.0, static_cast<double>(Pitch)))));
	if (!GetWorld()->LineTraceSingleByChannel(Hit, From, From + (Heading + Climbs) * Long, ECC_Pawn, Ray))
	{
		return false;
	}
	const double Against = -FVector::DotProduct(Hit.ImpactNormal, Heading);
	if (Hit.ImpactNormal.Z > 0.6 || Against < 0.3)
	{
		return false; // a slope, or it only touches it
	}
	if (ACitizen* Somebody = Cast<ACitizen>(Hit.GetActor()))
	{
		if (Speed < 160.f)
		{
			Speed *= 0.5f;
			return false;
		}
		FPersonHit Blow;
		Blow.Point = Hit.ImpactPoint;
		Blow.Way = Heading;
		Blow.Damage = 0.02f * Speed;
		Blow.Push = 0.7f * Speed;
		Blow.bHeavy = Speed > 330.f;
		Blow.By = Hasan;
		Somebody->TakeHit(Blow);
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Punch, Hit.ImpactPoint, 0.8f);
		if (Speed > 620.f)
		{
			Crash(Heading * (0.6 * Speed) + FVector(0.0, 0.0, 170.0));
			return true;
		}
		Speed *= 0.35f;
		return false;
	}
	if (Speed * Against > VeloCrashSpeed)
	{
		Crash(Heading * (0.55 * Speed) + FVector(0.0, 0.0, 200.0 + 0.2 * Speed));
		return true;
	}
	if (Speed > 120.f)
	{
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Thud, Hit.ImpactPoint, 0.35f);
	}
	Speed = Hit.Distance < Velo->GetShape().FrontWheel + 20.0 ? -30.f : 0.f;
	return false;
}

void UHasanVeloComponent::FindGround(float DeltaSeconds, bool bGround)
{
	if (!bGround)
	{
		// It follows the way he flies
		const float Falls = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Hasan->GetVelocity().Z, FMath::Max(300.0, static_cast<double>(FMath::Abs(Speed))))));
		Pitch = FMath::FInterpTo(Pitch, FMath::Clamp(0.55f * Falls, -25.f, 18.f), DeltaSeconds, 3.f);
		Rise = FMath::FInterpTo(Rise, 0.f, DeltaSeconds, 5.f);
		return;
	}
	const FVeloShape& Shape = Velo->GetShape();
	const FVector Heading = FRotator(0.0, Yaw, 0.0).Vector();
	const FVector Feet = Hasan->GetActorLocation() - FVector(0.0, 0.0, Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	FCollisionQueryParams Ray(SCENE_QUERY_STAT(HasanVelo), false, Hasan);
	Ray.AddIgnoredActor(Velo);
	double Heights[2] = { Feet.Z, Feet.Z };
	const double Places[2] = { Shape.BackWheel, Shape.FrontWheel };
	for (int32 End = 0; End < 2; ++End)
	{
		const FVector Wheel = Feet + Heading * Places[End];
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Wheel + FVector(0.0, 0.0, 60.0), Wheel - FVector(0.0, 0.0, 70.0), ECC_Pawn, Ray) && Hit.ImpactNormal.Z > 0.6)
		{
			Heights[End] = Hit.ImpactPoint.Z;
		}
	}
	const double Long = Places[1] - Places[0];
	const double Climbs = Heights[1] - Heights[0];
	Pitch = FMath::FInterpTo(Pitch, static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Climbs, Long))), DeltaSeconds, 14.f);
	Rise = FMath::FInterpTo(Rise, static_cast<float>(Heights[0] - Climbs * Places[0] / Long - Feet.Z), DeltaSeconds, 18.f);
}

FTransform UHasanVeloComponent::FindPlace() const
{
	return FTransform(FRotator(Pitch, 0.0, Lean).Quaternion(), FVector(0.0, 0.0, Rise));
}

void UHasanVeloComponent::Hold()
{
	const double Half = Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	Velo->SetPlace(FindPlace() * FTransform(FRotator(0.0, Yaw, 0.0), Hasan->GetActorLocation() - FVector(0.0, 0.0, Half)));
	// Slowly he steers with the handlebar, fast with his weight
	const float Turned = FMath::RadiansToDegrees(FMath::Atan(106.f * FMath::DegreesToRadians(TurnRate) / FMath::Max(140.f, FMath::Abs(Speed))));
	Velo->Show(FMath::Clamp(Turned, -40.f, 40.f), Crank, Way);
	LastGrips[0] = Velo->FindGrip(false, FMath::Clamp(Turned, -40.f, 40.f));
	LastGrips[1] = Velo->FindGrip(true, FMath::Clamp(Turned, -40.f, 40.f));
}

void UHasanVeloComponent::PayRent(float DeltaSeconds)
{
	if (Velo->GetKind() != EVelo::Rent || bBlocked)
	{
		return;
	}
	RentTime += DeltaSeconds;
	if (RentTime > VeloMinute)
	{
		RentTime = 0.f;
		if (Hasan->Wallet->Pay(1, false))
		{
			++Paid;
		}
		else
		{
			bBlocked = true;
			Hasan->Weapons->Say(TEXT("FLITZI: no money, no motor. Have a nice walk"));
		}
	}
}

void UHasanVeloComponent::UpdateCamera(float DeltaSeconds)
{
	SinceLook += DeltaSeconds;
	AController* Player = Hasan->GetController();
	if (!Player || SinceLook < 1.1f || Speed < 90.f)
	{
		return;
	}
	const float Part = FMath::Min(1.f, (SinceLook - 1.1f) / 0.8f) * FMath::Min(1.f, Speed / 400.f);
	FRotator View = Player->GetControlRotation();
	View.Yaw += FRotator::NormalizeAxis(Yaw + 0.22 * TurnRate - View.Yaw) * (1.0 - FMath::Exp(-2.4 * Part * DeltaSeconds));
	View.Pitch += (FRotator::NormalizeAxis(-10.0 + 0.6 * Pitch - View.Pitch)) * (1.0 - FMath::Exp(-1.4 * Part * DeltaSeconds));
	Player->SetControlRotation(View);
}

// ---------------------------------------------------------------------------------------------
// What one sees and hears
// ---------------------------------------------------------------------------------------------

void UHasanVeloComponent::ShowPose(float DeltaSeconds)
{
	Amount = FMath::FInterpConstantTo(Amount, Velo ? 1.f : 0.f, DeltaSeconds, Velo ? 1.f / VeloMountTime : 3.4f);
	if (Hasan->Balance->IsBusy() || Hasan->Body->IsBusyWithCar() || Hasan->Swim->IsSwimming())
	{
		Amount = Velo ? Amount : 0.f;
	}
	FRidePose Pose;
	Pose.Amount = Amount;
	if (Amount > 0.f)
	{
		const AVelo* Shown = Velo ? Velo.Get() : LastVelo.Get();
		const bool bAttached = Velo && RideTime >= VeloMountTime;
		if (!bAttached)
		{
			// He is still on his way to it, or already on his way from it
			const double Half = Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			const FTransform Feet(Hasan->GetActorQuat(), Hasan->GetActorLocation() - FVector(0.0, 0.0, Half));
			Pose.Place = (Velo ? Velo->GetPlace() : LastPlace).GetRelativeTransform(Feet);
		}
		else
		{
			Pose.Place = FindPlace();
		}
		if (Shown)
		{
			const FVeloShape& Shape = Shown->GetShape();
			bLastScooter = Shape.bScooter;
			Pose.Hips = Shape.Hips;
			Pose.Lean = Shape.Lean;
		}
		else
		{
			Pose.Amount = Amount = 0.f;
		}
		Pose.bStands = bLastScooter;
		if (!bAttached && Velo)
		{
			LastGrips[0] = Velo->FindGrip(false, 0.f);
			LastGrips[1] = Velo->FindGrip(true, 0.f);
		}
		Pose.Grips[0] = LastGrips[0];
		Pose.Grips[1] = LastGrips[1];
		// Hard work happens standing up
		Pose.Power = FMath::SmoothStep(0.45f, 0.85f, Effort) * Pedalling;
		Pose.Crank = Crank;
		Pose.Fast = FMath::Clamp(Speed / 1200.f, 0.f, 1.f);
		Pose.Turn = FMath::Clamp(TurnRate / 90.f, -1.f, 1.f);
		if (Pose.bStands)
		{
			// On the board one foot behind the other
			Pose.Feet[0] = FVector(20.0, -3.6, 17.8);
			Pose.Feet[1] = FVector(-13.0, 4.0, 17.8);
		}
		else
		{
			const FVector Up(FMath::Sin(Crank) * AVelo::CrankLong, 0.0, FMath::Cos(Crank) * AVelo::CrankLong);
			const FVector Outside(0.0, AVelo::PedalSide, -1.2);
			Pose.Feet[0] = AVelo::GetCrank() + Up + FVector(0.0, -Outside.Y, -Outside.Z);
			Pose.Feet[1] = AVelo::GetCrank() - Up + FVector(0.0, Outside.Y, -Outside.Z);
			// Standing still he needs a leg on the ground
			Pose.Stands = Velo && bAttached ? FMath::Clamp(1.f - (FMath::Abs(Speed) - 20.f) / 70.f, 0.f, 1.f) * (1.f - Pedalling) : 0.f;
		}
	}
	Hasan->Body->SetRide(Pose);
}

void UHasanVeloComponent::UpdateSound()
{
	if (!Sound)
	{
		return;
	}
	const bool bRides = Velo && RideTime >= VeloMountTime;
	const float Fast = FMath::Abs(Speed);
	if (!bRides)
	{
		Sound->Wanted = 0.f;
	}
	else if (Velo->GetShape().bScooter)
	{
		Sound->Recording = EHissingSound::Motor;
		Sound->Pace = 0.45f + Fast / 780.f;
		Sound->Wanted = bBlocked ? 0.f : 0.5f * FMath::Min(1.f, Fast / 160.f);
	}
	else
	{
		// It ticks when he does not pedal
		Sound->Recording = EHissingSound::Freewheel;
		Sound->Pace = FMath::Clamp(Fast / 520.f, 0.25f, 2.4f);
		Sound->Wanted = Fast > 40.f ? 0.4f * (1.f - Pedalling) : 0.f;
	}
}
