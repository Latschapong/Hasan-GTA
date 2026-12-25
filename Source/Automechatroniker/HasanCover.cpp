// Grand Theft Automechatroniker

#include "HasanCover.h"
#include "Automechatroniker.h"
#include "HasanBodyComponent.h"
#include "HasanCharacter.h"
#include "HasanMelee.h"
#include "HasanWeapons.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	/** From the wall to the middle of his capsule (cm) */
	constexpr double CoverGap = 50.0;
	constexpr double CoverReach = 175.0;
	/** Lower than this it hides nobody, higher than that he cannot look over it (cm) */
	constexpr double LowestCover = 62.0;
	constexpr double HighestLowCover = 128.0;
	constexpr double CreepSpeed = 135.0;
	/** So near to its end he counts as standing at the corner, and so far he steps out (cm) */
	constexpr double CornerNear = 34.0;
	constexpr double StepOut = 72.0;
}

UHasanCoverComponent::UHasanCoverComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // Hasan calls Update
}

bool UHasanCoverComponent::FindWall(const FVector& From, const FVector& Way, double Reach, double Height, FHitResult& OutHit) const
{
	FCollisionObjectQueryParams Solid(ECC_WorldStatic);
	Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
	Solid.AddObjectTypesToQuery(ECC_PhysicsBody);
	const FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(HasanCover), /*bTraceComplex*/ false, Hasan);
	const double Feet = From.Z - Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Start(From.X, From.Y, Feet + Height);
	return GetWorld()->LineTraceSingleByObjectType(OutHit, Start, Start + Way * Reach, Solid, TraceParams) && !OutHit.bStartPenetrating && FMath::Abs(OutHit.ImpactNormal.Z) < 0.45;
}

bool UHasanCoverComponent::MeasureTop(const FVector& Wall, const FVector& Way)
{
	// Rays from low to high: where the first one goes past it, it ends
	const FVector From = Wall - Way * CoverGap;
	Top = 0.0;
	for (double Height = 46.0; Height < 170.0; Height += 8.0)
	{
		FHitResult Hit;
		if (!FindWall(From, Way, CoverGap + 45.0, Height, Hit))
		{
			break;
		}
		Top = Height;
	}
	return Top >= LowestCover;
}

bool UHasanCoverComponent::Switch(const FVector& Way)
{
	Hasan = Cast<AHasanCharacter>(GetOwner());
	if (bOn)
	{
		Leave();
		return true;
	}
	if (!Hasan || !Hasan->GetController() || !Hasan->GetCharacterMovement()->IsMovingOnGround())
	{
		return false;
	}
	// Straight ahead first, then a bit to both sides, and behind him
	const FVector Here = Hasan->GetActorLocation();
	for (const double Angle : { 0.0, 28.0, -28.0, 60.0, -60.0, 180.0 })
	{
		const FVector Ray = Way.GetSafeNormal2D().RotateAngleAxis(Angle, FVector(0.0, 0.0, 1.0));
		FHitResult Hit;
		if (!FindWall(Here, Ray, Angle > 90.0 ? 90.0 : CoverReach, 55.0, Hit))
		{
			continue;
		}
		const FVector Away = Hit.ImpactNormal.GetSafeNormal2D();
		if (!MeasureTop(FVector(Hit.ImpactPoint.X, Hit.ImpactPoint.Y, Here.Z), -Away))
		{
			continue;
		}
		Hasan->LoseControl();
		Hasan->Melee->Interrupt();
		bOn = true;
		bLow = Top <= HighestLowCover;
		bPeeking = bBlind = bReturning = false;
		PeekSide = 0;
		Out = Away;
		WallPlace = FVector(Hit.ImpactPoint.X, Hit.ImpactPoint.Y, 0.0);
		Stick = FVector::ZeroVector;
		Creeping = 0.0;
		PullingAway = Seconds = 0.f;
		return true;
	}
	return false;
}

void UHasanCoverComponent::Leave()
{
	if (!bOn)
	{
		return;
	}
	bOn = bPeeking = bBlind = false;
	if (Hasan && !Hasan->IsHelpless())
	{
		Hasan->GetCharacterMovement()->Velocity = FVector::ZeroVector;
		Hasan->FindFeet();
	}
}

void UHasanCoverComponent::Turn(double Yaw, float DeltaSeconds, double Quick) const
{
	const double Now = Hasan->GetActorRotation().Yaw;
	Hasan->SetActorRotation(FRotator(0.0, Now + FRotator::NormalizeAxis(Yaw - Now) * (1.0 - FMath::Exp(-Quick * DeltaSeconds)), 0.0));
}

void UHasanCoverComponent::Update(float DeltaSeconds)
{
	Hasan = Cast<AHasanCharacter>(GetOwner());
	if (!Hasan || DeltaSeconds <= 0.f)
	{
		return;
	}
	if (bOn && (Hasan->IsHelpless() || !Hasan->GetController() || Hasan->GetDownTime() >= 0.f || Hasan->IsRolling() || Hasan->IsClimbing() || Hasan->Body->IsBusyWithCar() || !Hasan->GetCharacterMovement()->IsMovingOnGround()))
	{
		Leave();
	}

	bool bLeans = false;
	FVector GunPlace = FVector::ZeroVector;
	if (bOn)
	{
		Seconds += DeltaSeconds;
		const FVector Here = Hasan->GetActorLocation();
		const FVector Right = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), -Out); // looking at the wall
		UHasanWeaponsComponent* Weapons = Hasan->Weapons;

		// ---- The wall: it may bend, and a car may drive away ----
		if (!bPeeking && !bReturning)
		{
			FHitResult Hit;
			const double Height = bLow ? 50.0 : 120.0;
			if (FindWall(Here, -Out, CoverGap + (Seconds < 0.8f ? CoverReach : 45.0), Height, Hit) && FVector::DotProduct(Hit.ImpactNormal.GetSafeNormal2D(), Out) > 0.6)
			{
				Out = FMath::VInterpTo(Out, Hit.ImpactNormal.GetSafeNormal2D(), DeltaSeconds, 12.f).GetSafeNormal2D();
				WallPlace = FVector(Hit.ImpactPoint.X, Hit.ImpactPoint.Y, 0.0);
			}
			else if (Seconds > 0.8f)
			{
				Leave();
				return;
			}
			for (int32 Side = 0; Side < 2; ++Side)
			{
				FHitResult Next;
				bCorner[Side] = !FindWall(Here + Right * (Side == 0 ? -CornerNear : CornerNear), -Out, CoverGap + 45.0, Height, Next);
			}
			Hideout = FVector(WallPlace.X, WallPlace.Y, 0.0) + Out * CoverGap;
		}

		// ---- What he wants ----
		const bool bHasGun = Weapons->HasFirearm();
		const double Looks = FVector::DotProduct(Hasan->GetControlRotation().Vector().GetSafeNormal2D(), -Out);
		const int32 Nearer = bCorner[0] && bCorner[1] ? (FVector::DotProduct(Hasan->GetControlRotation().Vector(), Right) < 0.0 ? -1 : 1) : bCorner[0] ? -1 : bCorner[1] ? 1 : 0;
		const bool bAims = Weapons->IsAiming() && bHasGun;
		if (bAims && !bPeeking)
		{
			PeekSide = bLow ? 0 : Nearer;
			if (bLow || PeekSide != 0 || Looks < 0.0)
			{
				bPeeking = true;
				bReturning = false;
			}
		}
		else if (!bAims && bPeeking)
		{
			bPeeking = false;
			bReturning = PeekSide != 0; // back behind it first, then look for the wall
			PeekSide = 0;
		}
		bBlind = bHasGun && !bPeeking && !bReturning && Weapons->IsFacingAim() && Looks > (bLow ? 0.15 : -0.3) && (bLow || Nearer != 0);

		// ---- Moving ----
		const FVector Flat = Stick;
		Stick = FVector::ZeroVector; // comes anew with every picture
		const double Along = FVector::DotProduct(Flat, Right);
		const double Away = FVector::DotProduct(Flat, Out);
		PullingAway = !bPeeking && Away > 0.55 && FMath::Abs(Along) < 0.7 ? PullingAway + DeltaSeconds : 0.f;
		if (PullingAway > 0.28f)
		{
			Leave();
			return;
		}
		const bool bStopped = bPeeking || bBlind || (Along < 0.0 ? bCorner[0] : bCorner[1]);
		double Wanted = bStopped || FMath::Abs(Along) < 0.25 ? 0.0 : Along * CreepSpeed;
		if (bBlind && !bLow)
		{
			// Right up to the corner, or the arm does not get around it
			FHitResult Next;
			Wanted = FindWall(Here + Right * (Nearer * 17.0), -Out, CoverGap + 45.0, 120.0, Next) ? Nearer * 110.0 : 0.0;
		}
		Creeping = FMath::FInterpTo(static_cast<float>(Creeping), static_cast<float>(Wanted), DeltaSeconds, 12.f);
		const FVector Goal = Hideout + Right * (bPeeking ? PeekSide * StepOut : 0);
		FVector Missing = FVector(Goal.X - Here.X, Goal.Y - Here.Y, 0.0);
		bReturning = bReturning && Missing.Size() > 7.0;
		if (!bPeeking && !bReturning)
		{
			// Along the wall he may be wherever he likes
			Missing = Out * FVector::DotProduct(Missing, Out);
		}
		UCharacterMovementComponent* MoveComp = Hasan->GetCharacterMovement();
		const FVector Pull = (Missing * 9.0).GetClampedToMaxSize(330.0) + Right * Creeping;
		MoveComp->Velocity = FVector(Pull.X, Pull.Y, MoveComp->Velocity.Z);

		// ---- Turning ----
		const bool bCreeps = FMath::Abs(Creeping) > 25.0;
		if (bBlind)
		{
			Turn(bLow ? (-Out).Rotation().Yaw : (Right * Nearer * 0.8 - Out).Rotation().Yaw, DeltaSeconds, 14.0);
			// The hand just over the edge, or just beside it
			const double Feet = Here.Z - Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			GunPlace = bLow ? FVector(Here.X, Here.Y, Feet + Top + 17.0) - Out * 26.0 + Right * 14.0 : FVector(Here.X, Here.Y, Feet + 134.0) + Right * (Nearer * 37.0) - Out * 44.0;
		}
		else if (!bPeeking)
		{
			Turn((bCreeps ? Right * Creeping : Out).Rotation().Yaw, DeltaSeconds, 11.0);
		}
		bLeans = !bPeeking && !bBlind && !bCreeps && Missing.Size() < 22.0;
	}

	Leaning = FMath::FInterpConstantTo(Leaning, bLeans ? 1.f : 0.f, DeltaSeconds, bLeans ? 4.5f : 6.f);
	Blind = FMath::FInterpConstantTo(Blind, IsBlind() ? 1.f : 0.f, DeltaSeconds, 6.f);
	Hasan->Body->SetCover(Leaning, bLow ? 1.f : 0.f);
	Hasan->Body->SetBlindGun(Blind, GunPlace);
}
