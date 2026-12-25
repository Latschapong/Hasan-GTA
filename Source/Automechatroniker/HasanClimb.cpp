// Grand Theft Automechatroniker

#include "HasanClimb.h"
#include "Automechatroniker.h"
#include "GunSounds.h"
#include "HasanBodyComponent.h"
#include "HasanCharacter.h"
#include "HasanHealth.h"
#include "HasanSwim.h"
#include "HasanWeapons.h"

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	/** Lower than this he simply walks over it, higher than that he can not reach the edge (cm) */
	constexpr double LowestClimb = 48.0;
	constexpr double HighestClimb = 232.0;
	/** Up to here his hands lie on top of it while he still stands */
	constexpr double ChestHeight = 122.0;
	/** Not thicker than this: he goes over it, not onto it */
	constexpr double ThinWall = 62.0;
	/** Hanging from the edge: his feet are this far below it */
	constexpr float HangLength = 190.f;
	/** So deep he drops behind a wall */
	constexpr double DeepestDrop = 380.0;

	/** The body and the space it needs */
	bool HasRoom(const UWorld* World, const FVector& Feet, float Height, const FCollisionQueryParams& Ray)
	{
		constexpr float Radius = 30.f;
		const float Half = FMath::Max(Radius, Height * 0.5f);
		return !World->OverlapBlockingTestByChannel(Feet + FVector(0.0, 0.0, Half + 6.0), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, Half), Ray);
	}
}

AHasanCharacter* UHasanClimbComponent::GetHasan() const
{
	return Cast<AHasanCharacter>(GetOwner());
}

void UHasanClimbComponent::SetKeys(std::initializer_list<FKey> NewKeys)
{
	Keys.Reset();
	for (const FKey& Key : NewKeys)
	{
		Keys.Add(Key);
	}
}

bool UHasanClimbComponent::TryStart(const FVector& Way, float Reach, bool bRunning)
{
	AHasanCharacter* Hasan = GetHasan();
	const UWorld* World = GetWorld();
	const FVector Ahead = Way.GetSafeNormal2D();
	if (IsClimbing() || !Hasan || !World || Ahead.IsNearlyZero())
	{
		return false;
	}
	FCollisionQueryParams Ray(SCENE_QUERY_STAT(HasanClimb), false, Hasan);
	const bool bInAir = Hasan->GetCharacterMovement()->IsFalling() || Hasan->Swim->IsSwimming();
	const FVector Middle = Hasan->GetActorLocation();
	const FVector Feet = Middle - FVector(0.0, 0.0, Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());

	// ---- Is there a wall? The nearest one from the knees to the head ----
	FHitResult Wall;
	bool bFound = false;
	for (const double Height : { 40.0, 80.0, 125.0, 170.0 })
	{
		FHitResult Hit;
		const FVector From = Feet + FVector(0.0, 0.0, Height);
		if (World->LineTraceSingleByChannel(Hit, From, From + Ahead * Reach, ECC_Pawn, Ray) && Hit.ImpactNormal.Z < 0.5 && Hit.ImpactNormal.Z > -0.5
			&& (!bFound || Hit.Distance < Wall.Distance - 8.f))
		{
			Wall = Hit;
			bFound = true;
		}
	}
	if (!bFound)
	{
		return false;
	}
	const AActor* Thing = Wall.GetActor();
	if (Thing && (Thing->IsA<ACharacter>() || Thing->GetVelocity().Size() > 60.0))
	{
		return false; // not over people, and not onto a car that drives
	}
	const FVector NewInto = -Wall.ImpactNormal.GetSafeNormal2D();
	if (FVector::DotProduct(NewInto, Ahead) < 0.6)
	{
		return false; // he walks past it
	}
	const FVector Face(Wall.ImpactPoint.X, Wall.ImpactPoint.Y, Feet.Z);

	// ---- Where does it end at the top? ----
	auto FindTop = [World, &Ray, &Face, &NewInto](double Deep, double From, double To, FHitResult& Hit)
	{
		const FVector Place = Face + NewInto * Deep;
		return World->LineTraceSingleByChannel(Hit, Place + FVector(0.0, 0.0, From), Place + FVector(0.0, 0.0, To), ECC_Pawn, Ray) && !Hit.bStartPenetrating && Hit.ImpactNormal.Z > 0.7;
	};
	FHitResult Top;
	if (!FindTop(9.0, HighestClimb + 25.0, LowestClimb, Top))
	{
		return false;
	}
	const double Height = Top.ImpactPoint.Z - Feet.Z;
	if (Height < LowestClimb || Height > (bInAir ? HighestClimb - 12.0 : HighestClimb) || (bInAir && Height < 80.0))
	{
		return false;
	}

	// ---- A thin wall, or something to stand on? ----
	double Thick = 1000.0;
	for (double Deep = 18.0; Deep <= ThinWall; Deep += 11.0)
	{
		FHitResult Hit;
		if (!FindTop(Deep, Height + 30.0, Height - 45.0, Hit) && !Hit.bStartPenetrating)
		{
			Thick = Deep;
			break;
		}
	}
	const FVector NewEdge = Face + FVector(0.0, 0.0, Height);
	bool bOver = Thick <= ThinWall;
	double Behind = 0.0; // how deep it is on the other side, from the top
	if (bOver)
	{
		FHitResult Floor;
		const FVector Landing = NewEdge + NewInto * (Thick + 50.0);
		const bool bFloor = World->LineTraceSingleByChannel(Floor, Landing + FVector(0.0, 0.0, 20.0), Landing - FVector(0.0, 0.0, DeepestDrop), ECC_Pawn, Ray) && !Floor.bStartPenetrating;
		Behind = NewEdge.Z - Floor.ImpactPoint.Z;
		if (!bFloor || !HasRoom(World, Floor.ImpactPoint, 150.f, Ray) || !HasRoom(World, NewEdge + NewInto * (0.5 * Thick), 80.f, Ray))
		{
			return false;
		}
	}
	else if (!HasRoom(World, NewEdge + NewInto * 34.0, 165.f, Ray))
	{
		return false;
	}

	// ---- The way he takes ----
	Edge = NewEdge;
	Into = NewInto;
	const float Start = static_cast<float>(FVector::DotProduct(Face - Feet, Into));
	const float High = static_cast<float>(Height);
	const float Depth = static_cast<float>(FMath::Min(Thick, 60.0));
	// From further away he needs longer to get there
	const float Run = FMath::Max(0.f, Start - 60.f) / (bRunning ? 480.f : 260.f);
	EndSpeed = 0.f;
	bFallsAtTheEnd = false;
	if (Height <= ChestHeight && bOver)
	{
		Kind = EClimb::Vault;
		bFallsAtTheEnd = Behind > Height + 25.0;
		const float Low = -FMath::Min(High, static_cast<float>(Behind) + 2.f);
		const float Slow = bRunning ? 1.f : 1.35f;
		SetKeys({
			{ 0.f, Start, -High, 0.f, 0.f, 0.f, 1.f },
			{ Run + 0.16f * Slow, 48.f, -High + 14.f, 5.f, 1.f, 0.f, 0.3f },
			{ Run + 0.36f * Slow, -0.5f * Depth, FMath::Max(-High, -40.f), 6.f, 1.f, 0.f, 0.f },
			{ Run + 0.52f * Slow, -Depth - 28.f, 0.62f * Low, 7.f, 0.f, 0.f, 0.f },
			{ Run + 0.64f * Slow, -Depth - 62.f, Low, 7.f, 0.f, 0.f, 0.8f } });
		EndSpeed = bRunning ? 420.f : 110.f;
	}
	else if (Height <= ChestHeight)
	{
		Kind = EClimb::StepUp;
		SetKeys({
			{ 0.f, Start, -High, 0.f, 0.f, 0.f, 1.f },
			{ Run + 0.2f, 42.f, -High, 2.f, 1.f, 1.f, 0.6f },
			{ Run + 0.5f, 10.f, -FMath::Min(High, 47.f), 3.f, 1.f, 1.f, 0.f },
			{ Run + 0.78f, -30.f, 0.f, 4.f, 0.f, 0.3f, 1.f },
			{ Run + 0.86f, -34.f, 0.f, 4.f, 0.f, 0.f, 1.f } });
	}
	else
	{
		Kind = bOver ? EClimb::ClimbOver : EClimb::PullUp;
		const float Hang = -FMath::Min(High, HangLength);
		SetKeys({
			{ 0.f, Start, -High, 0.f, 0.f, 0.f, bInAir ? 0.f : 1.f },
			{ Run + (bInAir ? 0.12f : 0.24f), 46.f, Hang - 4.f, 1.f, 1.f, 1.f, 0.f },
			{ Run + 0.46f, 44.f, Hang, 1.f, 1.f, 1.f, 0.f },
			{ Run + 1.02f, 34.f, -96.f, 2.f, 1.f, 1.f, 0.f },
			{ Run + 1.36f, 4.f, -47.f, 3.f, 1.f, 1.f, 0.f },
			{ Run + 1.68f, bOver ? -Depth - 14.f : -30.f, bOver ? -34.f : 0.f, 4.f, 0.f, bOver ? 0.8f : 0.3f, bOver ? 0.f : 1.f },
			{ Run + 1.8f, bOver ? -Depth - 42.f : -34.f, bOver ? -72.f : 0.f, bOver ? 7.f : 4.f, 0.f, 0.f, bOver ? 0.f : 1.f } });
		bFallsAtTheEnd = bOver;
		EndSpeed = bOver ? 70.f : 0.f;
	}
	Hasan->Health->UseStamina(Height > ChestHeight ? 16.f : 7.f);
	// Hurt or out of breath he takes longer
	Pace = (Hasan->Health->GetPart() < 0.25f ? 0.72f : 1.f) * (Hasan->Health->IsExhausted() ? 0.75f : 1.f);

	UCharacterMovementComponent* MoveComp = Hasan->GetCharacterMovement();
	MoveComp->StopMovementImmediately();
	MoveComp->SetMovementMode(MOVE_None);
	Hasan->SetActorEnableCollision(false); // so that he pushes no car away while he climbs over it
	Seconds = 0.f;
	bGrabbed = false;
	Update(0.f);
	return true;
}

void UHasanClimbComponent::Update(float DeltaSeconds)
{
	AHasanCharacter* Hasan = GetHasan();
	if (!IsClimbing() || !Hasan)
	{
		return;
	}
	Seconds += DeltaSeconds * Pace;
	Hasan->Weapons->PutAwayFor(0.3f);

	int32 Next = 1;
	while (Next < Keys.Num() - 1 && Seconds > Keys[Next].Time)
	{
		++Next;
	}
	const FKey& A = Keys[Next - 1];
	const FKey& B = Keys[Next];
	const float Length = FMath::Max(0.01f, B.Time - A.Time);
	const float Part = FMath::Clamp((Seconds - A.Time) / Length, 0.f, 1.f);

	// A smooth curve through all the places: every key is passed with the average speed of the ways around it
	auto Curve = [this, Next, Length, Part](float FKey::* Value)
	{
		auto Speed = [this, Value](int32 Index)
		{
			if (Index <= 0 || Index >= Keys.Num() - 1)
			{
				return 0.f;
			}
			const float Before = (Keys[Index].*Value - Keys[Index - 1].*Value) / FMath::Max(0.01f, Keys[Index].Time - Keys[Index - 1].Time);
			const float After = (Keys[Index + 1].*Value - Keys[Index].*Value) / FMath::Max(0.01f, Keys[Index + 1].Time - Keys[Index].Time);
			// It turns around here, or stands still: no swinging too far
			return Before * After <= 0.f ? 0.f : 2.f * Before * After / (Before + After);
		};
		const float P2 = Part * Part;
		const float P3 = P2 * Part;
		return Keys[Next - 1].*Value * (2.f * P3 - 3.f * P2 + 1.f) + Speed(Next - 1) * Length * (P3 - 2.f * P2 + Part)
			+ Keys[Next].*Value * (3.f * P2 - 2.f * P3) + Speed(Next) * Length * (P3 - P2);
	};
	const float Soft = Part * Part * (3.f - 2.f * Part);
	const FVector Feet = Edge - Into * Curve(&FKey::Out) + FVector(0.0, 0.0, Curve(&FKey::Up));
	// Sideways he stays where he was
	const FVector Side(-Into.Y, Into.X, 0.0);
	const FVector Place = Feet + FVector(0.0, 0.0, Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	Hasan->SetActorLocation(Place);
	const double Now = Hasan->GetActorRotation().Yaw;
	const double Turn = FRotator::NormalizeAxis(Into.Rotation().Yaw - Now);
	Hasan->SetActorRotation(FRotator(0.0, Now + Turn * (1.0 - FMath::Exp(-20.0 * DeltaSeconds)), 0.0));

	FClimbPose Pose;
	Pose.StageA = A.Stage;
	Pose.StageB = B.Stage;
	Pose.Part = Soft;
	Pose.Seconds = Seconds;
	Pose.Floor = FMath::Lerp(A.Floor, B.Floor, Soft);
	Pose.Hands[0] = FMath::Lerp(A.HandL, B.HandL, Soft);
	Pose.Hands[1] = FMath::Lerp(A.HandR, B.HandR, Soft);
	const double Apart = Kind == EClimb::Vault ? 34.0 : 23.0;
	Pose.Places[0] = Edge + Into * 2.0 - Side * Apart + FVector(0.0, 0.0, 4.0);
	Pose.Places[1] = Edge + Into * 2.0 + Side * Apart + FVector(0.0, 0.0, 4.0);
	Hasan->Body->SetClimb(1.f, Pose);

	if (!bGrabbed && Next > 1)
	{
		bGrabbed = true;
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Thud, Edge, 0.3f);
		AHasanCharacter::Rumble(GetWorld(), 0.18f, 0.08f);
	}
	if (Seconds >= Keys.Last().Time)
	{
		Finish();
	}
}

void UHasanClimbComponent::Finish()
{
	AHasanCharacter* Hasan = GetHasan();
	Seconds = -1.f;
	Hasan->Body->SetClimb(0.f, FClimbPose());
	Hasan->SetActorEnableCollision(true);
	UCharacterMovementComponent* MoveComp = Hasan->GetCharacterMovement();
	MoveComp->SetMovementMode(bFallsAtTheEnd ? MOVE_Falling : MOVE_Walking);
	MoveComp->Velocity = Into * EndSpeed - FVector(0.0, 0.0, bFallsAtTheEnd ? 160.0 : 0.0);
}

void UHasanClimbComponent::Cancel()
{
	if (IsClimbing())
	{
		bFallsAtTheEnd = true;
		const bool bAcross = FVector::DotProduct(GetHasan()->GetActorLocation() - Edge, Into) > 0.0;
		EndSpeed = bAcross ? 60.f : -60.f;
		Finish();
	}
}
