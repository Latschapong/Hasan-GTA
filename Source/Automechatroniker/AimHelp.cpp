// Grand Theft Automechatroniker

#include "AimHelp.h"
#include "AutoPlayerSettings.h"
#include "Citizen.h"
#include "CitizenBodyComponent.h"
#include "HasanWeapons.h"

#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	/** Further away he has to manage alone (cm) */
	constexpr double AimHelpReach = 5000.0;
	/** Degrees around the middle of the picture: when he raises the gun, and later */
	constexpr double AimHelpFirstCone = 17.0;
	constexpr double AimHelpCone = 7.0;
	constexpr double AimHelpLightCone = 4.0;
	/** Pushed further than this he wants to look somewhere else */
	constexpr float AimHelpLetGo = 0.4f;

	/** Where the gun should point: at the chest */
	FVector FindAimPlace(const ACitizen& Somebody)
	{
		return Somebody.GetMiddle() + FVector(0.0, 0.0, Somebody.IsUpright() ? 26.0 : 0.0);
	}
}

const ACitizen* FAimHelp::GetTarget() const
{
	return Target.Get();
}

void FAimHelp::NoteStick(const FVector2D& Axis)
{
	bStick = true;
	Stick = Axis;
}

void FAimHelp::Stop()
{
	Target = nullptr;
	Stick = FVector2D::ZeroVector;
	StickSpeed = 1.f;
	SearchPause = 0.f;
	bAiming = false;
	bLocked = false;
}

ACitizen* FAimHelp::FindTarget(UWorld* World, const FVector& Eye, const FRotator& View, const AActor* Shooter, double Cone) const
{
	struct FChoice
	{
		ACitizen* Who;
		double Score;
	};
	TArray<FChoice> Choices;
	for (TActorIterator<ACitizen> It(World); It; ++It)
	{
		if (It->IsDead() || It->IsFriend() || It->IsHidden() || It->GetState() == ECitizenState::Held)
		{
			continue;
		}
		const FVector Way = FindAimPlace(**It) - Eye;
		const double Far = Way.Size();
		if (Far > AimHelpReach || Far < 60.0)
		{
			continue;
		}
		const FRotator Off = (Way.Rotation() - View).GetNormalized();
		// Close up a body is wide
		const double Angle = FMath::Max(0.0, FVector2D(Off.Yaw, Off.Pitch).Size() - FMath::RadiansToDegrees(25.0 / Far));
		if (Angle < Cone)
		{
			Choices.Add({ *It, Angle + Far / 1500.0 - (It->IsFighting() || It->IsOfficer() ? 4.0 : 0.0) + (It->IsUpright() ? 0.0 : 6.0) });
		}
	}
	Choices.Sort([](const FChoice& A, const FChoice& B) { return A.Score < B.Score; });
	// Looking for walls costs time, so only the first few
	for (int32 Index = 0; Index < FMath::Min(3, Choices.Num()); ++Index)
	{
		const FVector Place = FindAimPlace(*Choices[Index].Who);
		const FVector Way = (Place - Eye).GetSafeNormal();
		// What stands between the camera and him does not count
		const double Behind = FMath::Max(0.0, FVector::DotProduct(Shooter->GetActorLocation() - Eye, Way)) + 40.0;
		if (Behind > (Place - Eye).Size())
		{
			continue;
		}
		const FBulletHit Hit = UHasanWeaponsComponent::Trace(World, Eye + Way * Behind, Place, Shooter);
		if (!Hit.bHit || Hit.Actor == Choices[Index].Who || (Hit.Point - Place).Size() < 60.0)
		{
			return Choices[Index].Who;
		}
	}
	return nullptr;
}

FRotator FAimHelp::Update(UWorld* World, const FVector& Eye, const FRotator& View, const AActor* Shooter, float DeltaSeconds)
{
	const EAimAssist Help = UAutoPlayerSettings::Get()->GetAimAssist();
	const float Pushed = static_cast<float>(FMath::Min(1.0, Stick.Size()));
	Stick = FVector2D::ZeroVector; // it only tells when it is pushed
	StickRest = Pushed > 0.05f ? 0.f : StickRest + DeltaSeconds;
	if (Help == EAimAssist::Off || !bStick)
	{
		Stop();
		return FRotator::ZeroRotator;
	}
	const bool bStrong = Help == EAimAssist::Strong;
	const bool bLost = Target.IsValid() && (Target->IsDead() || Target->GetState() == ECitizenState::Held);

	// ---- Who ----
	SearchPause -= DeltaSeconds;
	if (bLocked && (bLost || !Target.IsValid()))
	{
		// That one is done: on to the next
		bLocked = false;
		Target = nullptr;
		bAiming = false;
	}
	if (bLocked && Pushed > AimHelpLetGo)
	{
		bLocked = false;
	}
	if (!bAiming || (!bLocked && SearchPause <= 0.f))
	{
		SearchPause = 0.1f;
		ACitizen* Before = Target.Get();
		Target = FindTarget(World, Eye, View, Shooter, bStrong ? (bAiming ? AimHelpCone : AimHelpFirstCone) : AimHelpLightCone);
		// It waits until he has stopped to look around
		bLocked = bStrong && Target.IsValid() && (!bAiming || StickRest > 0.22f);
		bAiming = true;
		CoveredTime = 0.f;
		if (Target.Get() != Before && Target.IsValid())
		{
			LastWay = (FindAimPlace(*Target) - Eye).Rotation();
		}
	}
	else if (bLocked && SearchPause <= 0.f)
	{
		// Gone behind a wall for good? Somebody who only runs past a tree does not count
		SearchPause = 0.2f;
		const FVector Place = FindAimPlace(*Target);
		const FVector Way = (Place - Eye).GetSafeNormal();
		const double Behind = FMath::Max(0.0, FVector::DotProduct(Shooter->GetActorLocation() - Eye, Way)) + 40.0;
		const FBulletHit Hit = UHasanWeaponsComponent::Trace(World, Eye + Way * Behind, Place, Shooter);
		const bool bCovered = Hit.bHit && Hit.Actor != Target.Get() && (Hit.Point - Place).Size() > 60.0;
		CoveredTime = bCovered ? CoveredTime + SearchPause : 0.f;
		if ((Place - Eye).Size() > AimHelpReach || CoveredTime > 0.9f)
		{
			bLocked = false;
			Target = nullptr;
		}
	}
	if (!Target.IsValid())
	{
		StickSpeed = 1.f;
		return FRotator::ZeroRotator;
	}

	// ---- How much ----
	const FVector Way = FindAimPlace(*Target) - Eye;
	const FRotator Wanted = Way.Rotation();
	const FRotator Off = (Wanted - View).GetNormalized();
	const FRotator Moved = (Wanted - LastWay).GetNormalized();
	LastWay = Wanted;
	if (bLocked)
	{
		StickSpeed = 1.f;
		return Off * (1.0 - FMath::Exp(-13.0 * DeltaSeconds));
	}
	const double Wide = FMath::RadiansToDegrees(25.0 / FMath::Max(100.0, Way.Size()));
	const double Angle = FMath::Max(0.0, FVector2D(Off.Yaw, 0.6 * Off.Pitch).Size() - Wide);
	const double Near = FMath::Clamp(1.0 - Angle / AimHelpLightCone, 0.0, 1.0);
	StickSpeed = static_cast<float>(FMath::Lerp(1.0, bStrong ? 0.45 : 0.55, Near));
	// Follows somebody who walks half of the way, and while he looks for them it pulls a little
	return Moved * (0.5 * Near) + Off * FMath::Min(1.0, 2.4 * Near * Pushed * DeltaSeconds);
}
