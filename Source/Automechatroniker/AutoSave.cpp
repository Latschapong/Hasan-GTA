// Grand Theft Automechatroniker

#include "AutoSave.h"
#include "Automechatroniker.h"
#include "Flat.h"
#include "HasanBalance.h"
#include "CarNitrous.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanHealth.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "ImpoundYard.h"
#include "Police.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const TCHAR* const SaveSlots[2] = { TEXT("Hasan"), TEXT("HasanAuto") };

	struct FSavePart
	{
		TFunction<void(UAutoSaveGame&)> Write;
		TFunction<void(const UAutoSaveGame&)> Read;
	};

	TMap<FString, FSavePart>& SaveParts()
	{
		static TMap<FString, FSavePart> Parts;
		return Parts;
	}

	TFunction<bool(AHasanCharacter& Hasan, const FVector& Place, float Yaw)>& SaveArrival()
	{
		static TFunction<bool(AHasanCharacter& Hasan, const FVector& Place, float Yaw)> Arrival;
		return Arrival;
	}

	int32 SavingForbidden = 0;

	/** In the editor the name of a level has a number in front */
	FString GetLevelName(const UWorld* World)
	{
		FString Name = World->GetMapName();
		Name.RemoveFromStart(World->StreamingLevelsPrefix);
		return Name;
	}

	AHasanCharacter* FindSavedHasan(const UWorld* World)
	{
		for (TActorIterator<AHasanCharacter> It(World); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	FAutoConsoleCommandWithWorldAndArgs SaveCommand(TEXT("auto.Save"), TEXT("Saves the game."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			AutoSaves::Save(World, /*bAuto*/ false);
		}));

	FAutoConsoleCommandWithWorldAndArgs LoadCommand(TEXT("auto.Load"), TEXT("Back to the last saved moment."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			AutoSaves::Load(World);
		}));

	FAutoConsoleCommandWithWorldAndArgs NewGameCommand(TEXT("auto.NewGame"), TEXT("Forgets everything that was saved. Start the game again after it."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld*)
		{
			for (const TCHAR* Slot : SaveSlots)
			{
				UGameplayStatics::DeleteGameInSlot(Slot, 0);
			}
		}));
}

void AutoSaves::Forbid(bool bForbid)
{
	SavingForbidden = FMath::Max(0, SavingForbidden + (bForbid ? 1 : -1));
}

bool AutoSaves::IsForbidden()
{
	return SavingForbidden > 0;
}

void AutoSaves::AddPart(const FString& Name, const TFunction<void(UAutoSaveGame&)>& Write, const TFunction<void(const UAutoSaveGame&)>& Read)
{
	SaveParts().Add(Name, { Write, Read });
}

void AutoSaves::SetArrival(const TFunction<bool(AHasanCharacter& Hasan, const FVector& Place, float Yaw)>& Arrival)
{
	SaveArrival() = Arrival;
}

void AutoSaves::PutThere(AHasanCharacter& Hasan, const FVector& Place, float Yaw)
{
	if (!SaveArrival() || !SaveArrival()(Hasan, Place, Yaw))
	{
		Hasan.SetActorLocationAndRotation(Place + FVector(0.0, 0.0, 3.0), FRotator(0.0, Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (AController* Player = Hasan.GetController())
	{
		Player->SetControlRotation(FRotator(-10.0, Yaw, 0.0));
	}
}

bool AutoSaves::CanSave(const UWorld* World)
{
	const AHasanCharacter* Hasan = World ? FindSavedHasan(World) : nullptr;
	if (!Hasan || SavingForbidden > 0 || Hasan->GetDownTime() >= 0.f || Hasan->GetWakingUp() > 0.f || Hasan->Balance->IsFallen())
	{
		return false;
	}
	const APolice* Police = APolice::Find(World);
	if (Police && Police->GetStars() > 0)
	{
		return false;
	}
	for (TActorIterator<AHasanCar> It(World); It; ++It)
	{
		if (It->IsDrivenBy(Hasan))
		{
			return It->GetActorUpVector().Z > 0.8 && FMath::Abs(It->GetVelocity().Z) < 150.0;
		}
	}
	return Hasan->GetCharacterMovement()->IsMovingOnGround();
}

bool AutoSaves::Save(UWorld* World, bool bAuto)
{
	if (!CanSave(World))
	{
		return false;
	}
	const AHasanCharacter* Hasan = FindSavedHasan(World);
	UAutoSaveGame* Game = Cast<UAutoSaveGame>(UGameplayStatics::CreateSaveGameObject(UAutoSaveGame::StaticClass()));
	if (!Game)
	{
		return false;
	}
	Game->Level = GetLevelName(World);
	Game->When = FDateTime::UtcNow();
	Game->HasanPlace = Hasan->GetActorLocation();
	Game->HasanYaw = static_cast<float>(Hasan->GetActorRotation().Yaw);
	Game->Health = 100.f * Hasan->Health->GetPart();
	Game->Vest = 100.f * Hasan->Health->GetVest();
	Game->Cash = Hasan->Wallet->GetCash();
	Game->Account = Hasan->Wallet->GetAccount();
	Game->Numbers.Add(TEXT("Loan"), Hasan->Wallet->GetLoan());
	Game->Numbers.Add(TEXT("Loan.Rate"), Hasan->Wallet->GetLoanRate());
	Game->Unpaid = Hasan->Wallet->GetUnpaid();
	for (int32 Slot = 0; Slot < UHasanWeaponsComponent::NumSlots; ++Slot)
	{
		Game->InTrunk.Add(Hasan->Weapons->GetPlace(Slot) == EWeaponPlace::InTrunk);
		Game->Ammo.Add(Hasan->Weapons->GetAmmoOf(Slot));
	}
	if (const AFlat* Flat = AFlat::FindAround(World, Hasan->GetActorLocation()))
	{
		// The room is only there while he is in it. He will stand in front of the door
		Game->HasanPlace = Flat->GetDoorstep() + FVector(0.0, 0.0, 94.0);
		Game->HasanYaw = static_cast<float>(Flat->GetActorRotation().Yaw);
	}
	for (TActorIterator<AHasanCar> It(World); It; ++It)
	{
		if (It->IsDrivenBy(Hasan))
		{
			// He will stand beside it
			Game->HasanPlace = It->GetActorTransform().TransformPosition(FVector(-20.0, -190.0, 40.0));
			Game->HasanYaw = static_cast<float>(It->GetActorRotation().Yaw);
		}
		if (It->IsOwnedByHasan() && !It->IsWrecked())
		{
			const AImpoundYard* Yard = AImpoundYard::Find(World, It->GetActorLocation());
			Game->bHasCar = true;
			Game->bCarImpounded = Yard && Yard->Holds(*It);
			Game->CarPlace = It->GetActorTransform();
			Game->CarColor = It->GetBodyColor();
			Game->Numbers.Add(TEXT("Car.Nitrous"), It->Nitrous->IsFitted() ? 1.0 : 0.0);
		}
	}
	for (const TPair<FString, FSavePart>& Part : SaveParts())
	{
		if (Part.Value.Write)
		{
			Part.Value.Write(*Game);
		}
	}
	const bool bSaved = UGameplayStatics::SaveGameToSlot(Game, SaveSlots[bAuto ? 1 : 0], 0);
	UE_LOG(LogAuto, Log, TEXT("%s: %s"), bAuto ? TEXT("Autosave") : TEXT("Save"), bSaved ? TEXT("done") : TEXT("did not work"));
	return bSaved;
}

bool AutoSaves::Load(UWorld* World)
{
	AHasanCharacter* Hasan = World ? FindSavedHasan(World) : nullptr;
	if (!Hasan)
	{
		return false;
	}
	const UAutoSaveGame* Game = nullptr;
	for (const TCHAR* Slot : SaveSlots)
	{
		const UAutoSaveGame* Each = UGameplayStatics::DoesSaveGameExist(Slot, 0) ? Cast<UAutoSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot, 0)) : nullptr;
		if (Each && Each->Level == GetLevelName(World) && (!Game || Each->When > Game->When))
		{
			Game = Each;
		}
	}
	if (!Game)
	{
		return false;
	}

	// ---- Out of whatever he is doing ----
	if (APolice* Police = APolice::Find(World))
	{
		Police->EndHunt();
	}
	AHasanCar* Car = nullptr;
	for (TActorIterator<AHasanCar> It(World); It; ++It)
	{
		if (It->IsDrivenBy(Hasan))
		{
			It->DropDriver();
		}
		Car = It->IsOwnedByHasan() && !It->IsWrecked() ? *It : Car;
	}
	Hasan->Balance->Stop();
	Hasan->GetCharacterMovement()->StopMovementImmediately();

	// ---- His car: asleep, so that it does not fall while the ground below it is still being made ----
	if (Car && Game->bHasCar)
	{
		Car->SetBodyColor(Game->CarColor);
		Car->Nitrous->Fit(Game->Numbers.FindRef(TEXT("Car.Nitrous")) > 0.5);
		AImpoundYard* Yard = Game->bCarImpounded ? AImpoundYard::Find(World, Game->CarPlace.GetLocation()) : nullptr;
		if (Yard)
		{
			Yard->TakeIn(Car);
		}
		else
		{
			Car->Park(FTransform(Game->CarPlace.GetRotation(), Game->CarPlace.GetLocation()));
		}
	}

	// ---- Himself ----
	PutThere(*Hasan, Game->HasanPlace, Game->HasanYaw);
	Hasan->Health->Restore(Game->Health, Game->Vest);
	Hasan->Wallet->Restore(Game->Cash, Game->Account, Game->Unpaid);
	Hasan->Wallet->RestoreLoan(FMath::RoundToInt32(Game->Numbers.FindRef(TEXT("Loan"))), FMath::RoundToInt32(Game->Numbers.FindRef(TEXT("Loan.Rate"))));
	Hasan->Weapons->Restore(Game->InTrunk, Game->Ammo);
	for (const TPair<FString, FSavePart>& Part : SaveParts())
	{
		if (Part.Value.Read)
		{
			Part.Value.Read(*Game);
		}
	}
	UE_LOG(LogAuto, Log, TEXT("Loaded what was saved at %s"), *Game->When.ToString());
	return true;
}
