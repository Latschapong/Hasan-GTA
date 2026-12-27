// Grand Theft Automechatroniker

#include "Mission.h"
#include "EdiDeals.h"
#include "Automechatroniker.h"
#include "AutoSave.h"
#include "Flat.h"
#include "GarageJobs.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "KebabStand.h"
#include "MissionNightShift.h"
#include "Police.h"
#include "Rampage.h"
#include "StreetEvents.h"
#include "StreetRace.h"
#include "UsePlace.h"
#include "Villa.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace
{
	constexpr float FadeTime = 0.35f;
	/** The picture stays black for so long, while things are put in place (s) */
	constexpr float DarkLength = 0.25f;
	/** How near he has to be to start one (cm) */
	constexpr double MissionReach = 170.0;
}

AMissions::AMissions()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

AMissions* AMissions::Find(const UWorld* World)
{
	for (TActorIterator<AMissions> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

AMissions* AMissions::Get(UWorld* World)
{
	AMissions* There = Find(World);
	return There || !World ? There : World->SpawnActor<AMissions>(AMissions::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, FActorSpawnParameters());
}

void AMissions::BeginPlay()
{
	Super::BeginPlay();

	All.Add(MakeShared<FMissionNightShift>());
	GarageJobs::AddAll(All);
	Rampages::AddAll(All);
	StreetRaces::AddAll(All);
	for (const TSharedRef<FMission>& Each : All)
	{
		Each->Missions = this;
	}

	const TWeakObjectPtr<AMissions> Self(this);
	FUsePlace Beginning;
	Beginning.Owner = this;
	Beginning.GetHint = [Self](const AHasanCharacter& Hasan)
	{
		const int32 Index = Self.IsValid() ? Self->FindStartHere(Hasan) : INDEX_NONE;
		if (Index == INDEX_NONE)
		{
			return FString();
		}
		const APolice* Police = APolice::Find(Self->GetWorld());
		return Police && Police->GetStars() > 0 ? FString(TEXT("Not now: first get rid of the police")) : FString::Printf(TEXT("E / D-pad right: %s"), Self->All[Index]->GetTitle());
	};
	Beginning.Use = [Self](AHasanCharacter& Hasan)
	{
		const int32 Index = Self.IsValid() ? Self->FindStartHere(Hasan) : INDEX_NONE;
		return Index != INDEX_NONE && Self->StartMission(Index);
	};
	UsePlaces::Add(Beginning);

	AutoSaves::AddPart(TEXT("Missions"),
		[Self](UAutoSaveGame& Game)
		{
			if (Self.IsValid())
			{
				Game.Texts.Add(TEXT("MissionsDone"), FString::Join(Self->Done, TEXT(",")));
				for (const TPair<FString, int32>& Decision : Self->Decisions)
				{
					Game.Numbers.Add(TEXT("Decision.") + Decision.Key, Decision.Value);
				}
			}
		},
		[Self](const UAutoSaveGame& Game)
		{
			if (Self.IsValid())
			{
				Self->Done.Reset();
				Game.Texts.FindRef(TEXT("MissionsDone")).ParseIntoArray(Self->Done, TEXT(","));
				Self->Decisions.Reset();
				for (const TPair<FString, double>& Number : Game.Numbers)
				{
					if (Number.Key.StartsWith(TEXT("Decision.")))
					{
						Self->Decisions.Add(Number.Key.RightChop(9), FMath::RoundToInt32(Number.Value));
					}
				}
			}
		});
}

void AMissions::EndPlay(const EEndPlayReason::Type EndReason)
{
	if (Current != INDEX_NONE)
	{
		AutoSaves::Forbid(false); // the next game begins with a clean slate
		Current = INDEX_NONE;
	}
	Super::EndPlay(EndReason);
}

// ---------------------------------------------------------------------------------------------
// Little helpers for the missions
// ---------------------------------------------------------------------------------------------

AHasanCharacter* AMissions::GetHasan() const
{
	for (TActorIterator<AHasanCharacter> It(GetWorld()); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

AHasanCar* AMissions::GetHisCar() const
{
	const AHasanCharacter* Hasan = GetHasan();
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		if (Hasan && It->IsDrivenBy(Hasan))
		{
			return *It;
		}
	}
	return nullptr;
}

APlayerController* AMissions::GetPlayer() const
{
	return GetWorld()->GetFirstPlayerController();
}

bool AMissions::IsUseHeld() const
{
	const APlayerController* Player = GetPlayer();
	return Player && (Player->IsInputKeyDown(EKeys::E) || Player->IsInputKeyDown(EKeys::Gamepad_DPad_Right));
}

FVector AMissions::FindGround(const FVector& Place) const
{
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(MissionGround), /*bTraceComplex*/ false);
	FHitResult Hit;
	const bool bHit = GetWorld()->LineTraceSingleByObjectType(Hit, Place + FVector(0.0, 0.0, 150.0), Place - FVector(0.0, 0.0, 600.0), FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams);
	return bHit ? Hit.ImpactPoint : Place;
}

void AMissions::PutHasan(const FVector& Ground, float Yaw)
{
	AHasanCharacter* Hasan = GetHasan();
	if (!Hasan)
	{
		return;
	}
	if (AHasanCar* Car = GetHisCar())
	{
		Car->DropDriver();
		if (bInScene)
		{
			Hasan->Freeze(true);
		}
	}
	Hasan->GetCharacterMovement()->StopMovementImmediately();
	Hasan->SetActorLocationAndRotation(Ground + FVector(0.0, 0.0, 94.0), FRotator(0.0, Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
	if (AController* Player = Hasan->GetController())
	{
		Player->SetControlRotation(FRotator(-10.0, Yaw, 0.0));
	}
}

// ---------------------------------------------------------------------------------------------
// From the beginning to the end of a mission
// ---------------------------------------------------------------------------------------------

int32 AMissions::FindStartHere(const AHasanCharacter& Hasan) const
{
	if (Phase != EMissionPhase::Free || bInScene || Hasan.GetDownTime() >= 0.f)
	{
		return INDEX_NONE;
	}
	int32 Best = INDEX_NONE;
	double Nearest = MissionReach;
	for (int32 Index = 0; Index < All.Num(); ++Index)
	{
		FVector Place;
		const double Far = !IsDone(All[Index]->GetName()) && All[Index]->FindStart(*GetWorld(), Place) ? (Place - Hasan.GetActorLocation()).Size() : MissionReach;
		if (Far < Nearest)
		{
			Nearest = Far;
			Best = Index;
		}
	}
	return Best;
}

bool AMissions::StartMission(int32 Index)
{
	const APolice* Police = APolice::Find(GetWorld());
	if (!All.IsValidIndex(Index) || Phase != EMissionPhase::Free || (Police && Police->GetStars() > 0))
	{
		return false;
	}
	Current = Index;
	Phase = EMissionPhase::Running;
	Failures = 0;
	Part = 0;
	PassedTime = -1.f;
	AutoSaves::Forbid(true);
	UE_LOG(LogAuto, Log, TEXT("Mission %s begins"), All[Index]->GetName());
	if (AHasanCharacter* Hasan = GetHasan())
	{
		Hasan->Freeze(true);
	}
	WhenBlack([this]()
	{
		if (AHasanCharacter* Hasan = GetHasan())
		{
			Hasan->Freeze(false);
		}
		All[Current]->Enter(0, true);
	});
	return true;
}

void AMissions::EnterPart(int32 NewPart)
{
	Part = NewPart;
	Failures = 0;
	Clock = -1.f;
	Noise = -1.f;
	All[Current]->Enter(Part, false);
}

void AMissions::Fail(const TCHAR* NewReason)
{
	if (Phase != EMissionPhase::Running)
	{
		return;
	}
	Phase = EMissionPhase::Failed;
	++Failures;
	Reason = NewReason;
	Choice = 0;
	Clock = -1.f;
	Noise = -1.f;
	Talk.Stop();
	UE_LOG(LogAuto, Log, TEXT("Mission failed: %s"), NewReason);
}

void AMissions::HearBang(const FVector& Place)
{
	if (Phase == EMissionPhase::Running && !bInScene && !InTheDark)
	{
		All[Current]->HearBang(Place);
	}
	AVilla::HearBang(GetWorld(), Place);
}

bool AMissions::MaySkipPart() const
{
	return Phase == EMissionPhase::Failed && Failures >= FailuresToSkip && Current != INDEX_NONE && Part + 1 < All[Current]->GetNumParts();
}

void AMissions::TryAgain(bool bSkip)
{
	if (Phase != EMissionPhase::Failed)
	{
		return;
	}
	if (bSkip && MaySkipPart())
	{
		++Part;
		Failures = 0;
	}
	Phase = EMissionPhase::Running;
	WhenBlack([this]()
	{
		if (APolice* Police = APolice::Find(GetWorld()))
		{
			Police->EndHunt();
		}
		if (AHasanCharacter* Hasan = GetHasan())
		{
			Hasan->Freeze(false);
		}
		All[Current]->Enter(Part, true);
	});
}

void AMissions::GiveUp()
{
	if (Phase == EMissionPhase::Failed)
	{
		Finish(false);
	}
}

void AMissions::Pass(int32 Francs, const TCHAR* Extra)
{
	if (Phase != EMissionPhase::Running)
	{
		return;
	}
	const bool bJob = All[Current]->IsJob();
	if (!All[Current]->MayRepeat())
	{
		Done.AddUnique(All[Current]->GetName());
	}
	PassedHead = All[Current]->GetPassedHead();
	PassedTitle = All[Current]->GetTitle();
	PassedText = UHasanWalletComponent::ToText(Francs);
	if (Extra)
	{
		PassedText += FString(TEXT("   ")) + Extra;
	}
	PassedTime = 0.f;
	if (AHasanCharacter* Hasan = GetHasan())
	{
		if (bJob)
		{
			Hasan->Wallet->AddToAccount(Francs);
		}
		else
		{
			Hasan->Wallet->AddCash(Francs);
		}
	}
	Finish(true);
}

void AMissions::Leave()
{
	if (Phase == EMissionPhase::Running)
	{
		Finish(false);
	}
}

void AMissions::Shout(const FString& Text, float Seconds)
{
	ShoutText = Text;
	ShoutTime = ShoutLength = FMath::Max(0.1f, Seconds);
}

void AMissions::Announce(const TCHAR* Head, const FString& Title, const FString& Text)
{
	PassedHead = Head;
	PassedTitle = Title;
	PassedText = Text;
	PassedTime = 0.f;
}

void AMissions::Finish(bool bPassed)
{
	UE_LOG(LogAuto, Log, TEXT("Mission %s: %s"), All[Current]->GetName(), bPassed ? TEXT("passed") : TEXT("given up"));
	All[Current]->CleanUp(bPassed);
	Current = INDEX_NONE;
	Phase = EMissionPhase::Free;
	Goal.Reset();
	bHasPlace = false;
	Clock = -1.f;
	Noise = -1.f;
	Talk.Stop();
	if (AHasanCharacter* Hasan = GetHasan())
	{
		Hasan->Freeze(false);
	}
	AutoSaves::Forbid(false);
}

void AMissions::SetGoal(const FString& Text)
{
	if (Goal != Text)
	{
		Goal = Text;
		GoalNew = 1.f;
	}
	bHasPlace = false;
}

void AMissions::SetGoal(const FString& Text, const FVector& Place)
{
	SetGoal(Text);
	bHasPlace = true;
	GoalPlace = Place;
}

void AMissions::SetNews(const TCHAR* Name, TArray<FTalkLine>&& Lines)
{
	NewsName = Name;
	News = MoveTemp(Lines);
	NewsPause = 12.f;
}

const TCHAR* AMissions::GetTitle() const
{
	return Current != INDEX_NONE ? All[Current]->GetTitle() : TEXT("");
}

void AMissions::GetMarkers(TArray<FMissionMarker>& OutMarkers) const
{
	if (Phase == EMissionPhase::Running && bHasPlace && !bInScene)
	{
		OutMarkers.Add({ GoalPlace, Goal, false });
	}
	if (Phase != EMissionPhase::Free)
	{
		return;
	}
	FMissionMarker Errand;
	const AStreetEvents* Events = AStreetEvents::Find(GetWorld());
	if (Events && Events->GetMarker(Errand))
	{
		OutMarkers.Add(Errand);
	}
	const AEdiDeals* Deals = AEdiDeals::Find(GetWorld());
	const AHasanCar* Driven = GetHisCar();
	FVector Drop;
	if (Deals && Driven && Deals->WantsCar(*Driven, Drop))
	{
		OutMarkers.Add({ Drop, TEXT("Edi buys cars"), true });
	}
	for (TActorIterator<AVilla> It(GetWorld()); It; ++It)
	{
		// Only what he has heard of. The others he has to find
		if (It->IsEmpty() && It->IsWorthIt())
		{
			OutMarkers.Add({ It->GetActorLocation(), TEXT("Nobody at home"), true });
		}
	}
	for (TActorIterator<AFlat> It(GetWorld()); It; ++It)
	{
		if (It->IsOwned())
		{
			OutMarkers.Add({ It->GetActorLocation(), It->GetFlatName(), true, true });
		}
	}
	for (TActorIterator<AKebabStand> It(GetWorld()); It; ++It)
	{
		if (It->IsOwned())
		{
			OutMarkers.Add({ It->GetActorLocation(), It->GetStandName(), true, true });
		}
	}
	bool bJobs = false;
	for (const TSharedRef<FMission>& Each : All)
	{
		FVector Place = FVector::ZeroVector;
		if (IsDone(Each->GetName()) || (Each->IsJob() && bJobs) || !Each->FindStart(*GetWorld(), Place))
		{
			continue;
		}
		// One arrow for the whole board
		bJobs |= Each->IsJob();
		OutMarkers.Add({ Place, Each->IsJob() ? FString(TEXT("Jobs")) : FString(Each->GetTitle()), true, Each->IsJob() });
	}
}

// ---------------------------------------------------------------------------------------------
// Scenes
// ---------------------------------------------------------------------------------------------

void AMissions::WhenBlack(TFunction<void()>&& What)
{
	InTheDark = MoveTemp(What);
}

bool AMissions::FadeThrough(TFunction<void()>&& What)
{
	AHasanCharacter* Hasan = GetHasan();
	if (bInScene || InTheDark || !Hasan || Hasan->IsFrozen())
	{
		return false;
	}
	Hasan->Freeze(true);
	WhenBlack([this, Then = MoveTemp(What)]()
	{
		Then();
		if (AHasanCharacter* Somebody = GetHasan())
		{
			Somebody->Freeze(false);
		}
	});
	return true;
}

void AMissions::PlayScene(FMissionScene&& NewScene)
{
	Scene = MoveTemp(NewScene);
	bInScene = true;
	Shot = INDEX_NONE;
	SceneTime = 0.f;
	SkipTime = 0.f;
	Talk.Stop();
	if (AHasanCharacter* Hasan = GetHasan())
	{
		Hasan->Freeze(true);
	}
	if (AHasanCar* Car = GetHisCar())
	{
		Car->DisableInput(nullptr);
	}
	WhenBlack([this]()
	{
		if (Scene.Begin)
		{
			Scene.Begin();
		}
		if (AHasanCharacter* Hasan = GetHasan())
		{
			Hasan->Freeze(true); // he may have been in a car a moment ago
		}
		if (!Camera)
		{
			Camera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, FActorSpawnParameters());
			if (Camera)
			{
				Camera->GetCameraComponent()->bConstrainAspectRatio = false;
			}
		}
		NextShot();
		if (APlayerController* Player = GetPlayer())
		{
			Player->SetViewTarget(Camera);
		}
	});
}

void AMissions::AddShots(TArray<FSceneShot>&& NewShots)
{
	Scene.Shots.Append(MoveTemp(NewShots));
}

void AMissions::NextShot()
{
	++Shot;
	ShotTime = 0.f;
	Choice = 0;
	if (!Scene.Shots.IsValidIndex(Shot))
	{
		return;
	}
	// A copy: what happens at the beginning may add more shots
	const FSceneShot Now = Scene.Shots[Shot];
	if (Now.Lines.Num() > 0)
	{
		Talk.Start(Now.Voice.IsEmpty() ? *FString::Printf(TEXT("%s%d"), *Scene.Name, Shot + 1) : *Now.Voice, Now.Lines);
	}
	if (Now.Begin)
	{
		Now.Begin();
	}
	ShowShot();
}

void AMissions::ShowShot()
{
	if (!Camera || !Scene.Shots.IsValidIndex(Shot))
	{
		return;
	}
	const FSceneShot& Now = Scene.Shots[Shot];
	const double Part01 = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(ShotTime / FMath::Max(1.f, 1.15f * Now.Seconds), 0.f, 1.f));
	const FVector Eye = FMath::Lerp(Now.From, Now.To, Part01);
	const FVector Look = FMath::Lerp(Now.Look, Now.LookTo, Part01);
	Camera->SetActorLocationAndRotation(Eye, (Look - Eye).Rotation());
	Camera->GetCameraComponent()->SetFieldOfView(Now.FieldOfView);
}

const FString* AMissions::GetOptions() const
{
	const bool bOpen = bInScene && Scene.Shots.IsValidIndex(Shot) && !Scene.Shots[Shot].Options[0].IsEmpty() && !Talk.IsBusy() && ShotTime > 0.3f && !InTheDark;
	return bOpen ? Scene.Shots[Shot].Options : nullptr;
}

void AMissions::SkipScene()
{
	// Everything that would have happened still happens, only faster. A question is still asked
	Talk.Stop();
	while (Scene.Shots.IsValidIndex(Shot + 1))
	{
		NextShot();
		Talk.Stop();
		if (!Scene.Shots[Shot].Options[0].IsEmpty())
		{
			ShotTime = Scene.Shots[Shot].Seconds;
			return;
		}
	}
	EndScene();
}

void AMissions::EndScene()
{
	WhenBlack([this]()
	{
		bInScene = false;
		Talk.Stop();
		if (AHasanCharacter* Hasan = GetHasan())
		{
			Hasan->Freeze(false);
		}
		const TFunction<void()> End = MoveTemp(Scene.End);
		Scene = FMissionScene();
		if (End)
		{
			End();
		}
		APlayerController* Player = GetPlayer();
		if (Player && Player->GetPawn() && !bInScene)
		{
			Player->SetViewTarget(Player->GetPawn());
		}
		for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
		{
			It->EnableInput(nullptr);
		}
	});
}

void AMissions::UpdateScene(float DeltaSeconds)
{
	// ---- Black, do what has to be done, and back ----
	if (InTheDark)
	{
		Fade = FMath::Min(1.f, Fade + DeltaSeconds / FadeTime);
		if (Fade >= 1.f)
		{
			const TFunction<void()> What = MoveTemp(InTheDark);
			InTheDark = nullptr;
			DarkTime = DarkLength;
			What();
		}
	}
	else if (DarkTime > 0.f)
	{
		DarkTime -= DeltaSeconds;
	}
	else
	{
		Fade = FMath::Max(0.f, Fade - DeltaSeconds / FadeTime);
	}
	Bars = FMath::FInterpConstantTo(Bars, bInScene ? 1.f : 0.f, DeltaSeconds, 3.f);
	SkipTime -= DeltaSeconds;

	if (!bInScene || Shot == INDEX_NONE || InTheDark)
	{
		return;
	}
	SceneTime += DeltaSeconds;
	ShotTime += DeltaSeconds;
	if (!Scene.Shots.IsValidIndex(Shot))
	{
		EndScene();
		return;
	}
	if (Scene.Shots[Shot].Run)
	{
		Scene.Shots[Shot].Run(ShotTime);
	}
	ShowShot();
	const bool bOver = ShotTime >= Scene.Shots[Shot].Seconds && !Talk.IsBusy();
	if (bOver && Scene.Shots[Shot].Options[0].IsEmpty())
	{
		if (Scene.Shots.IsValidIndex(Shot + 1))
		{
			NextShot();
		}
		else
		{
			EndScene();
		}
	}
}

void AMissions::StepChoice(int32 Way)
{
	const int32 Rows = Phase == EMissionPhase::Failed ? GetNumRows() : 2;
	Choice = (Choice + Way + Rows) % Rows;
}

void AMissions::Choose()
{
	if (Phase == EMissionPhase::Failed)
	{
		// Again / skip / leave it
		if (Choice == 0)
		{
			TryAgain(false);
		}
		else if (Choice == 1 && MaySkipPart())
		{
			TryAgain(true);
		}
		else
		{
			GiveUp();
		}
		return;
	}
	if (GetOptions())
	{
		const int32 Way = Choice;
		const TFunction<void(int32)> Chosen = Scene.Shots[Shot].Chosen;
		Scene.Shots[Shot].Options[0].Reset();
		Scene.Shots[Shot].Seconds = 0.f;
		if (Chosen)
		{
			Chosen(Way);
		}
	}
}

void AMissions::UpdateButtons()
{
	const APlayerController* Player = GetPlayer();
	const AHasanCharacter* Hasan = GetHasan();
	const bool bAsks = (Phase == EMissionPhase::Failed && Hasan && Hasan->GetDownTime() < 0.f) || GetOptions();
	if (!Player || InTheDark || !(bAsks || bInScene))
	{
		return;
	}
	const auto IsPressed = [Player](std::initializer_list<FKey> Keys)
	{
		for (const FKey& Key : Keys)
		{
			if (Player->WasInputKeyJustPressed(Key))
			{
				return true;
			}
		}
		return false;
	};
	const bool bOk = IsPressed({ EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom });
	if (bAsks)
	{
		if (IsPressed({ EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up }))
		{
			StepChoice(-1);
		}
		if (IsPressed({ EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down }))
		{
			StepChoice(1);
		}
		if (bOk)
		{
			Choose();
		}
	}
	else if (bOk && SceneTime > 0.7f)
	{
		if (SkipTime > 0.f)
		{
			SkipTime = 0.f;
			SkipScene();
		}
		else
		{
			SkipTime = 3.f;
		}
	}
}

void AMissions::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateButtons();
	UpdateScene(DeltaSeconds);
	Talk.Update(*this, DeltaSeconds);
	GoalNew = FMath::Max(0.f, GoalNew - DeltaSeconds / 6.f);
	ShoutTime = FMath::Max(0.f, ShoutTime - DeltaSeconds);
	if (PassedTime >= 0.f)
	{
		PassedTime = PassedTime > 7.f ? -1.f : PassedTime + DeltaSeconds;
	}

	AHasanCharacter* Hasan = GetHasan();
	if (Phase == EMissionPhase::Running && !bInScene && !InTheDark && Hasan)
	{
		if (Hasan->GetDownTime() >= 0.f)
		{
			Fail(Hasan->WasArrested() ? TEXT("Hasan was arrested.") : TEXT("Hasan was knocked out."));
		}
		else
		{
			All[Current]->Tick(DeltaSeconds);
		}
	}
	else if (Phase == EMissionPhase::Failed && Hasan && Hasan->GetDownTime() < 0.f && !Hasan->IsFrozen())
	{
		if (AHasanCar* Car = GetHisCar())
		{
			Car->DropDriver();
		}
		Hasan->Freeze(true);
	}
	else if (Phase == EMissionPhase::Free && News.Num() > 0 && !Talk.IsBusy() && GetHisCar())
	{
		NewsPause -= DeltaSeconds;
		if (NewsPause <= 0.f)
		{
			Talk.Start(*NewsName, News);
			News.Reset();
		}
	}
}
