// Grand Theft Automechatroniker

#include "Pickpocket.h"
#include "GunSounds.h"
#include "HasanCharacter.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "PersonActing.h"
#include "PersonModels.h"

#include "Engine/World.h"

namespace
{
	constexpr double ThiefReach = 88.0;
	/** Faster than Hasan with a full stomach, slower than Hasan at full speed (cm/s) */
	constexpr float ThiefFast = 545.f;
	constexpr float ThiefTired = 440.f;
	/** From here on nobody will ever find them again (cm) */
	constexpr double ThiefGone = 7500.0;
	constexpr float ThiefPatience = 45.f;

	const TCHAR* const ThiefCaughtLines[] = {
		TEXT("Ich ha nume welle wüsse, wie spaat s isch!"), TEXT("Was lueged Sie so? Ich ha au es Rächt uf Trottoir!"), TEXT("Äh... schöne Hoodie.") };
	const TCHAR* const ThiefRunLines[] = {
		TEXT("Merci villmal!"), TEXT("Isch nume uusglehnt!"), TEXT("Das isch Umverteilig!"), TEXT("Chasch s vo de Stüüre abzieh!") };
	const TCHAR* const RobbedLines[] = {
		TEXT("Mis Portemonnaie! Haltet de Dieb!"), TEXT("Min Bankuuszug! Und s Gäld!"), TEXT("Hee! Das isch mini Miete!") };
}

APickpocket* APickpocket::Send(UWorld* World, const FVector& Ground, AActor* NewVictim)
{
	AStreetPeople* Street = AStreetPeople::Get(World);
	if (!Street || !NewVictim)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	APickpocket* Thief = World->SpawnActor<APickpocket>(APickpocket::StaticClass(), Ground + FVector(0.0, 0.0, 92.0), (NewVictim->GetActorLocation() - Ground).Rotation(), Params);
	if (Thief)
	{
		Thief->SetActorRotation(FRotator(0.0, Thief->GetActorRotation().Yaw, 0.0));
		Thief->Setup(Street, PersonModels::Casual, FMath::RandRange(0, 2), ETemper::Nosy, 0, FWalkway(), 0, 1);
		Thief->Victim = NewVictim;
		Street->Adopt(Thief);
	}
	return Thief;
}

void APickpocket::SeeHasan(float DeltaSeconds)
{
	if (Step == EStep::Innocent)
	{
		Super::SeeHasan(DeltaSeconds);
	}
}

void APickpocket::React(AActor* By, bool bWithGun)
{
	DropPurse(); // see ACitizen: whoever is hit lets go of it
	Step = EStep::Innocent;
	Super::React(By, bWithGun);
}

bool APickpocket::Act(float DeltaSeconds)
{
	if (Step == EStep::Innocent || !People.IsValid())
	{
		return false;
	}
	if (!IsUpright() || State == ECitizenState::Held || State == ECitizenState::HandsUp || State == ECitizenState::Cower || State == ECitizenState::GetUp)
	{
		Step = EStep::Innocent;
		return false;
	}
	StepTime += DeltaSeconds;
	if (Step == EStep::Sneaks)
	{
		Sneak(DeltaSeconds);
	}
	else
	{
		Run(DeltaSeconds);
	}
	return Step != EStep::Innocent;
}

void APickpocket::Sneak(float DeltaSeconds)
{
	const AActor* Prey = Victim.Get();
	const AHasanCharacter* Hasan = Cast<AHasanCharacter>(Prey);
	const ACitizen* Other = Cast<ACitizen>(Prey);
	const bool bUseless = !Prey || StepTime > ThiefPatience || State > ECitizenState::Stare || (Hasan && (People->IsHasanDriving() || Hasan->IsFrozen() || Hasan->GetDownTime() >= 0.f || Hasan->Weapons->HasFirearm() || Hasan->Wallet->GetCash() <= 0)) || (Other && !Other->IsCalm());
	if (bUseless)
	{
		Step = EStep::Innocent;
		return;
	}
	const FVector ToPrey = Prey->GetActorLocation() - GetActorLocation();
	const double Far = ToPrey.Size2D();
	const double Behind = -FVector::DotProduct(ToPrey.GetSafeNormal2D(), Prey->GetActorForwardVector());
	if (Hasan)
	{
		// He looks right at them
		Watched = Far < 650.0 && Behind > 0.55 ? Watched + DeltaSeconds : FMath::Max(0.f, Watched - DeltaSeconds);
		if (Watched > 0.7f)
		{
			Say(ThiefCaughtLines[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(ThiefCaughtLines)) - 1)]);
			Step = EStep::Innocent;
			WaitHere(3.f);
			return;
		}
	}
	const double PreySpeed = Prey->GetVelocity().Size2D();
	if (Far > ThiefReach)
	{
		WantedWay = ToPrey.GetSafeNormal2D();
		WantedSpeed = static_cast<float>(FMath::Clamp(PreySpeed + 60.0, Far > 500.0 ? 260.0 : 150.0, 330.0)); // nobody runs after somebody without being seen
		// Half behind his back already: the hand goes out
		Body->Acting.SetAct(Far < 230.0 ? EPersonAct::Fiddle : EPersonAct::None);
		return;
	}
	Steal();
}

void APickpocket::Steal()
{
	const AHasanCharacter* Hasan = Cast<AHasanCharacter>(Victim.Get());
	ACitizen* Other = Cast<ACitizen>(Victim.Get());
	Danger = Victim->GetActorLocation();
	if (Hasan)
	{
		const int32 Cash = Hasan->Wallet->GetCash();
		const int32 Taken = FMath::Clamp(FMath::RoundToInt32(static_cast<float>(Cash) * FMath::FRandRange(0.35f, 0.65f)), 1, 600);
		SetPurse(Taken, nullptr);
		Hasan->Wallet->AddCash(-Taken);
		Hasan->Weapons->Say(*FString::Printf(TEXT("Pickpocket! %s are gone. After that thief!"), *UHasanWalletComponent::ToText(Taken)));
	}
	else if (Other)
	{
		SetPurse(FMath::Max(40, Other->TakePurse()), Other);
		Other->WaitHere(25.f);
		Other->LookBehind(GetActorLocation());
		Other->Say(RobbedLines[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(RobbedLines)) - 1)], 4.f);
	}
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Swing, GetActorLocation(), 0.8f);
	Enter(ECitizenState::Flee);
	Say(ThiefRunLines[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(ThiefRunLines)) - 1)]);
	Step = EStep::Runs;
	StepTime = 0.f;
}

void APickpocket::Run(float DeltaSeconds)
{
	if (Purse <= 0)
	{
		Step = EStep::Innocent;
		return;
	}
	const FVector Him = People->GetHasanPlace();
	const FVector Away = GetActorLocation() - Him;
	const double Far = Away.Size2D();
	if (State != ECitizenState::Flee)
	{
		Enter(ECitizenState::Flee);
	}
	DangerTime = StateTime + 5.f;
	Danger = Him;
	const AHasanCharacter* Hasan = GetHasan();
	if (Far > ThiefGone || (StepTime > 20.f && Far > 3500.0 && !People->IsInView(GetActorLocation())))
	{
		if (Hasan)
		{
			Hasan->Weapons->Say(TEXT("The thief is gone. And so is the money."));
		}
		Destroy();
		return;
	}
	// Runs into them at full speed: both know that from football, but only one of them has the weight for it
	if (Hasan && !People->IsHasanDriving() && Far < 88.0 && Hasan->GetVelocity().Size2D() > 380.0)
	{
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::PunchHeavy, GetActorLocation(), 0.8f);
		Knock(Hasan->GetVelocity() * 0.9 + FVector(0.0, 0.0, 140.0));
		return;
	}
	WantedWay = Away.GetSafeNormal2D();
	// Not straight, but round corners: along the way they have in front of them, as long as that goes away from him
	if (Path.Points.Num() < 2 || FVector::DotProduct((Path.Points[WayPoint] - GetActorLocation()).GetSafeNormal2D(), WantedWay) < -0.25)
	{
		int32 Nearest = 0;
		if (People->FindNearestWay(GetActorLocation() + WantedWay * 900.0, Path, Nearest))
		{
			WayPoint = Nearest;
			WayStep = Path.Points.Num() > 1 && FVector::DotProduct(Path.Points[(Nearest + 1) % Path.Points.Num()] - Path.Points[Nearest], WantedWay) > 0.0 ? 1 : -1;
		}
	}
	if (Path.Points.Num() > 1)
	{
		const FVector ToPoint = Path.Points[WayPoint] - GetActorLocation();
		if (ToPoint.Size2D() < 160.0)
		{
			NextPoint();
		}
		if (FVector::DotProduct(ToPoint.GetSafeNormal2D(), WantedWay) > -0.25)
		{
			WantedWay = ToPoint.GetSafeNormal2D();
		}
	}
	WantedSpeed = FMath::Lerp(ThiefFast, ThiefTired, FMath::Clamp((StepTime - 5.f) / 8.f, 0.f, 1.f));
	// Is he still there?
	if (FMath::Fmod(StepTime, 3.2f) > 2.5f)
	{
		Body->LookAt(Him);
	}
	else
	{
		Body->StopLooking();
	}
}
