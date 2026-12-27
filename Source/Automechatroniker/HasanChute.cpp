// Grand Theft Automechatroniker

#include "HasanChute.h"
#include "AutoModel.h"
#include "Automechatroniker.h"
#include "ChuteBag.h"
#include "GunSounds.h"
#include "HasanBalance.h"
#include "HasanBodyComponent.h"
#include "HasanCharacter.h"
#include "HasanHealth.h"
#include "HasanSkills.h"
#include "HasanSwim.h"
#include "HasanVelo.h"
#include "HasanWeapons.h"
#include "WaterSound.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "HAL/IConsoleManager.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/ChuteCanopy.inl"

namespace
{
	/** From here he turns onto his belly: so fast, and so far above the ground (cm/s, cm) */
	constexpr double ChuteFallSpeed = 1000.0;
	constexpr double ChuteFallHeight = 2200.0;
	/** Lower than this nothing opens any more */
	constexpr double ChuteLowest = 700.0;
	/** As fast as air lets him fall: arms and legs out, and head first */
	constexpr double ChuteSlowFall = 5000.0;
	constexpr double ChuteFastFall = 7600.0;
	constexpr double ChuteDrift = 1500.0;

	/** Under the cloth: forwards and down, as it flies by itself, with the stick pushed, with the brakes a little, and with all of them */
	constexpr double ChuteGlide = 950.0;
	constexpr double ChuteSink = 470.0;
	constexpr double ChuteQuickGlide = 1450.0;
	constexpr double ChuteQuickSink = 760.0;
	constexpr double ChuteSlowGlide = 560.0;
	constexpr double ChuteSlowSink = 390.0;
	constexpr double ChuteFlareGlide = 330.0;
	constexpr double ChuteFlareSink = 90.0;
	/** So long the brakes help. After that it stops flying */
	constexpr float ChuteFlareLasts = 1.9f;
	constexpr double ChuteFoldedSink = 1250.0;

	/** Landing at less than this is standing up, and more than that is an accident (cm/s) */
	constexpr double ChuteSoft = 300.0;
	constexpr double ChuteHard = 640.0;

	/** Between his shoulders, on the standing model */
	const FVector ChuteShoulders(-3.0, 0.0, 146.0);
	const FVector ChuteBackPlace(-16.0, 0.0, 122.0);
	constexpr double ChuteHips = 94.0;

	FAutoConsoleCommandWithWorldAndArgs ChuteCommand(TEXT("auto.Chute"), TEXT("Throws Hasan out of a plane that is not there. auto.Chute 400: metres above the ground."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			for (TActorIterator<AHasanCharacter> It(World); It; ++It)
			{
				if (It->GetController())
				{
					const double Metres = Args.Num() > 0 ? FMath::Clamp(FCString::Atoi(*Args[0]), 20, 3000) : 400.0;
					It->Chute->PutOn();
					It->SetActorLocation(It->GetActorLocation() + FVector(0.0, 0.0, 100.0 * Metres), false, nullptr, ETeleportType::TeleportPhysics);
					It->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
				}
			}
		}));
}

void UHasanChuteComponent::BeginPlay()
{
	Super::BeginPlay();
	Hasan = Cast<AHasanCharacter>(GetOwner());
	const auto MakeMesh = [this](USceneComponent* Parent)
	{
		UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(GetOwner());
		Mesh->SetupAttachment(Parent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->RegisterComponent();
		Mesh->SetVisibility(false);
		return Mesh;
	};
	Pack = MakeMesh(Hasan->Body);
	AChuteBag::BuildPack(Pack);
	Cloth = MakeMesh(Hasan->GetRootComponent());
	AutoModels::Build(Cloth, AutoData_ChuteCanopy::Model);
	Wind = NewObject<UWaterSoundComponent>(GetOwner());
	Wind->Recording = EHissingSound::Wind;
	Wind->RegisterComponent();
}

void UHasanChuteComponent::PutOn()
{
	bWorn = true;
	bWarned = false;
	Hasan->Weapons->Say(TEXT("Now find something high. Space / X opens it in the air"));
}

void UHasanChuteComponent::TakeOff()
{
	bWorn = false;
	Stop();
}

void UHasanChuteComponent::Stop()
{
	if (Step != EStep::None)
	{
		Step = EStep::None;
		if (Hasan->GetCharacterMovement()->MovementMode == MOVE_Flying && !Hasan->Swim->IsSwimming())
		{
			Hasan->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
			Hasan->GetCharacterMovement()->Velocity = Speed;
		}
	}
	Cloth->SetVisibility(false);
	bPulls = false;
	Flare = 0.f;
}

double UHasanChuteComponent::MeasureHeight() const
{
	constexpr double Furthest = 120000.0;
	const FVector Middle = Hasan->GetActorLocation();
	const double Half = Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FCollisionQueryParams Ray(SCENE_QUERY_STAT(HasanChute), false, Hasan);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Middle, Middle - FVector(0.0, 0.0, Furthest), ECC_Pawn, Ray))
	{
		return FMath::Max(0.0, Middle.Z - Half - Hit.ImpactPoint.Z);
	}
	return Furthest; // no ground, or it is not loaded yet
}

// ---------------------------------------------------------------------------------------------
// The buttons
// ---------------------------------------------------------------------------------------------

bool UHasanChuteComponent::Press()
{
	if (!bWorn || Hasan->GetDownTime() >= 0.f || Hasan->Body->IsBusyWithCar())
	{
		return false;
	}
	if (Step == EStep::Hangs)
	{
		bPulls = true;
		return true;
	}
	const bool bInAir = Step == EStep::Falls || Hasan->GetCharacterMovement()->MovementMode == MOVE_Falling;
	if (!bInAir || Hasan->GetVelocity().Z > -120.0 || MeasureHeight() < ChuteLowest)
	{
		return Step == EStep::Falls;
	}

	// ---- It opens ----
	if (Step == EStep::None)
	{
		StartFall();
	}
	Step = EStep::Hangs;
	StepTime = 0.f;
	Opened = 0.f;
	Flare = FlareTime = Folded = Held = 0.f;
	bPulls = false;
	SwingSpeed = FVector2D(-160.0, FMath::FRandRange(-60.0, 60.0));
	Yaw = Speed.Size2D() > 250.0 ? Speed.Rotation().Yaw : Hasan->GetActorRotation().Yaw;
	Cloth->SetVisibility(true);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::ChuteOpen, Hasan->GetActorLocation(), 1.f);
	Hasan->ShakeCamera(0.35f);
	Hasan->Weapons->Say(TEXT("Stick: steer, faster, slower. Hold Space / X right before the ground"));
	return true;
}

bool UHasanChuteComponent::CutLoose()
{
	if (Step != EStep::Hangs || StepTime < 0.5f)
	{
		return false;
	}
	DropCloth(false);
	Stop();
	return true;
}

void UHasanChuteComponent::DropCloth(bool bHeap)
{
	bWorn = false;
	Cloth->SetVisibility(false);
	if (bHeap)
	{
		const double Half = Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FVector Behind = FRotator(0.0, Yaw, 0.0).Vector() * -260.0;
		FVector Place = Hasan->GetActorLocation() + Behind;
		FCollisionQueryParams Ray(SCENE_QUERY_STAT(HasanChute), false, Hasan);
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Place + FVector(0.0, 0.0, 60.0), Place - FVector(0.0, 0.0, 700.0), ECC_Visibility, Ray))
		{
			Place = Hit.ImpactPoint;
		}
		else
		{
			Place.Z -= Half;
		}
		AChuteBag::LeaveHeap(GetWorld(), Place, static_cast<float>(Yaw));
	}
}

// ---------------------------------------------------------------------------------------------
// In the air
// ---------------------------------------------------------------------------------------------

void UHasanChuteComponent::StartFall()
{
	if (Hasan->Velo->IsRiding())
	{
		Hasan->Velo->ThrowOff(Hasan->GetVelocity());
	}
	Speed = Hasan->GetCharacterMovement()->Velocity;
	Hasan->LoseControl();
	UCharacterMovementComponent* MoveComp = Hasan->GetCharacterMovement();
	MoveComp->SetMovementMode(MOVE_Flying);
	MoveComp->MaxFlySpeed = 9000.f;
	MoveComp->BrakingDecelerationFlying = 0.f;
	Step = EStep::Falls;
	StepTime = FlightTime = 0.f;
	Yaw = Hasan->GetActorRotation().Yaw;
	TurnRate = 0.f;
	Swing = SwingSpeed = FVector2D::ZeroVector;
	Highest = MeasureHeight();
	bWarned = false;
	Hasan->Skills->Count(EHasanCount::ChuteJumps);
	UE_LOG(LogAuto, Log, TEXT("Hasan falls, %d m"), FMath::RoundToInt32(0.01 * Highest));
}

void UHasanChuteComponent::Update(float DeltaSeconds)
{
	if (!Hasan || DeltaSeconds <= 0.f)
	{
		return;
	}
	Clock += DeltaSeconds;
	const bool bOut = !Hasan->GetController() || Hasan->GetDownTime() >= 0.f || Hasan->Body->IsBusyWithCar() || Hasan->Swim->IsSwimming() || Hasan->Balance->IsFallen();
	if (Step != EStep::None && bOut)
	{
		if (Step == EStep::Hangs)
		{
			bWorn = false;
		}
		Stop();
	}
	if (Step == EStep::None && bWorn && !bOut && Hasan->GetCharacterMovement()->MovementMode == MOVE_Falling && Hasan->GetVelocity().Z < -ChuteFallSpeed && !Hasan->IsClimbing())
	{
		Height = MeasureHeight();
		if (Height > ChuteFallHeight)
		{
			StartFall();
		}
	}
	if (Step != EStep::None)
	{
		StepTime += DeltaSeconds;
		FlightTime += DeltaSeconds;
		Height = MeasureHeight();
		Hasan->Weapons->PutAwayFor(0.3f);
		if (Step == EStep::Falls)
		{
			Fall(DeltaSeconds);
		}
		else
		{
			Hang(DeltaSeconds);
		}
	}
	ShowPose(DeltaSeconds);
	Stick = FVector2D::ZeroVector;
}

void UHasanChuteComponent::Fall(float DeltaSeconds)
{
	UCharacterMovementComponent* MoveComp = Hasan->GetCharacterMovement();
	const FVector2D Now = Stick / FMath::Max(1.0, Stick.Size());
	const double Looks = Hasan->GetController()->GetControlRotation().Yaw;
	const FVector Wish = FRotator(0.0, Looks, 0.0).RotateVector(FVector(Now.Y, Now.X, 0.0));
	// Pushed forwards he goes head first
	Dive = FMath::FInterpTo(Dive, FMath::Max(0.f, static_cast<float>(Now.Y)), DeltaSeconds, 1.6f);
	const double Fastest = FMath::Lerp(ChuteSlowFall, ChuteFastFall, static_cast<double>(Dive));
	Speed.Z -= 980.0 * (1.0 - FMath::Square(FMath::Min(0.0, Speed.Z) / Fastest)) * DeltaSeconds;
	const double Follow = 1.0 - FMath::Exp(-0.9 * DeltaSeconds);
	Speed.X += (Wish.X * ChuteDrift * (1.0 + 0.6 * Dive) - Speed.X) * Follow;
	Speed.Y += (Wish.Y * ChuteDrift * (1.0 + 0.6 * Dive) - Speed.Y) * Follow;
	const double Turn = FRotator::NormalizeAxis(Looks - Yaw);
	Yaw += Turn * (1.0 - FMath::Exp(-2.2 * DeltaSeconds));
	TurnRate = FMath::FInterpTo(TurnRate, FMath::Clamp(static_cast<float>(Turn) * 1.2f, -70.f, 70.f), DeltaSeconds, 4.f);
	MoveComp->Velocity = Speed;
	Hasan->SetActorRotation(FRotator(0.0, Yaw, 0.0));
	if (Height + Speed.Z * DeltaSeconds * 2.0 < 60.0)
	{
		// The rest is up to the ground: see AHasanCharacter::Landed
		Step = EStep::None;
		MoveComp->SetMovementMode(MOVE_Falling);
		MoveComp->Velocity = Speed;
	}
}

void UHasanChuteComponent::Hang(float DeltaSeconds)
{
	UCharacterMovementComponent* MoveComp = Hasan->GetCharacterMovement();
	const FVector2D Now = Hasan->IsFrozen() ? FVector2D::ZeroVector : Stick / FMath::Max(1.0, Stick.Size());
	Opened = FMath::Min(1.f, Opened + DeltaSeconds / 1.5f);
	Folded = FMath::Max(0.f, Folded - DeltaSeconds);
	const FVector Heading = FRotator(0.0, Yaw, 0.0).Vector();

	// ---- A wall or a tree in the way ----
	const double Real = FVector::DotProduct(Hasan->GetVelocity(), Heading);
	const double Flown = FVector::DotProduct(Speed, Heading);
	if (StepTime > 1.f && Folded <= 0.f && Flown > 350.0 && Real < 0.4 * Flown)
	{
		Folded = 1.6f;
		Speed *= 0.2;
		Yaw = FRotator::NormalizeAxis(Yaw + 150.0);
		SwingSpeed.X -= 220.0;
		Hasan->Health->Hurt(static_cast<float>(Flown) * 0.012f);
		Hasan->ShakeCamera(0.4f);
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Thud, Hasan->GetActorLocation(), 0.9f);
	}

	Held = StepTime > 0.5f && Speed.Z < -40.0 && Hasan->GetVelocity().Z > 0.3 * Speed.Z ? Held + DeltaSeconds : 0.f;

	// ---- The brakes ----
	Flare = FMath::FInterpConstantTo(Flare, bPulls ? 1.f : 0.f, DeltaSeconds, bPulls ? 3.f : 2.f);
	FlareTime = bPulls ? FlareTime + DeltaSeconds : FMath::Max(0.f, FlareTime - 0.6f * DeltaSeconds);
	if (FlareTime > ChuteFlareLasts && Folded <= 0.f)
	{
		Folded = 1.4f;
		FlareTime = 0.6f;
		bPulls = false;
		SwingSpeed.X += 140.0;
		Hasan->Weapons->Say(TEXT("Too much brake: the cloth has stopped flying!"));
	}

	const double Forward = Now.Y;
	double Glide = Forward > 0.0 ? FMath::Lerp(ChuteGlide, ChuteQuickGlide, Forward) : FMath::Lerp(ChuteGlide, ChuteSlowGlide, -Forward);
	double Sink = Forward > 0.0 ? FMath::Lerp(ChuteSink, ChuteQuickSink, Forward) : FMath::Lerp(ChuteSink, ChuteSlowSink, -Forward);
	Glide = FMath::Lerp(Glide, ChuteFlareGlide, static_cast<double>(Flare));
	Sink = FMath::Lerp(Sink, ChuteFlareSink, static_cast<double>(Flare));
	TurnRate = FMath::FInterpTo(TurnRate, static_cast<float>(Now.X) * 78.f * (1.f - 0.6f * Flare), DeltaSeconds, 2.4f);
	Sink += 3.2 * FMath::Abs(TurnRate); // a spiral costs height
	if (Folded > 0.f)
	{
		Glide *= 0.3;
		Sink = ChuteFoldedSink;
	}
	// The more it opens the more it holds
	const double Holds = FMath::Square(static_cast<double>(Opened));
	Yaw = FRotator::NormalizeAxis(Yaw + TurnRate * Holds * DeltaSeconds);
	const FVector Ahead = FRotator(0.0, Yaw, 0.0).Vector();
	const double Pull = 1.0 - FMath::Exp(-(0.15 + 3.0 * Holds) * DeltaSeconds);
	Speed.X += (Ahead.X * Glide - Speed.X) * Pull;
	Speed.Y += (Ahead.Y * Glide - Speed.Y) * Pull;
	if (Holds < 0.1)
	{
		Speed.Z -= 700.0 * DeltaSeconds;
	}
	Speed.Z += FMath::Clamp((-Sink - Speed.Z) * (1.0 - FMath::Exp(-(0.3 + 3.4 * Holds) * DeltaSeconds)), -1100.0 * DeltaSeconds, 4600.0 * DeltaSeconds);

	// ---- He swings below it like a bell ----
	const FVector2D Wanted(-9.0 * Flare - 5.0 * FMath::Min(0.0, Forward) + 4.0 * FMath::Max(0.0, Forward), 0.34 * TurnRate);
	const float Short = FMath::Min(DeltaSeconds, 0.05f);
	SwingSpeed += ((Wanted - Swing) * 7.0 - SwingSpeed * 1.9) * Short;
	Swing += SwingSpeed * Short;
	Swing.X = FMath::Clamp(Swing.X, -40.0, 40.0);
	Swing.Y = FMath::Clamp(Swing.Y, -48.0, 48.0);

	MoveComp->Velocity = Speed;
	Hasan->SetActorRotation(FRotator(0.0, Yaw, 0.0));
	if (Height < 5.0 + FMath::Max(0.0, -Speed.Z) * DeltaSeconds * 1.5 || Held > (Height < 120.0 ? 0.05f : 0.3f))
	{
		Land();
	}
}

void UHasanChuteComponent::Land()
{
	const double Down = -Speed.Z;
	const FVector Along = Speed.GetSafeNormal2D() * Speed.Size2D();
	const int32 Metres = FMath::RoundToInt32(0.01 * Highest);
	const int32 Seconds = FMath::RoundToInt32(FlightTime);
	DropCloth(true);
	Step = EStep::None;
	Flare = 0.f;
	bPulls = false;
	UCharacterMovementComponent* MoveComp = Hasan->GetCharacterMovement();
	MoveComp->SetMovementMode(MOVE_Falling);
	MoveComp->Velocity = Along + FVector(0.0, 0.0, -60.0);
	Hasan->FindFeet();
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Thud, Hasan->GetActorLocation(), Down < ChuteSoft ? 0.25f : 0.9f);
	UE_LOG(LogAuto, Log, TEXT("Hasan lands at %d cm/s"), FMath::RoundToInt32(Down));
	if (Down < ChuteSoft)
	{
		Hasan->Weapons->Say(*FString::Printf(TEXT("Like a feather. A feather of 110 kilos. %d m, %d seconds"), Metres, Seconds));
	}
	else if (Down < ChuteHard)
	{
		MoveComp->SetMovementMode(MOVE_Walking);
		Hasan->Balance->Push(Along * 0.4 + FVector(1.0, 0.0, 0.0));
		Hasan->Weapons->Say(*FString::Printf(TEXT("Down. Next time hold Space / X right before the ground. %d m, %d seconds"), Metres, Seconds));
	}
	else
	{
		Hasan->Balance->Fall(Along * 0.8 + FVector(0.0, 0.0, -0.4 * Down));
		Hasan->Health->Hurt(static_cast<float>(Down - 450.0) * 0.045f);
		Hasan->ShakeCamera(0.5f);
	}
}

// ---------------------------------------------------------------------------------------------
// What one sees and hears
// ---------------------------------------------------------------------------------------------

FString UHasanChuteComponent::GetHint() const
{
	if (Step == EStep::None)
	{
		return FString();
	}
	const int32 Metres = FMath::RoundToInt32(0.01 * Height);
	if (Step == EStep::Falls)
	{
		return Height < 16000.0 ? FString::Printf(TEXT("OPEN IT!  %d m  Space / X!"), Metres) : FString::Printf(TEXT("%d m    %d km/h    Space / X: open the parachute"), Metres, FMath::RoundToInt32(-0.036 * Speed.Z));
	}
	if (Height < 420.0)
	{
		return TEXT("NOW!  Hold Space / X!");
	}
	return Height < 1500.0 ? FString::Printf(TEXT("%d m    Space / X: not yet ..."), Metres) : FString::Printf(TEXT("%d m"), Metres);
}

void UHasanChuteComponent::ShowPose(float DeltaSeconds)
{
	const bool bHangs = Step == EStep::Hangs;
	Amount = FMath::FInterpConstantTo(Amount, Step != EStep::None ? 1.f : 0.f, DeltaSeconds, Step != EStep::None ? 1.8f : 4.f);
	Hanging = FMath::FInterpTo(Hanging, bHangs ? 1.f : 0.f, DeltaSeconds, bHangs ? 4.f : 6.f);
	if (Hasan->Balance->IsBusy() || Hasan->Body->IsBusyWithCar() || Hasan->Swim->IsSwimming())
	{
		Amount = 0.f;
	}
	View = FMath::FInterpTo(View, bHangs ? 1.f : Step == EStep::Falls ? 0.35f : 0.f, DeltaSeconds, 1.6f);

	FChutePose Pose;
	Pose.Amount = Amount;
	Pose.Hangs = Hanging;
	Pose.Dive = Dive;
	Pose.Turn = FMath::Clamp(TurnRate / 78.f, -1.f, 1.f);
	Pose.Flare = Flare;
	Pose.Seconds = Clock;
	Pose.Swing = Swing * Hanging;
	Hasan->Body->SetChute(Pose);

	const bool bPack = bWorn && Hasan->Body->IsVisible() && !Hasan->Body->IsSitting();
	if (Pack->IsVisible() != bPack)
	{
		Pack->SetVisibility(bPack);
	}
	if (bPack)
	{
		const FTransform& Chest = Hasan->Body->GetChestMove();
		Pack->SetRelativeLocationAndRotation(Chest.TransformPosition(ChuteBackPlace - FVector(Hasan->Body->GetBackLoad(), 0.0, 0.0)), Chest.GetRotation() * FRotator(-4.0, 0.0, 0.0).Quaternion());
	}
	if (bHangs)
	{
		// It comes out of the bag as a long thing, then the air opens it from the middle to the sides
		const double Long = FMath::Min(1.0, 2.6 * Opened);
		const double Breathes = 1.0 + 0.012 * FMath::Sin(9.0 * Clock) + 0.03 * FMath::Sin(3.1 * Clock) * (1.0 - Opened);
		const double Wide = FMath::Lerp(0.09, 1.0, FMath::Square(FMath::Clamp((Opened - 0.25) / 0.75, 0.0, 1.0))) * (Folded > 0.f ? 0.62 + 0.12 * FMath::Sin(21.0 * Clock) : 1.0);
		const FQuat Turned = FRotator(Swing.X - 6.0 * Flare, 0.0, Swing.Y).Quaternion();
		const FVector Middle(0.0, 0.0, ChuteHips - Hasan->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		Cloth->SetRelativeLocationAndRotation(Middle + Turned.RotateVector(ChuteShoulders - FVector(0.0, 0.0, ChuteHips)), Turned);
		Cloth->SetRelativeScale3D(FVector(FMath::Lerp(0.3, 1.0, static_cast<double>(Opened)), Wide * Breathes, FMath::Max(0.05, Long)));
	}
	const float Rush = Step != EStep::None ? FMath::Clamp(static_cast<float>(Speed.Size()) / 5000.f, 0.f, 1.2f) : 0.f;
	Wind->Wanted = Rush > 0.02f ? 0.1f + 0.75f * Rush : 0.f;
	Wind->Pace = 0.75f + 0.4f * Rush;
}
