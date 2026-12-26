// Grand Theft Automechatroniker

#include "HasanMelee.h"
#include "Haul.h"
#include "AutoModel.h"
#include "Citizen.h"
#include "CrashEffects.h"
#include "Crate.h"
#include "PetrolStation.h"
#include "SpeedCamera.h"
#include "Explosive.h"
#include "Gore.h"
#include "GunSounds.h"
#include "HasanBodyComponent.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanHealth.h"
#include "HasanSkills.h"
#include "HasanSwim.h"
#include "HasanWeapons.h"
#include "StreetPeople.h"
#include "Throwable.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ProceduralMeshComponent.h"

namespace
{
	/** Held longer than this (s) it becomes a heavy blow */
	constexpr float HeavyHold = 0.24f;
	constexpr double ArmReach = 128.0;
	constexpr double ToolReach = 158.0;
	constexpr float DodgeLength = 0.5f;
	constexpr float DodgeSpeed = 430.f;
	/** After a dodge at the right moment (s) */
	constexpr float CounterWindow = 1.1f;
	/** Where he holds a hostage, seen from himself (cm) */
	const FVector HostagePlace(46.0, -6.0, 0.0);
	constexpr float HostageSpeed = 95.f;
	constexpr double GrabReach = 135.0;

	struct FBlow
	{
		EPersonMove Move;
		float Length;
		float Damage;
		float Push;
	};
	const FBlow QuickBlows[] = { { EPersonMove::Jab, 0.36f, 9.f, 110.f }, { EPersonMove::Cross, 0.42f, 12.f, 170.f }, { EPersonMove::Hook, 0.52f, 17.f, 260.f } };
	const FBlow HeavyKick = { EPersonMove::Kick, 0.72f, 24.f, 420.f };
	const FBlow Belly = { EPersonMove::BellyPush, 0.6f, 9.f, 620.f };
	const FBlow Stomp = { EPersonMove::Kick, 0.6f, 26.f, 120.f };
	const FBlow CounterBlow = { EPersonMove::Cross, 0.4f, 32.f, 430.f };
	const FBlow ToolBlows[] = { { EPersonMove::SwingSide, 0.56f, 30.f, 260.f }, { EPersonMove::SwingDown, 0.6f, 36.f, 200.f } };
	const FBlow HeavyTool = { EPersonMove::SwingDown, 0.8f, 58.f, 340.f };
}

UHasanMeleeComponent::UHasanMeleeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UHasanMeleeComponent::BeginPlay()
{
	Super::BeginPlay();
	Hasan = Cast<AHasanCharacter>(GetOwner());
}

bool UHasanMeleeComponent::IsInCharge() const
{
	return Hasan && !Hasan->Haul->IsCarrying() && (Hasan->Weapons->IsUnarmed() || HasThing());
}

float UHasanMeleeComponent::GetSpeedLimit() const
{
	return IsCarrying() ? 10000.f : IsHolding() ? HostageSpeed : bStriking || bTakedown ? 60.f : bGuard ? 175.f : 10000.f;
}

FVector UHasanMeleeComponent::GetWantedWay() const
{
	const FVector Stick = Hasan->GetLastMovementInputVector().GetSafeNormal2D();
	return Stick.IsNearlyZero() ? Hasan->GetActorForwardVector() : Stick;
}

ACitizen* UHasanMeleeComponent::FindTarget(double Distance, double Cosine) const
{
	const AStreetPeople* People = AStreetPeople::Find(GetWorld());
	if (!People)
	{
		return nullptr;
	}
	const FVector Here = Hasan->GetActorLocation();
	ACitizen* Standing = People->FindInFront(Here, GetWantedWay(), Distance, Cosine, /*bUprightOnly*/ true);
	return Standing ? Standing : People->FindInFront(Here, GetWantedWay(), FMath::Min(Distance, 190.0), Cosine, /*bUprightOnly*/ false);
}

ACitizen* UHasanMeleeComponent::FindVictim() const
{
	const AStreetPeople* People = AStreetPeople::Find(GetWorld());
	ACitizen* Somebody = People ? People->FindInFront(Hasan->GetActorLocation(), Hasan->GetActorForwardVector(), GrabReach, 0.6, /*bUprightOnly*/ true) : nullptr;
	if (!Somebody || Somebody->IsFighting() || Somebody->GetState() == ECitizenState::Held)
	{
		return nullptr;
	}
	const double Same = FVector::DotProduct(Somebody->GetActorForwardVector(), (Somebody->GetActorLocation() - Hasan->GetActorLocation()).GetSafeNormal2D());
	// Somebody with the hands up lets it happen from every side
	return Same > 0.3 || Somebody->GetState() == ECitizenState::HandsUp ? Somebody : nullptr;
}

// ---------------------------------------------------------------------------------------------
// Buttons
// ---------------------------------------------------------------------------------------------

void UHasanMeleeComponent::Press()
{
	if (!Hasan || bThrowing)
	{
		return;
	}
	if (HasThing())
	{
		ThrowThing();
		return;
	}
	if (IsCarrying())
	{
		PutDown();
		return;
	}
	if (ACitizen* Held = Hostage.Get())
	{
		StartTakedown(*Held);
		return;
	}
	Charge = 0.f;
}

void UHasanMeleeComponent::Release()
{
	if (Charge >= 0.f)
	{
		Charge = -1.f;
		if (bStriking || bTakedown)
		{
			NextBlow = 1;
		}
		else
		{
			Strike(/*bHeavy*/ false);
		}
	}
}

bool UHasanMeleeComponent::Dodge()
{
	if (!Hasan || !bGuard || DodgeTime >= 0.f || IsHolding() || (bStriking && !bLanded) || Hasan->Health->GetStamina() < 0.05f)
	{
		return false;
	}
	Hasan->Health->UseStamina(7.f);
	bStriking = false;
	DodgeTime = 0.f;
	const FVector Stick = Hasan->GetLastMovementInputVector().GetSafeNormal2D();
	DodgeWay = Stick.IsNearlyZero() ? -Hasan->GetActorForwardVector() : Stick;
	const double Aside = FVector::DotProduct(DodgeWay, Hasan->GetActorRightVector());
	const EPersonMove Move = FMath::Abs(Aside) < 0.5 ? EPersonMove::DodgeBack : Aside > 0.0 ? EPersonMove::DodgeRight : EPersonMove::DodgeLeft;
	Hasan->Body->Acting->Start(Move, DodgeLength);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Swing, Hasan->GetActorLocation(), 0.4f);
	return true;
}

bool UHasanMeleeComponent::UseHands()
{
	if (!Hasan || bTakedown || bThrowing || bStriking)
	{
		return Hasan && (bTakedown || bThrowing);
	}
	if (ACitizen* Held = Hostage.Get())
	{
		// A push in the back, and they fly
		Hostage = nullptr;
		Hasan->Body->Acting->SetAct(EPersonAct::None);
		Hasan->Body->Acting->Start(EPersonMove::Shove, 0.45f);
		Held->Release(Hasan->GetActorForwardVector() * 430.0 + FVector(0.0, 0.0, 70.0));
		return true;
	}
	if (HasThing())
	{
		LetGoOfThing();
		return true;
	}
	if (IsCarrying())
	{
		PutDown();
		return true;
	}
	if (ACitizen* Victim = FindVictim())
	{
		if (Victim->Grab(Hasan))
		{
			Seize(*Victim);
			Hasan->Body->Acting->SetAct(EPersonAct::Grab);
			// One hand holds them, the other one is only free for a small gun
			const int32 Held = Hasan->Weapons->GetHeldSlot();
			if (Held != 1 && Held != 2)
			{
				Hasan->Weapons->Select(Hasan->Weapons->IsCarried(1) && Held > 0 ? 1 : 0);
			}
			AStreetPeople::Report(GetWorld(), EStreetNoise::Scream, Victim->GetActorLocation(), Hasan);
			return true;
		}
	}
	if (AThrowable* Near = AThrowable::FindNear(GetWorld(), Hasan->GetActorLocation() - FVector(0.0, 0.0, 70.0), 125.0))
	{
		Hasan->Weapons->Select(0);
		WantedThing = Near;
		Hasan->Body->Acting->Start(EPersonMove::PickUp, 0.7f);
		return true;
	}
	if (ACitizen* Somebody = FindBody())
	{
		Hasan->Weapons->Select(0);
		WantedLoad = Somebody;
		Hasan->Body->Acting->Start(EPersonMove::PickUp, 1.1f);
		return true;
	}
	return false;
}

// ---------------------------------------------------------------------------------------------
// A dead body over his shoulder
// ---------------------------------------------------------------------------------------------

ACitizen* UHasanMeleeComponent::FindBody() const
{
	ACitizen* Best = nullptr;
	double Nearest = 115.0;
	for (TActorIterator<ACitizen> It(GetWorld()); It; ++It)
	{
		const FVector Way = It->GetMiddle() - Hasan->GetActorLocation();
		if (It->CanBeCarried() && FMath::Abs(Way.Z) < 140.0 && Way.Size2D() < Nearest && FVector::DotProduct(Way.GetSafeNormal2D(), Hasan->GetActorForwardVector()) > 0.1)
		{
			Nearest = Way.Size2D();
			Best = *It;
		}
	}
	return Best;
}

void UHasanMeleeComponent::PutDown()
{
	ACitizen* Somebody = Load.Get();
	if (!Somebody || LoadInto.IsValid())
	{
		return;
	}
	if (AHasanCar* Car = Hasan->FindTrunk())
	{
		LoadInto = Car;
		LoadTime = 0.f;
		LoadFrom = Somebody->GetMiddle();
		Car->OpenTrunk(true);
		return;
	}
	Load = nullptr;
	Hasan->Body->SetLoad(0.f);
	Somebody->Body->GetRagdoll().LetGo();
	Somebody->Body->GetRagdoll().PushAll(Hasan->GetActorForwardVector() * 130.0 + Hasan->GetActorRightVector() * 60.0 + Hasan->GetVelocity());
}

void UHasanMeleeComponent::UpdateLoad(float DeltaTime)
{
	const FPersonActing& Acting = *Hasan->Body->Acting;
	if (ACitizen* Somebody = WantedLoad.Get())
	{
		if (Acting.GetMove() != EPersonMove::PickUp || !Somebody->CanBeCarried())
		{
			WantedLoad = nullptr;
		}
		else if (Acting.GetMovePart() >= FPersonActing::GetHitPart(EPersonMove::PickUp))
		{
			WantedLoad = nullptr;
			Load = Somebody;
			LoadInto = nullptr;
			LoadTime = 0.f;
			LoadFrom = Somebody->GetMiddle();
			WitnessPause = 0.5f;
			Hasan->Weapons->Say(TEXT("F / Y: put down. At the trunk of your car: hide it"));
		}
	}
	ACitizen* Somebody = Load.Get();
	if (!Somebody)
	{
		return;
	}
	LoadTime += DeltaTime;
	Hasan->Weapons->PutAwayFor(0.3f);
	const FVector Axis = Hasan->GetActorLocation() - FVector(0.0, 0.0, 92.0);
	if (AHasanCar* Car = LoadInto.Get())
	{
		// Over the edge and in. Then the tailgate falls shut
		const FVector Inside = Car->GetActorTransform().TransformPosition(FVector(-150.0, 0.0, 30.0));
		const float Part = FMath::SmoothStep(0.25f, 1.f, LoadTime);
		const FVector Way = FMath::Lerp(LoadFrom, Inside, Part) + FVector(0.0, 0.0, 45.0 * FMath::Sin(UE_PI * Part));
		Hasan->Body->SetLoad(1.f - Part);
		Somebody->Body->GetRagdoll().Hold(Way, Hasan->GetActorRightVector(), Axis, 0.0);
		if (LoadTime > 1.05f)
		{
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Thud, Inside, 0.7f);
			Hasan->Weapons->Say(TEXT("The body is in the trunk"));
			Somebody->Destroy();
			Load = nullptr;
			LoadInto = nullptr;
			Hasan->Body->SetLoad(0.f);
			Car->OpenTrunk(false);
		}
		return;
	}
	const float Up = FMath::SmoothStep(0.f, 0.55f, LoadTime);
	Hasan->Body->SetLoad(Up);
	const FVector Shoulder = Hasan->Body->GetComponentTransform().TransformPosition(Hasan->Body->GetChestMove().TransformPosition(FVector(1.0, 17.0, 161.0)));
	Somebody->Body->GetRagdoll().Hold(FMath::Lerp(LoadFrom, Shoulder, Up), Hasan->GetActorRightVector(), Axis, 150.0 * Up);

	// ---- It bleeds on him, and people see it ----
	StainPause -= DeltaTime;
	if (StainPause <= 0.f && Up >= 1.f && Somebody->GetBleeding() > 0.f)
	{
		StainPause = FMath::FRandRange(0.8f, 1.8f);
		Hasan->Body->AddStain(Shoulder + Hasan->GetActorForwardVector() * FMath::FRandRange(-14.0, 14.0) - FVector(0.0, 0.0, FMath::FRandRange(8.0, 45.0)), FMath::FRandRange(3.f, 7.f));
		if (AGore* Gore = AGore::Get(GetWorld()))
		{
			Gore->Drip(Somebody->Body->GetHeadPlace(), Hasan->GetVelocity() * 0.4, 1);
		}
	}
	WitnessPause -= DeltaTime;
	if (WitnessPause <= 0.f)
	{
		WitnessPause = 1.6f;
		AStreetPeople::Report(GetWorld(), EStreetNoise::Scream, Hasan->GetActorLocation(), Hasan);
	}
}

// ---------------------------------------------------------------------------------------------
// Every picture
// ---------------------------------------------------------------------------------------------

void UHasanMeleeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Hasan)
	{
		return;
	}
	FPersonActing& Acting = *Hasan->Body->Acting;
	const bool bBusy = !Hasan->GetController() || Hasan->Body->IsBusyWithCar() || Hasan->Body->IsTumbling() || Hasan->GetDownTime() >= 0.f || Hasan->IsRolling() || Hasan->IsClimbing() || Hasan->Swim->IsSwimming() || Hasan->GetOpenTrunk();
	if (bBusy)
	{
		Interrupt();
		return;
	}
	UpdateLoad(DeltaTime);
	SinceBlow += DeltaTime;
	CounterTime = FMath::Max(0.f, CounterTime - DeltaTime);
	UpdateHint();

	// ---- Picking up: the hand is down there in the middle of the movement ----
	if (AThrowable* Near = WantedThing.Get())
	{
		if (Acting.GetMove() != EPersonMove::PickUp)
		{
			WantedThing = nullptr;
		}
		else if (Acting.GetMovePart() >= FPersonActing::GetHitPart(EPersonMove::PickUp))
		{
			WantedThing = nullptr;
			Thing = Near;
			Near->PickUp(Hasan->Body);
			FGunHold Hold;
			Hold.bOneHand = true;
			Hasan->Body->SetGun(Near->GetMesh(), Hold);
			Hasan->Weapons->Say(TEXT("Attack button: throw"));
		}
	}
	if (HasThing() && Hasan->Weapons->GetHeldSlot() > 0)
	{
		LetGoOfThing(); // he has drawn a gun
	}
	if (bThrowing)
	{
		if (Acting.GetMove() != EPersonMove::Throw)
		{
			bThrowing = false;
		}
		else if (HasThing() && Acting.GetMovePart() >= FPersonActing::GetHitPart(EPersonMove::Throw))
		{
			// To the middle of the screen
			FVector Eye;
			FVector Look;
			const FBulletHit Aim = Hasan->Weapons->FindAim(Eye, Look);
			AThrowable* Flying = Thing.Get();
			Thing = nullptr;
			Hasan->Body->SetGun(nullptr, FGunHold());
			const FVector From = Flying->GetActorLocation();
			Flying->Throw(AExplosive::FindThrow(From, Aim.bHit ? Aim.Point : Eye + Look * 2500.0, 1850.0) + Hasan->GetVelocity() * 0.4, Hasan);
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Throw, From);
		}
	}

	// ---- Fists up ----
	bGuard = bGuardWanted && IsInCharge() && !IsHolding() && !HasThing() && !IsCarrying();
	if (!IsHolding() && !Hasan->HasSurrendered() && !Hasan->WasArrested() && !Hasan->AreHandsBusy())
	{
		Acting.SetAct(bGuard ? EPersonAct::Guard : EPersonAct::None);
	}
	if (!bStriking && bGuard)
	{
		Target = FindTarget(650.0, 0.1);
	}
	const ACitizen* LookingAt = Target.Get();
	if (LookingAt && !LookingAt->IsDead() && (bGuard || bStriking))
	{
		FacingYaw = static_cast<float>((LookingAt->GetMiddle() - Hasan->GetActorLocation()).Rotation().Yaw);
	}
	else if (bStriking)
	{
		FacingYaw = static_cast<float>(GetWantedWay().Rotation().Yaw);
	}
	else
	{
		FacingYaw = static_cast<float>(Hasan->GetControlRotation().Yaw);
	}
	Hasan->Body->SetStrafing(IsFacing() && !Hasan->Weapons->IsFacingAim());

	if (DodgeTime >= 0.f)
	{
		DodgeTime += DeltaTime;
		UCharacterMovementComponent* MoveComp = Hasan->GetCharacterMovement();
		if (MoveComp->IsMovingOnGround())
		{
			const float Part = FMath::Clamp(DodgeTime / DodgeLength, 0.f, 1.f);
			MoveComp->Velocity = DodgeWay * (DodgeSpeed * (1.f - Part * Part));
		}
		if (DodgeTime >= DodgeLength)
		{
			DodgeTime = -1.f;
		}
	}

	if (IsHolding())
	{
		UpdateHostage(DeltaTime);
	}

	// ---- The button is held long enough for a heavy one ----
	if (Charge >= 0.f)
	{
		Charge += DeltaTime;
		if (Charge > HeavyHold)
		{
			Charge = -1.f;
			if (bStriking || bTakedown)
			{
				NextBlow = 2;
			}
			else
			{
				Strike(/*bHeavy*/ true);
			}
		}
	}

	// ---- A blow on its way ----
	if (bStriking)
	{
		const EPersonMove Move = Acting.GetMove();
		const float Part = Acting.GetMovePart();
		if (Move == EPersonMove::None || Move >= EPersonMove::FlinchHigh)
		{
			bStriking = false;
		}
		else if (!bLanded)
		{
			// One step towards them, so that it does not end just in front of the nose
			const ACitizen* Somebody = Target.Get();
			const FVector To = Somebody ? Somebody->GetMiddle() - Hasan->GetActorLocation() : FVector::ZeroVector;
			UCharacterMovementComponent* MoveComp = Hasan->GetCharacterMovement();
			if (Somebody && MoveComp->IsMovingOnGround())
			{
				const double Wanted = Move == EPersonMove::BellyPush ? 70.0 : Somebody->IsUpright() ? 84.0 : 62.0;
				MoveComp->Velocity = To.GetSafeNormal2D() * FMath::Clamp((To.Size2D() - Wanted) * 9.0, 0.0, 520.0);
			}
			if (Part >= FPersonActing::GetHitPart(Move))
			{
				bLanded = true;
				Land();
			}
		}
		else if (NextBlow > 0 && Part > 0.72f)
		{
			bStriking = false;
		}
	}
	if (bTakedown)
	{
		ACitizen* Somebody = Hostage.Get();
		if (!Somebody || Acting.GetMove() != EPersonMove::Takedown)
		{
			bTakedown = false;
			Hostage = nullptr;
			Acting.SetAct(EPersonAct::None);
		}
		else if (Acting.GetMovePart() >= FPersonActing::GetHitPart(EPersonMove::Takedown))
		{
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Crack, Somebody->GetActorLocation(), 0.8f);
			Hostage = nullptr;
			Somebody->TakeDown(Hasan);
			Acting.SetAct(EPersonAct::None);
			bTakedown = false;
		}
	}
	if (!bStriking && !bTakedown && NextBlow > 0)
	{
		const bool bHeavy = NextBlow == 2;
		NextBlow = 0;
		Strike(bHeavy);
	}
}

// ---------------------------------------------------------------------------------------------
// Blows
// ---------------------------------------------------------------------------------------------

void UHasanMeleeComponent::Strike(bool bHeavy)
{
	if (!Hasan || !IsInCharge() || IsHolding() || HasThing() || !Hasan->GetCharacterMovement()->IsMovingOnGround() || (DodgeTime >= 0.f && DodgeTime < 0.3f))
	{
		return;
	}
	const bool bTool = Hasan->Weapons->IsHoldingTool();
	Target = FindTarget(330.0, 0.25);
	ACitizen* Somebody = Target.Get();
	const double Far = Somebody ? (Somebody->GetMiddle() - Hasan->GetActorLocation()).Size2D() : 1000.0;

	// Somebody who has not noticed him: quietly, from behind
	if (Somebody && !bHeavy && !bTool && Somebody->IsUnaware() && Somebody == FindVictim())
	{
		if (Somebody->Grab(Hasan))
		{
			Somebody->Say(TEXT("Mmpf!"), 0.6f);
			Seize(*Somebody);
			StartTakedown(*Somebody);
			return;
		}
	}

	Hasan->Health->UseStamina(bHeavy ? 5.f : 2.f);
	const bool bLying = Somebody && !Somebody->IsUpright();
	bCounterBlow = CounterTime > 0.f && Somebody && !bLying;
	CounterTime = 0.f;
	const FBlow* Blow = nullptr;
	Combo = SinceBlow < 0.9f ? Combo + 1 : 0;
	bool bMirrored = false;
	if (bTool)
	{
		Blow = bHeavy || bCounterBlow || bLying ? &HeavyTool : &ToolBlows[Combo % 2];
	}
	else if (bLying)
	{
		Blow = &Stomp;
	}
	else if (bCounterBlow)
	{
		Blow = &CounterBlow;
	}
	else if (bHeavy)
	{
		Blow = Far < 115.0 ? &Belly : &HeavyKick;
	}
	else
	{
		Blow = &QuickBlows[Combo % 3];
	}
	bHeavyBlow = bHeavy || bCounterBlow || (!bTool && !bLying && Combo % 3 == 2 && FMath::FRand() < 0.35f);
	Hasan->Body->Acting->Start(Blow->Move, Blow->Length, bMirrored);
	bStriking = true;
	bLanded = false;
	SinceBlow = 0.f;
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Swing, Hasan->GetActorLocation(), bTool ? 0.9f : 0.55f);
}

void UHasanMeleeComponent::Land()
{
	const bool bTool = Hasan->Weapons->IsHoldingTool();
	const double Reach = bTool ? ToolReach : ArmReach;
	const FVector Here = Hasan->GetActorLocation();
	ACitizen* Somebody = Target.Get();
	if (Somebody)
	{
		const FVector To = Somebody->GetMiddle() - Here;
		if (To.Size2D() > Reach || FVector::DotProduct(To.GetSafeNormal2D(), Hasan->GetActorForwardVector()) < 0.35)
		{
			Somebody = nullptr;
		}
	}
	const AStreetPeople* People = AStreetPeople::Find(GetWorld());
	if (!Somebody && People)
	{
		Somebody = People->FindInFront(Here, Hasan->GetActorForwardVector(), Reach, 0.5, /*bUprightOnly*/ false);
	}
	if (Somebody)
	{
		LandOn(*Somebody);
	}
	else
	{
		LandOnThings();
	}
}

void UHasanMeleeComponent::LandOn(ACitizen& Somebody)
{
	const EPersonMove Move = Hasan->Body->Acting->GetMove();
	const bool bTool = Hasan->Weapons->IsHoldingTool();
	const FBlow* Blow = &HeavyKick;
	for (const FBlow& Quick : QuickBlows)
	{
		Blow = Quick.Move == Move ? &Quick : Blow;
	}
	if (bTool)
	{
		Blow = bHeavyBlow ? &HeavyTool : Move == EPersonMove::SwingSide ? &ToolBlows[0] : &ToolBlows[1];
	}
	else if (bCounterBlow)
	{
		Blow = &CounterBlow;
	}
	else if (Move == EPersonMove::BellyPush)
	{
		Blow = &Belly;
	}
	else if (!Somebody.IsUpright())
	{
		Blow = &Stomp;
	}

	const FVector Middle = Somebody.GetMiddle();
	FPersonHit Hit;
	Hit.Kind = bTool ? EHitKind::Tool : EHitKind::Fist;
	Hit.Way = (Middle - Hasan->GetActorLocation()).GetSafeNormal2D();
	Hit.Damage = Blow->Damage * (bCounterBlow && bTool ? 1.6f : 1.f) * Hasan->Skills->GetBlow();
	Hit.Push = Blow->Push;
	Hit.bHeavy = bHeavyBlow;
	Hit.By = Hasan;
	const bool bHigh = Move != EPersonMove::Kick && Move != EPersonMove::BellyPush;
	if (Somebody.IsUpright())
	{
		Hasan->Skills->Practise(ESkill::Strength, bHeavyBlow ? 0.006f : 0.003f);
	}
	if (Somebody.IsUpright())
	{
		Hit.Point = bHigh ? Somebody.Body->GetHeadPlace() : Somebody.Body->GetBonePlace(EHasanBone::Chest);
		if (Move == EPersonMove::SwingSide && FMath::FRand() < 0.4f)
		{
			Hit.Point = Somebody.Body->GetBonePlace(FMath::RandBool() ? EHasanBone::Chest : EHasanBone::UpperArmL);
		}
		Hit.Point -= Hit.Way * 11.0;
	}
	else
	{
		Hit.Point = FMath::RandBool() ? Somebody.Body->GetHeadPlace() : Somebody.Body->GetBonePlace(EHasanBone::Chest);
		Hit.Way = (Hit.Way * 0.5 - FVector(0.0, 0.0, 1.0)).GetSafeNormal();
		Hit.Point -= Hit.Way * 9.0;
	}
	Somebody.TakeHit(Hit);

	const bool bHard = bHeavyBlow || bTool;
	UHasanWeaponsComponent::PlayAt(GetWorld(), bTool ? EGunSound::ToolHit : bHard ? EGunSound::PunchHeavy : EGunSound::Punch, Hit.Point);
	Hasan->ShakeCamera(bHard ? 0.28f : 0.1f);
	if (bTool || Hit.Damage > 20.f)
	{
		// Some of it lands on himself
		Hasan->Body->AddStain(Hasan->Body->GetComponentTransform().TransformPosition(FVector(22.0, FMath::FRandRange(-20.0, 26.0), FMath::FRandRange(95.0, 160.0))), FMath::FRandRange(1.2f, 3.2f));
	}
	AStreetPeople::Report(GetWorld(), EStreetNoise::Fight, Hit.Point, Hasan);
}

void UHasanMeleeComponent::LandOnThings()
{
	const bool bTool = Hasan->Weapons->IsHoldingTool();
	const EPersonMove Move = Hasan->Body->Acting->GetMove();
	const FVector Ahead = Hasan->GetActorForwardVector();
	const FVector Chest = Hasan->GetActorLocation() + FVector(0.0, 0.0, Move == EPersonMove::Kick ? -10.0 : 32.0);
	const FBulletHit Hit = UHasanWeaponsComponent::Trace(GetWorld(), Chest, Chest + Ahead * (bTool ? 125.0 : 100.0), Hasan);
	if (!Hit.bHit)
	{
		return;
	}
	ACrashEffects* Effects = ACrashEffects::Get(GetWorld());
	if (AHasanCar* Car = Cast<AHasanCar>(Hit.Actor))
	{
		// The wrench breaks windows, bends metal and scratches paint. Fists only make a noise
		if (bTool || bHeavyBlow)
		{
			Car->TakeBullet(Cast<UProceduralMeshComponent>(Hit.Target), Hit.Section, Hit.Point, Ahead, bTool ? 6000.f : 9000.f, bTool ? 0.6f : 0.2f);
		}
		if (bTool && Effects)
		{
			Effects->AddSparks(Hit.Point, Hit.Normal, FVector::ZeroVector, 6, 0.35f);
		}
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitMetal, Hit.Point, bTool ? 0.9f : 0.4f);
	}
	else if (ACrate* Crate = Cast<ACrate>(Hit.Actor))
	{
		// A kick or the wrench breaks a board
		if (Effects)
		{
			Effects->AddDust(Hit.Point + Hit.Normal * 3.0, Hit.Normal, 5.f);
		}
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitWood, Hit.Point, 0.6f);
		Crate->TakeBullet(Cast<UProceduralMeshComponent>(Hit.Target), Hit.Point, Ahead, bTool || bHeavyBlow ? 0.85f : 0.2f);
	}
	else if (ASpeedCamera* Camera = Cast<ASpeedCamera>(Hit.Actor))
	{
		if (bTool && Effects)
		{
			Effects->AddSparks(Hit.Point, Hit.Normal, FVector::ZeroVector, 8, 0.4f);
		}
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitMetal, Hit.Point, bTool ? 0.9f : 0.4f);
		Camera->TakeHit(Hit.Point, bTool ? 0.4f : bHeavyBlow ? 0.2f : 0.05f);
	}
	else if (APetrolStation* Station = Cast<APetrolStation>(Hit.Actor))
	{
		if (bTool && Effects)
		{
			Effects->AddSparks(Hit.Point, Hit.Normal, FVector::ZeroVector, 8, 0.4f);
		}
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitMetal, Hit.Point, bTool ? 0.9f : 0.4f);
		Station->TakeHit(Hit.Point, bTool ? 0.4f : 0.05f, GetOwner());
	}
	else
	{
		if (Effects)
		{
			Effects->AddDust(Hit.Point + Hit.Normal * 3.0, Hit.Normal, 5.f);
		}
		UHasanWeaponsComponent::PlayAt(GetWorld(), bTool ? EGunSound::ToolHit : EGunSound::Punch, Hit.Point, 0.5f);
	}
	Hasan->ShakeCamera(0.1f);
}

float UHasanMeleeComponent::Defend(const FPersonHit& Hit)
{
	const bool bBlow = Hit.Kind == EHitKind::Fist || Hit.Kind == EHitKind::Tool || Hit.Kind == EHitKind::Thrown;
	if (bBlow && IsDodging())
	{
		if (CounterTime <= 0.f)
		{
			CounterTime = CounterWindow;
			Hasan->Weapons->Say(TEXT("Hit back now!"));
		}
		return 0.f;
	}
	const bool bFromFront = FVector::DotProduct(Hit.Way, Hasan->GetActorForwardVector()) < -0.2;
	if (bBlow && bGuard && !bStriking && bFromFront)
	{
		return 0.4f;
	}
	return 1.f;
}

// ---------------------------------------------------------------------------------------------
// Somebody in his arm
// ---------------------------------------------------------------------------------------------

void UHasanMeleeComponent::Seize(ACitizen& Somebody)
{
	Hostage = &Somebody;
	HostageFrom = Somebody.GetActorLocation();
	HostageYaw = static_cast<float>(Somebody.GetActorRotation().Yaw);
	HoldTime = 0.f;
}

void UHasanMeleeComponent::StartTakedown(ACitizen& Somebody)
{
	bTakedown = true;
	bStriking = false;
	Hasan->Body->Acting->SetAct(EPersonAct::Grab);
	Hasan->Body->Acting->Start(EPersonMove::Takedown, 0.95f);
	UpdateHostage(0.f);
}

void UHasanMeleeComponent::UpdateHostage(float DeltaTime)
{
	ACitizen* Somebody = Hostage.Get();
	if (!Somebody || Somebody->GetState() != ECitizenState::Held)
	{
		// Shot dead in his arm: he lets the body fall
		Hostage = nullptr;
		bTakedown = false;
		Hasan->Body->Acting->SetAct(EPersonAct::None);
		return;
	}
	const FRotator Yaw(0.0, Hasan->GetActorRotation().Yaw, 0.0);
	HoldTime += DeltaTime;
	const float Pulled = FMath::SmoothStep(0.f, 0.28f, HoldTime);
	const FVector Place = Hasan->GetActorLocation() + Yaw.RotateVector(HostagePlace) - FVector(0.0, 0.0, 4.0);
	const double Turn = FRotator::NormalizeAxis(Yaw.Yaw - HostageYaw);
	Somebody->CarryTo(FMath::Lerp(HostageFrom, Place, Pulled), static_cast<float>(HostageYaw + Turn * Pulled), Hasan->GetVelocity());
	if (!bTakedown && Somebody->GetStruggle() >= 1.f)
	{
		// An elbow in the belly, and they are free
		Hostage = nullptr;
		Hasan->Body->Acting->SetAct(EPersonAct::None);
		Somebody->Release(FVector::ZeroVector);
		FPersonHit Elbow;
		Elbow.Kind = EHitKind::Fist;
		Elbow.Damage = 7.f;
		Elbow.Way = -Hasan->GetActorForwardVector();
		Elbow.Point = Hasan->GetActorLocation() + Hasan->GetActorForwardVector() * 25.0;
		Elbow.By = Somebody;
		Hasan->TakeHit(Elbow);
	}
}

// ---------------------------------------------------------------------------------------------
// Throwing, and the rest
// ---------------------------------------------------------------------------------------------

void UHasanMeleeComponent::ThrowThing()
{
	bThrowing = true;
	Hasan->Weapons->EndNotice();
	Hasan->Body->Acting->Start(EPersonMove::Throw, 0.6f);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Swing, Hasan->GetActorLocation(), 0.5f);
}

void UHasanMeleeComponent::LetGoOfThing()
{
	if (AThrowable* Held = Thing.Get())
	{
		Held->Drop();
		if (Hasan->Weapons->GetHeldSlot() == 0)
		{
			Hasan->Body->SetGun(nullptr, FGunHold());
		}
	}
	Thing = nullptr;
	bThrowing = false;
}

void UHasanMeleeComponent::Interrupt()
{
	if (!Hasan)
	{
		return;
	}
	Charge = -1.f;
	NextBlow = 0;
	DodgeTime = -1.f;
	WantedThing = nullptr;
	WantedLoad = nullptr;
	Hint = nullptr;
	if (ACitizen* Somebody = Load.Get())
	{
		Load = nullptr;
		LoadInto = nullptr;
		Somebody->Body->GetRagdoll().LetGo();
	}
	Hasan->Body->SetLoad(0.f);
	if (HasThing())
	{
		LetGoOfThing();
	}
	if (ACitizen* Held = Hostage.Get())
	{
		Hostage = nullptr;
		Held->Release(FVector::ZeroVector);
	}
	const EPersonAct Does = Hasan->Body->Acting->GetAct();
	if (bGuard || bStriking || bTakedown || bThrowing || (Does != EPersonAct::None && Does != EPersonAct::Eat))
	{
		Hasan->Body->Acting->SetAct(EPersonAct::None);
		Hasan->Body->Acting->StopMove();
	}
	Hasan->Body->SetStrafing(false);
	bGuard = bStriking = bTakedown = bThrowing = false;
}

void UHasanMeleeComponent::UpdateHint()
{
	HintPause -= GetWorld()->GetDeltaSeconds();
	if (HintPause > 0.f)
	{
		return;
	}
	HintPause = 0.15f;
	Hint = nullptr;
	if (IsHolding())
	{
		Hint = bTakedown ? nullptr : TEXT("F / Y: push away");
	}
	else if (IsCarrying())
	{
		Hint = LoadInto.IsValid() ? nullptr : Hasan->IsAtTrunk() ? TEXT("F / Y: into the trunk") : nullptr;
	}
	else if (!HasThing() && !WantedThing.IsValid() && !bStriking)
	{
		if (FindVictim())
		{
			Hint = TEXT("F / Y: grab");
		}
		else if (AThrowable::FindNear(GetWorld(), Hasan->GetActorLocation() - FVector(0.0, 0.0, 70.0), 125.0))
		{
			Hint = TEXT("F / Y: pick up");
		}
		else if (FindBody())
		{
			Hint = TEXT("F / Y: shoulder the body");
		}
	}
}
