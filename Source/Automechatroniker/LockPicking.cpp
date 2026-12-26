// Grand Theft Automechatroniker

#include "LockPicking.h"
#include "AutoModel.h"
#include "GunSounds.h"
#include "HasanCharacter.h"
#include "HasanWeapons.h"
#include "PersonActing.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/LockCore.inl"
#include "ModelData/LockPick.inl"

namespace
{
	/** Degrees to each side */
	constexpr float PickMost = 88.f;
	constexpr float PickFast = 85.f;
	/** An open lock has turned so far (degrees) */
	constexpr float LockOpenTurn = 85.f;
	constexpr float NextPickSeconds = 0.7f;
}

float ALockPicking::FindLimit(float Off, float Ease)
{
	const float Free = FMath::Lerp(4.5f, 11.f, Ease);
	const float Fades = FMath::Lerp(28.f, 48.f, Ease);
	return Off <= Free ? 1.f : 0.88f * FMath::Clamp(1.f - (Off - Free) / Fades, 0.f, 1.f);
}

ALockPicking::ALockPicking()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Lock"));
	Core = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Core"));
	Pick = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Pick"));
	for (UProceduralMeshComponent* Each : { Core.Get(), Pick.Get() })
	{
		Each->SetupAttachment(RootComponent);
		Each->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Each->SetCastShadow(false);
	}
	Torch = CreateDefaultSubobject<UPointLightComponent>(TEXT("Torch"));
	Torch->SetupAttachment(RootComponent);
	Torch->SetRelativeLocation(FVector(26.0, 12.0, 14.0));
	Torch->SetLightColor(FLinearColor(0.9f, 0.95f, 1.f));
	Torch->SetAttenuationRadius(120.f);
	Torch->SetIntensity(160.f);
	Torch->SetCastShadows(false);
}

ALockPicking* ALockPicking::Begin(AHasanCharacter& Hasan, const FTransform& Lock, float Ease, const TCHAR* Title, TFunction<void(float)>&& OnNoise, TFunction<void(bool)>&& OnEnd)
{
	UWorld* World = Hasan.GetWorld();
	APlayerController* Player = Cast<APlayerController>(Hasan.GetController());
	if (!World || !Player)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ALockPicking* Work = World->SpawnActor<ALockPicking>(ALockPicking::StaticClass(), Lock.GetLocation(), Lock.Rotator(), Params);
	if (!Work)
	{
		return nullptr;
	}
	AutoModels::Build(Work->Core, AutoData_LockCore::Model);
	AutoModels::Build(Work->Pick, AutoData_LockPick::Model);
	Work->Thief = &Hasan;
	Work->LockEase = FMath::Clamp(Ease, 0.f, 1.f);
	Work->TellNoise = MoveTemp(OnNoise);
	Work->TellEnd = MoveTemp(OnEnd);
	// Never where the pick already is
	Work->Right = FMath::FRandRange(18.f, 78.f) * (FMath::RandBool() ? 1.f : -1.f);

	Hasan.Freeze(true);
	Hasan.ActOut(EPersonAct::Fiddle);
	Work->Camera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, FActorSpawnParameters());
	if (Work->Camera)
	{
		const FVector Eye = Lock.TransformPosition(FVector(30.0, 7.0, 9.0));
		const FVector Look = Lock.TransformPosition(FVector(1.0, -1.5, 2.6));
		Work->Camera->GetCameraComponent()->bConstrainAspectRatio = false;
		Work->Camera->GetCameraComponent()->SetFieldOfView(46.f);
		Work->Camera->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
		Player->SetViewTarget(Work->Camera);
	}
	Work->Menu.Title = Title;
	Work->Menu.Text = TEXT("Turn the pick, then turn the lock. If it sticks, let go and try another place.");
	Work->Menu.Keys = TEXT("A D / left stick: pick      hold E / A: turn the lock      Backspace / B: leave");
	FListMenu::Show(Work, &Work->Menu);
	return Work;
}

void ALockPicking::Finish(bool bOpen)
{
	if (bOver)
	{
		return;
	}
	bOver = true;
	FListMenu::Show(nullptr, nullptr);
	if (AHasanCharacter* Hasan = Thief.Get())
	{
		if (Hasan->GetDownTime() < 0.f)
		{
			Hasan->Freeze(false);
		}
		if (APlayerController* Player = Cast<APlayerController>(Hasan->GetController()))
		{
			Player->SetViewTarget(Hasan);
		}
	}
	if (Camera)
	{
		Camera->Destroy();
		Camera = nullptr;
	}
	if (TellEnd)
	{
		TellEnd(bOpen);
	}
	Destroy();
}

void ALockPicking::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AHasanCharacter* Hasan = Thief.Get();
	const APlayerController* Player = Hasan ? Cast<APlayerController>(Hasan->GetController()) : nullptr;
	if (bOver || !Player)
	{
		Finish(false);
		return;
	}
	Time += DeltaSeconds;
	if (OpenTime >= 0.f)
	{
		OpenTime -= DeltaSeconds;
		if (OpenTime < 0.f)
		{
			Finish(true);
		}
		return;
	}
	if (FListMenu::ReadKeyOrLeave(*Hasan) == EListKey::Back)
	{
		Finish(false);
		return;
	}

	// The button that has brought him here is still down for a moment
	const bool bTurn = Time > 0.35f && PickPause <= 0.f
		&& (Player->IsInputKeyDown(EKeys::E) || Player->IsInputKeyDown(EKeys::Enter) || Player->IsInputKeyDown(EKeys::SpaceBar) || Player->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom));
	const float Limit = FindLimit(FMath::Abs(Angle - Right), LockEase);
	if (PickPause > 0.f)
	{
		PickPause -= DeltaSeconds;
		if (PickPause <= 0.f)
		{
			Pick->SetVisibility(true);
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, GetActorLocation(), 0.12f);
		}
	}
	else if (!bTurn && Turned < 0.02f)
	{
		// ---- The pick moves only while the lock is at rest ----
		const float Stick = Player->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
		const float Keys = (Player->IsInputKeyDown(EKeys::D) || Player->IsInputKeyDown(EKeys::Right) || Player->IsInputKeyDown(EKeys::Gamepad_DPad_Right) ? 1.f : 0.f)
			- (Player->IsInputKeyDown(EKeys::A) || Player->IsInputKeyDown(EKeys::Left) || Player->IsInputKeyDown(EKeys::Gamepad_DPad_Left) ? 1.f : 0.f);
		const float Wanted = FMath::Abs(Stick) > 0.2f ? Stick : Keys;
		AngleSpeed = Wanted == 0.f ? 0.f : FMath::FInterpTo(AngleSpeed, Wanted * PickFast, DeltaSeconds, 5.f);
		Angle = FMath::Clamp(Angle + AngleSpeed * DeltaSeconds, -PickMost, PickMost);
		ScratchPause -= DeltaSeconds;
		if (AngleSpeed != 0.f && ScratchPause <= 0.f)
		{
			ScratchPause = 0.16f;
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, GetActorLocation(), 0.04f);
		}
	}

	float Shake = 0.f;
	if (bTurn)
	{
		Turned = FMath::Min(Limit, Turned + 1.5f * DeltaSeconds);
		if (Turned >= 1.f)
		{
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Pump, GetActorLocation(), 0.3f);
			AHasanCharacter::Rumble(GetWorld(), 0.5f, 0.15f);
			Menu.Text = TEXT("Open.");
			OpenTime = 0.45f;
		}
		else if (Turned >= Limit - 0.001f)
		{
			// ---- It sticks, and the pick bends ----
			Shake = 1.f;
			Strain += DeltaSeconds * FMath::Lerp(1.5f, 0.8f, LockEase);
			ScratchPause -= DeltaSeconds;
			if (ScratchPause <= 0.f)
			{
				ScratchPause = 0.11f;
				UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, GetActorLocation(), 0.1f);
				AHasanCharacter::Rumble(GetWorld(), 0.2f + 0.3f * Strain, 0.08f);
			}
			if (Strain >= 1.f)
			{
				Strain = 0.f;
				Turned = 0.f;
				PickPause = NextPickSeconds;
				Pick->SetVisibility(false);
				++Broken;
				Menu.Text = Broken == 1 ? TEXT("The pick is broken. He has another one.") : Broken < 5 ? TEXT("One more broken. Not everybody has slept through that.") : TEXT("He has bought these online. By the kilo.");
				UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Crack, GetActorLocation(), 0.35f);
				if (TellNoise)
				{
					TellNoise(1.f);
				}
			}
		}
	}
	else
	{
		Turned = FMath::Max(0.f, Turned - 4.f * DeltaSeconds);
		Strain = FMath::Max(0.f, Strain - 0.35f * DeltaSeconds);
	}
	if (bTurn && !bWasTurning)
	{
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, GetActorLocation(), 0.15f);
	}
	bWasTurning = bTurn;

	const float Trembles = Shake * (1.2f + 2.f * Strain) * FMath::Sin(75.f * Time);
	const auto Roll = [](float Degrees) { return FQuat(FVector(1.0, 0.0, 0.0), FMath::DegreesToRadians(static_cast<double>(Degrees))); };
	Core->SetRelativeRotation(Roll(LockOpenTurn * Turned + 0.4f * Trembles));
	Pick->SetRelativeRotation(Roll(Angle + 0.25f * LockOpenTurn * Turned + Trembles));
}
