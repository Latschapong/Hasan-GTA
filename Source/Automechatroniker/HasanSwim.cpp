// Grand Theft Automechatroniker

#include "HasanSwim.h"
#include "Automechatroniker.h"
#include "GunSounds.h"
#include "HasanBalance.h"
#include "HasanBodyComponent.h"
#include "HasanCharacter.h"
#include "HasanClimb.h"
#include "HasanEars.h"
#include "HasanHealth.h"
#include "HasanSkills.h"
#include "HasanWeapons.h"
#include "Water.h"
#include "WaterSound.h"
#include "WaterSplash.h"

#include "Camera/CameraComponent.h"
#include "CollisionQueryParams.h"
#include "Components/CapsuleComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"

namespace
{
	/** Up to the chest he walks. Between the two depths he goes on with whatever he does (cm) */
	constexpr double SwimsFrom = 128.0;
	constexpr double StandsFrom = 117.0;
	/** The middle of his capsule is this far below the surface, and then his head is above it */
	constexpr double FloatDepth = 62.0;
	/** His hips, with his head out of the water, and flat on it */
	constexpr double HipsUpright = 51.0;
	constexpr double HipsFlat = 17.0;

	constexpr double BreastSpeed = 135.0;
	constexpr double CrawlSpeed = 265.0;
	constexpr double DiveSpeed = 165.0;
	constexpr double DiveFastSpeed = 250.0;
	constexpr double RiseSpeed = 210.0;

	constexpr float BreathLasts = 45.f;
	constexpr float BreathComesBack = 4.f;
	constexpr float DrownStep = 1.1f;
	constexpr float DrownDamage = 11.f;
	/** So long his clothes need until they are dry (seconds) */
	constexpr float DryingTime = 95.f;
}

void UHasanSwimComponent::BeginPlay()
{
	Super::BeginPlay();
	Hasan = Cast<AHasanCharacter>(GetOwner());
	Murmur = NewObject<UWaterSoundComponent>(GetOwner());
	Murmur->Recording = EHissingSound::Underwater;
	Murmur->RegisterComponent();
}

void UHasanSwimComponent::Update(float DeltaSeconds)
{
	if (!Hasan || DeltaSeconds <= 0.f)
	{
		return;
	}
	const FVector Middle = Hasan->GetActorLocation();
	double Surface = 0.0;
	const bool bWater = Water::Find(GetWorld(), Middle, Surface);
	const double Depth = bWater ? Surface - (Middle.Z - Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) : 0.0;

	if (Hasan->Body->IsBusyWithCar())
	{
		if (bSwimming)
		{
			Leave(true);
		}
		// Only what he sits in can say if there is still air around his head
		UpdateAir(DeltaSeconds, bHoldsBreath);
		UpdateWetness(DeltaSeconds, bHoldsBreath ? 200.0 : 0.0);
	}
	else if (Hasan->IsClimbing())
	{
		bSwimming = false;
		UpdateAir(DeltaSeconds, false);
		UpdateWetness(DeltaSeconds, Depth);
	}
	else
	{
		if (!bSwimming && Depth > SwimsFrom)
		{
			Enter(Surface);
		}
		if (bSwimming)
		{
			if (!bWater)
			{
				Leave(false);
			}
			else
			{
				SwimOn(DeltaSeconds, Surface);
			}
		}
		UpdateAir(DeltaSeconds, bSwimming && Hasan->GetActorLocation().Z < Surface - FloatDepth - 26.0);
		UpdateWetness(DeltaSeconds, bSwimming ? 200.0 : Depth);
	}
	ShowPose(DeltaSeconds, Surface);
	UpdateView(DeltaSeconds);
	bHoldsBreath = false;
	Stick = FVector2D::ZeroVector;
}

void UHasanSwimComponent::Enter(double Surface)
{
	UCharacterMovementComponent* MoveComp = Hasan->GetCharacterMovement();
	const FVector Before = MoveComp->Velocity;
	Hasan->FallIntoWater();
	bSwimming = true;
	bDiving = false;
	DiveTime = 0.f;
	PushTime = 0.f;
	MoveComp->SetMovementMode(MOVE_Flying);
	MoveComp->MaxFlySpeed = 2000.f;
	MoveComp->BrakingDecelerationFlying = 0.f;
	// The water takes most of it, but from high up he goes deep
	Speed = FVector(Before.X * 0.5, Before.Y * 0.5, FMath::Max(-900.0, Before.Z * 0.75));

	const FVector Middle = Hasan->GetActorLocation();
	const FVector Place(Middle.X, Middle.Y, Surface);
	const float Fall = static_cast<float>(-Before.Z);
	if (Middle.Z > Surface - 150.0)
	{
		const float Power = FMath::Clamp(Fall / 900.f, 0.12f, 1.3f);
		if (AWaterSplash* Splash = AWaterSplash::Get(GetWorld()))
		{
			Splash->AddSplash(Place, Before, Power);
		}
		UHasanWeaponsComponent::PlayAt(GetWorld(), Fall > 230.f ? EGunSound::Splash : EGunSound::Stroke, Place, FMath::Clamp(0.35f + 0.6f * Power, 0.f, 1.f));
		AHasanCharacter::Rumble(GetWorld(), FMath::Min(0.8f, Power), 0.2f);
	}
	if (!bExplained && Hasan->GetController())
	{
		bExplained = true;
		Hasan->Weapons->Say(TEXT("Crouch button: dive. Jump button: up, and out of the water"));
	}
}

void UHasanSwimComponent::Leave(bool bWalks)
{
	if (!bSwimming)
	{
		return;
	}
	bSwimming = false;
	bDiving = false;
	UCharacterMovementComponent* MoveComp = Hasan->GetCharacterMovement();
	if (!Hasan->Body->IsBusyWithCar())
	{
		MoveComp->SetMovementMode(bWalks ? MOVE_Walking : MOVE_Falling);
		MoveComp->Velocity = FVector(Speed.X, Speed.Y, bWalks ? 0.0 : Speed.Z);
	}
}

void UHasanSwimComponent::Stop()
{
	Leave(true);
	Air = 1.f;
	Speed = FVector::ZeroVector;
	LimpPart = 0.f;
	Dry();
}

void UHasanSwimComponent::Dry()
{
	Wetness = 0.f;
	WetLine = 0.f;
	Hasan->Body->SetWet(0.f, 0.f);
}

void UHasanSwimComponent::Dive()
{
	if (!bSwimming || Hasan->GetDownTime() >= 0.f)
	{
		return;
	}
	bDiving = !bDiving;
	DiveTime = 0.f;
	if (bDiving)
	{
		const FVector Middle = Hasan->GetActorLocation();
		if (AWaterSplash* Splash = AWaterSplash::Get(GetWorld()))
		{
			Splash->AddSplash(Middle + FVector(0.0, 0.0, FloatDepth), Speed, 0.15f);
		}
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Stroke, Middle, 0.6f);
	}
}

void UHasanSwimComponent::Rise()
{
	if (!bSwimming || Hasan->GetDownTime() >= 0.f)
	{
		return;
	}
	if (bDiving)
	{
		bDiving = false;
		return;
	}
	const FRotator Yaw(0.0, Stick.IsNearlyZero() || !Hasan->GetController() ? Hasan->GetActorRotation().Yaw : Hasan->GetController()->GetControlRotation().Yaw, 0.0);
	const FVector Way = Yaw.RotateVector(Stick.IsNearlyZero() ? FVector(1.0, 0.0, 0.0) : FVector(Stick.Y, Stick.X, 0.0));
	if (Hasan->Climb->TryStart(Way, 120.f, false))
	{
		bSwimming = false;
	}
}

float UHasanSwimComponent::GetWadePace() const
{
	return FMath::Lerp(1.f, 0.42f, FMath::Clamp(static_cast<float>((Wading - 22.0) / 85.0), 0.f, 1.f));
}

void UHasanSwimComponent::SwimOn(float DeltaSeconds, double Surface)
{
	UCharacterMovementComponent* MoveComp = Hasan->GetCharacterMovement();
	const FVector Middle = Hasan->GetActorLocation();
	const bool bLost = Hasan->GetDownTime() >= 0.f;
	const bool bFast = Hasan->IsSprinting() && !Hasan->Health->IsExhausted();
	const FVector2D Now = bLost || Hasan->IsFrozen() || !Hasan->GetController() ? FVector2D::ZeroVector : Stick / FMath::Max(1.0, Stick.Size());
	const FRotator Looks = Hasan->GetController() ? Hasan->GetController()->GetControlRotation() : Hasan->GetActorRotation();
	Hasan->Weapons->PutAwayFor(0.3f);
	if (MoveComp->MovementMode != MOVE_Flying)
	{
		MoveComp->SetMovementMode(MOVE_Flying);
	}
	DiveTime += DeltaSeconds;

	// ---- Where to ----
	const FVector Flat = FRotator(0.0, Looks.Yaw, 0.0).RotateVector(FVector(Now.Y, Now.X, 0.0));
	FVector Wanted;
	if (bDiving)
	{
		// Forwards is where the camera looks, also down and up
		const double Pitch = FMath::Clamp(FRotator::NormalizeAxis(Looks.Pitch), -75.0, 75.0);
		Wanted = FRotator(Pitch, Looks.Yaw, 0.0).RotateVector(FVector(Now.Y, 0.0, 0.0)) + FRotator(0.0, Looks.Yaw, 0.0).RotateVector(FVector(0.0, Now.X, 0.0));
		Wanted *= bFast ? DiveFastSpeed : DiveSpeed;
		if (DiveTime < 0.9f)
		{
			Wanted.Z = FMath::Min(Wanted.Z, -150.0); // head first
		}
	}
	else
	{
		Wanted = Flat * (bFast ? CrawlSpeed : BreastSpeed);
	}

	// ---- Water is slow: he glides on, and turns wide ----
	const double Follow = 1.0 - FMath::Exp(-2.6 * DeltaSeconds);
	Speed.X += (Wanted.X - Speed.X) * Follow;
	Speed.Y += (Wanted.Y - Speed.Y) * Follow;
	const double Floats = Surface - FloatDepth + 2.5 * FMath::Sin(Seconds * 1.9);
	if (bLost)
	{
		Speed.Z += (-32.0 - Speed.Z) * Follow;
	}
	else if (bDiving)
	{
		Speed.Z += (Wanted.Z - Speed.Z) * Follow;
		if (Middle.Z > Floats - 6.0 && DiveTime > 0.9f)
		{
			bDiving = false; // back in the air
		}
	}
	else
	{
		// A cork on a spring, with a limit on the way up
		Speed.Z += ((Floats - Middle.Z) * 15.0 - 7.2 * Speed.Z) * FMath::Min(DeltaSeconds, 0.05f);
		Speed.Z = FMath::Min(Speed.Z, RiseSpeed);
	}
	MoveComp->Velocity = Speed;

	// ---- Which way he faces ----
	const double Flow = Speed.Size2D();
	if (!bLost && !Now.IsNearlyZero() && Flow > 25.0)
	{
		const double Yaw = Hasan->GetActorRotation().Yaw;
		const double Turn = FRotator::NormalizeAxis(Speed.Rotation().Yaw - Yaw);
		Hasan->SetActorRotation(FRotator(0.0, Yaw + Turn * (1.0 - FMath::Exp(-4.5 * DeltaSeconds)), 0.0));
	}

	// ---- Against a quay: he pulls himself out ----
	const bool bAgainst = !bDiving && Middle.Z > Surface - FloatDepth - 25.0 && Now.Size() > 0.5 && Hasan->GetVelocity().Size2D() < 0.4 * BreastSpeed;
	PushTime = bAgainst ? PushTime + DeltaSeconds : 0.f;
	if (PushTime > 0.55f)
	{
		PushTime = 0.2f;
		if (Hasan->Climb->TryStart(Flat, 95.f, false))
		{
			bSwimming = false;
			return;
		}
	}

	// ---- Shallow enough to stand? ----
	FCollisionQueryParams Ray(SCENE_QUERY_STAT(HasanSwim), false, Hasan);
	FHitResult Floor;
	if (!bLost && !bDiving && GetWorld()->LineTraceSingleByChannel(Floor, Middle, Middle - FVector(0.0, 0.0, 190.0), ECC_Pawn, Ray) && Floor.ImpactNormal.Z > 0.7
		&& Surface - Floor.ImpactPoint.Z < StandsFrom && Middle.Z > Surface - FloatDepth - 40.0)
	{
		Leave(true);
	}
}

void UHasanSwimComponent::ShowPose(float DeltaSeconds, double Surface)
{
	Seconds += DeltaSeconds;
	FSwimPose Pose;
	if (bSwimming)
	{
		const FVector Middle = Hasan->GetActorLocation();
		const bool bLost = Hasan->GetDownTime() >= 0.f;
		const float Now = static_cast<float>(Speed.Size());
		const float Flow = bDiving ? Now : static_cast<float>(Speed.Size2D());
		const bool bDeep = Middle.Z < Surface - FloatDepth - 26.0;
		LimpPart = FMath::FInterpTo(LimpPart, bLost ? 1.f : 0.f, DeltaSeconds, 1.6f);
		Level = FMath::FInterpTo(Level, FMath::Clamp((Flow - 30.f) / 70.f, 0.f, 1.f), DeltaSeconds, 3.5f);
		Under = FMath::FInterpTo(Under, bDeep || bDiving ? 1.f : 0.f, DeltaSeconds, 3.f);
		Haste = FMath::FInterpTo(Haste, !bDiving && Flow > 0.5 * (BreastSpeed + CrawlSpeed) ? 1.f : 0.f, DeltaSeconds, 3.f);
		const float Climbs = bDiving && Now > 20.f ? static_cast<float>(FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Speed.Z / Now, -1.0, 1.0)))) : 0.f;
		Tilt = FMath::FInterpTo(Tilt, Climbs, DeltaSeconds, 4.f);

		// ---- Every stroke splashes a little ----
		const float Before = Phase;
		Phase += DeltaSeconds * (Level < 0.3f ? 0.55f : FMath::Lerp(0.62f + 0.0022f * Now, 0.95f, Haste));
		const float Beats = Haste > 0.5f ? 2.f : 1.f;
		if (!bLost && Level > 0.4f && FMath::FloorToInt32(Phase * Beats + 0.55f) != FMath::FloorToInt32(Before * Beats + 0.55f))
		{
			if (!bDeep)
			{
				const double Side = Haste > 0.5f && FMath::FloorToInt32(Phase * Beats + 0.55f) % 2 == 0 ? -1.0 : 1.0;
				const FVector Hand = FVector(Middle.X, Middle.Y, Surface) + Hasan->GetActorForwardVector() * 62.0 + Hasan->GetActorRightVector() * (Side * 26.0);
				if (AWaterSplash* Splash = AWaterSplash::Get(GetWorld()))
				{
					Splash->AddSplash(Hand, Speed, Haste > 0.5f ? 0.16f : 0.05f);
					Splash->AddFoam(Hand - Hasan->GetActorForwardVector() * 130.0, FVector::ZeroVector, Haste > 0.5f ? 46.f : 26.f, 2.4f);
				}
				UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Stroke, Hand, Haste > 0.5f ? 0.5f : 0.28f);
			}
		}

		Pose.Amount = 1.f;
		Pose.Level = Level;
		Pose.Haste = Haste;
		Pose.Under = Under;
		Pose.Tilt = Tilt;
		Pose.Limp = LimpPart;
		Pose.Phase = Phase;
		Pose.Seconds = Seconds;
		// Flat on the water his hips are nearly at the surface. Below it everything turns around the middle of him
		const double Feet = Middle.Z - Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const double Shallow = Surface - Feet - FMath::Lerp(HipsUpright, HipsFlat, static_cast<double>(Level));
		Pose.Hips = static_cast<float>(FMath::Lerp(FMath::Min(Shallow, 180.0), 96.0, static_cast<double>(FMath::Max(Under, LimpPart))));
	}
	else
	{
		Level = 0.f;
		Under = 0.f;
		Haste = 0.f;
		Tilt = 0.f;
	}
	Hasan->Body->SetSwim(Pose);
}

void UHasanSwimComponent::UpdateAir(float DeltaSeconds, bool bUnder)
{
	const FVector Head = Hasan->GetActorLocation() + (Hasan->Body->IsBusyWithCar() ? FVector(0.0, 0.0, 30.0) : Hasan->GetActorForwardVector() * (75.0 * Level) + FVector(0.0, 0.0, 75.0 * (1.0 - Level)));
	if (!bUnder)
	{
		if (Air < 0.5f && Hasan->GetDownTime() < 0.f)
		{
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Gasp, Head, 0.8f);
			Air = 0.5f;
		}
		Air = FMath::Min(1.f, Air + DeltaSeconds / BreathComesBack);
		DrownPause = 0.f;
		return;
	}
	const bool bFast = bSwimming && Hasan->IsSprinting() && Speed.Size() > DiveSpeed;
	Air = FMath::Max(0.f, Air - DeltaSeconds / (BreathLasts * Hasan->Skills->GetAir()) * (bFast ? 1.5f : 1.f));

	BubblePause -= DeltaSeconds;
	double Surface = 0.0;
	if (BubblePause <= 0.f && Water::Find(GetWorld(), Head, Surface))
	{
		BubblePause = Air > 0.f ? FMath::FRandRange(1.1f, 2.6f) : 0.3f;
		if (AWaterSplash* Splash = AWaterSplash::Get(GetWorld()))
		{
			Splash->AddBubbles(Head, Surface, FMath::RandRange(3, 7), 2.6f);
		}
	}
	if (Air <= 0.f && Hasan->GetDownTime() < 0.f)
	{
		DrownPause -= DeltaSeconds;
		if (DrownPause <= 0.f)
		{
			DrownPause = DrownStep;
			Hasan->Health->Hurt(DrownDamage);
			AHasanCharacter::Rumble(GetWorld(), 0.4f, 0.15f);
		}
	}
}

void UHasanSwimComponent::UpdateWetness(float DeltaSeconds, double Depth)
{
	const FVector Middle = Hasan->GetActorLocation();
	const FVector Feet = Middle - FVector(0.0, 0.0, Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	Wading = bSwimming ? 0.0 : Depth;
	const float WetBefore = Wetness;
	if (Depth > 12.0)
	{
		// Up to where the water reaches, and a bit above it
		const float Reaches = static_cast<float>(Depth) + 6.f;
		WetLine = Wetness > 0.35f ? FMath::Max(WetLine, Reaches) : Reaches;
		Wetness = FMath::Min(1.f, Wetness + 3.f * DeltaSeconds);
	}
	else if (Wetness > 0.f)
	{
		Wetness = FMath::Max(0.f, Wetness - DeltaSeconds / DryingTime);
	}
	if (Wetness > 0.f || WetBefore > 0.f)
	{
		Hasan->Body->SetWet(Wetness, WetLine);
	}

	// ---- Rings around his legs ----
	const FVector Moves = Hasan->GetVelocity();
	if (!bSwimming && Depth > 8.0 && Moves.Size2D() > 40.0)
	{
		WadeRing -= DeltaSeconds * static_cast<float>(Moves.Size2D()) / 75.f;
		if (WadeRing <= 0.f)
		{
			WadeRing = 1.f;
			const FVector Place = Feet + FVector(0.0, 0.0, Depth);
			if (AWaterSplash* Splash = AWaterSplash::Get(GetWorld()))
			{
				Splash->AddSplash(Place, Moves, FMath::Clamp(static_cast<float>(Moves.Size2D()) / 3200.f, 0.04f, 0.2f));
			}
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Stroke, Place, FMath::Clamp(static_cast<float>(Moves.Size2D()) / 900.f, 0.15f, 0.5f));
		}
	}

	// ---- Back on dry land it runs off him, first a lot, then only now and then ----
	if (Depth > 0.0 || Wetness < 0.45f || Hasan->Body->IsBusyWithCar() || Hasan->IsClimbing())
	{
		LastPrint = Hasan->Body->GetStepCount();
		return;
	}
	AWaterSplash* Splash = AWaterSplash::Get(GetWorld());
	const float Dripping = (Wetness - 0.45f) / 0.55f;
	DripPause -= DeltaSeconds;
	if (Splash && DripPause <= 0.f)
	{
		DripPause = FMath::Lerp(0.5f, 0.035f, Dripping * Dripping) * FMath::FRandRange(0.6f, 1.4f);
		const FVector From = Hasan->Body->FindDripPlace(WetLine);
		Splash->AddDrops(From, Moves * 0.8, 1, 14.f, 0.95f, Feet.Z);
		if (FMath::FRand() < 0.3f && Hasan->GetCharacterMovement()->IsMovingOnGround())
		{
			Splash->AddPrint(FVector(From.X, From.Y, Feet.Z), FMath::FRandRange(3.f, 8.f));
		}
	}
	if (Splash && LastPrint != Hasan->Body->GetStepCount() && Hasan->GetCharacterMovement()->IsMovingOnGround())
	{
		LastPrint = Hasan->Body->GetStepCount();
		const FVector Foot = Hasan->Body->GetFootPlace(LastPrint % 2 == 0);
		Splash->AddPrint(FVector(Foot.X, Foot.Y, Feet.Z), 11.f + 7.f * Dripping);
	}
}

void UHasanSwimComponent::UpdateView(float DeltaSeconds)
{
	const bool bBelow = Hasan->GetController() && Water::GetDepth(GetWorld(), Hasan->FollowCamera->GetComponentLocation()) > 4.0;
	const float Before = Murk;
	Murk = FMath::FInterpConstantTo(Murk, bBelow ? 1.f : 0.f, DeltaSeconds, 9.f);
	if (Murk != Before)
	{
		ShowMurk(Hasan->FollowCamera->PostProcessSettings, Murk);
	}
	// He hears what his own ears hear, or what the camera does: whatever is under water
	const float Muffled = FMath::Max(Murk, bSwimming ? Under * (Level > 0.f || bDiving ? 1.f : 0.f) : bHoldsBreath ? 1.f : 0.f);
	Hasan->Ears->SetMuffled(Muffled);
	Murmur->Wanted = 0.75f * Muffled;
}

void UHasanSwimComponent::ShowMurk(FPostProcessSettings& Picture, float Amount)
{
	Picture.bOverride_SceneColorTint = Amount > 0.f;
	Picture.SceneColorTint = FMath::Lerp(FLinearColor::White, FLinearColor(0.16f, 0.5f, 0.55f), Amount);
	Picture.bOverride_VignetteIntensity = Amount > 0.f;
	Picture.VignetteIntensity = FMath::Lerp(0.4f, 1.1f, Amount);
}
