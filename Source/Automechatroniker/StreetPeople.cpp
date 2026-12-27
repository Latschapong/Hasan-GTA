// Grand Theft Automechatroniker

#include "StreetPeople.h"
#include "Automechatroniker.h"
#include "Citizen.h"
#include "HasanBodyComponent.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanCover.h"
#include "HasanWeapons.h"
#include "Map/Herds.h"
#include "PersonModels.h"
#include "Mission.h"
#include "Police.h"
#include "Throwable.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

namespace
{
	/** People appear between these distances from Hasan and are taken away behind the last one (cm) */
	constexpr double NearSpawn = 2600.0;
	constexpr double FarSpawn = 7000.0;
	constexpr double ForgetDistance = 9500.0;
	/** The dead stay longer, as long as there is room for them */
	constexpr double ForgetDead = 14000.0;
	/** They belong to a patrol car, and the police take them away together */
	constexpr double ForgetOfficer = 30000.0;
	constexpr int32 MaxDead = 10;
	constexpr double WaysRadius = 12000.0;
	constexpr int32 MaxThings = 14;

	/** How somebody with this body usually is: scared, nosy, brave, aggressive (in percent) */
	const int32 Tempers[PersonModels::Num][4] = {
		{ 45, 30, 15, 10 },  // Office
		{ 10, 25, 45, 20 },  // Worker
		{ 35, 45, 10, 10 },  // Senior
		{ 10, 15, 35, 40 },  // Gym
		{ 40, 35, 15, 10 },  // Casual
		{ 40, 25, 15, 20 },  // Manager
		{ 30, 45, 5, 20 },   // Grandma
		{ 20, 25, 35, 20 }   // Heavy
	};
}

AStreetPeople::AStreetPeople()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

AStreetPeople* AStreetPeople::Find(const UWorld* World)
{
	for (TActorIterator<AStreetPeople> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

AStreetPeople* AStreetPeople::Get(UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	if (AStreetPeople* Already = Find(World))
	{
		return Already;
	}
	return World->SpawnActor<AStreetPeople>(AStreetPeople::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, FActorSpawnParameters());
}

void AStreetPeople::AddSource(const FWalkwaySource& Source)
{
	Sources.Add(Source);
	bWaysKnown = false;
}

// ---------------------------------------------------------------------------------------------
// Who is there
// ---------------------------------------------------------------------------------------------

void AStreetPeople::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!Hasan.IsValid())
	{
		for (TActorIterator<AHasanCharacter> It(GetWorld()); It; ++It)
		{
			Hasan = *It;
			break;
		}
		if (!Hasan.IsValid())
		{
			return;
		}
	}
	SpeechPause -= DeltaSeconds;
	ScreamPause -= DeltaSeconds;

	// ---- Where he is, and which cars are dangerous ----
	HasanPlace = Hasan->GetActorLocation() - FVector(0.0, 0.0, 38.0 * Hasan->Body->GetSneak() + Hasan->Cover->GetDucked());
	bHasanDriving = false;
	FastCars.Reset();
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		if (It->IsDrivenBy(Hasan.Get()))
		{
			HasanPlace = It->GetActorLocation() + FVector(0.0, 0.0, 30.0);
			bHasanDriving = true;
		}
		if (It->GetVelocity().Size() > 200.0)
		{
			FastCars.Add(*It);
		}
	}

	// ---- Whom he aims at ----
	const UHasanWeaponsComponent* Weapons = Hasan->Weapons;
	if (!bHasanDriving && Weapons->HasFirearm() && (Weapons->IsAiming() || Weapons->GetRaised() > 0.6f))
	{
		const FVector Eye = Hasan->GetActorLocation() + FVector(0.0, 0.0, 60.0);
		const FVector Look = Hasan->GetControlRotation().Vector();
		if (ACitizen* Target = FindInFront(Eye, Look, 3200.0, 0.985, true))
		{
			Target->Threaten(Hasan.Get());
		}
	}

	if (!bWaysKnown || (HasanPlace - WaysPlace).Size2D() > 2500.0)
	{
		RefreshWays();
	}
	SpawnPause -= DeltaSeconds;
	if (SpawnPause <= 0.f)
	{
		SpawnPause = 0.22f;
		ForgetFarOnes();
		SpawnSomebody();
	}
	ThingPause -= DeltaSeconds;
	if (ThingPause <= 0.f)
	{
		ThingPause = 0.35f;
		SpawnThing();
	}
}

void AStreetPeople::RefreshWays()
{
	WaysPlace = HasanPlace;
	bWaysKnown = true;
	Ways.Reset();
	for (const FWalkwaySource& Source : Sources)
	{
		Source(HasanPlace, WaysRadius, Ways);
	}
	Ways.RemoveAll([](const FWalkway& Way) { return Way.Points.Num() < 2; });
}

void AStreetPeople::ForgetFarOnes()
{
	Citizens.RemoveAll([](const TObjectPtr<ACitizen>& Somebody) { return !IsValid(Somebody.Get()); });
	int32 Dead = 0;
	for (int32 Index = Citizens.Num() - 1; Index >= 0; --Index)
	{
		ACitizen* Somebody = Citizens[Index];
		if (Somebody->IsFriend())
		{
			continue; // the mission takes them away
		}
		const double Far = (Somebody->GetMiddle() - HasanPlace).Size();
		const bool bDead = Somebody->IsDead();
		Dead += bDead ? 1 : 0;
		const bool bTooMany = bDead && Dead > MaxDead && !IsInView(Somebody->GetMiddle());
		const bool bFellOut = Somebody->GetActorLocation().Z < HasanPlace.Z - 20000.0;
		if (Far > (bDead ? ForgetDead : (Somebody->IsOfficer() ? ForgetOfficer : ForgetDistance)) || bTooMany || bFellOut)
		{
			Somebody->Destroy();
			Citizens.RemoveAt(Index);
		}
	}
	// Nobody has seen anything after a while
	if (Dead == 0 && Citizens.Num() == 0)
	{
		bFirstCrowd = true;
	}
}

bool AStreetPeople::IsInView(const FVector& Place) const
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player || !Player->PlayerCameraManager)
	{
		return false;
	}
	const FVector Eye = Player->PlayerCameraManager->GetCameraLocation();
	const FVector Way = Place - Eye;
	if (FVector::DotProduct(Way.GetSafeNormal(), Player->PlayerCameraManager->GetCameraRotation().Vector()) < 0.62)
	{
		return false;
	}
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(PeopleView), /*bTraceComplex*/ false);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByObjectType(Hit, Eye, Place, FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams);
}

void AStreetPeople::SpawnSomebody()
{
	int32 Alive = 0;
	for (const TObjectPtr<ACitizen>& Somebody : Citizens)
	{
		Alive += Somebody->IsDead() || Somebody->IsOfficer() || Somebody->IsFriend() ? 0 : 1;
	}
	if (Ways.Num() == 0 || Alive >= MaxPeople)
	{
		bFirstCrowd = bFirstCrowd && Alive < MaxPeople;
		return;
	}
	for (int32 Try = 0; Try < 12; ++Try)
	{
		const FWalkway& Way = Ways[FMath::RandRange(0, Ways.Num() - 1)];
		const int32 Num = Way.Points.Num();
		const int32 First = FMath::RandRange(0, Way.bRing ? Num - 1 : Num - 2);
		const int32 Second = (First + 1) % Num;
		const FVector Place = FMath::Lerp(Way.Points[First], Way.Points[Second], FMath::FRand());
		const double Far = (Place - HasanPlace).Size2D();
		// When the game starts the street is not empty
		const double Nearest = bFirstCrowd ? 900.0 : NearSpawn;
		if (Far < Nearest || Far > FarSpawn || FMath::Abs(Place.Z - HasanPlace.Z) > 3000.0 || (!bFirstCrowd && Far < 6200.0 && IsInView(Place + FVector(0.0, 0.0, 100.0))))
		{
			continue;
		}
		bool bTaken = false;
		for (const TObjectPtr<ACitizen>& Somebody : Citizens)
		{
			bTaken = bTaken || (Somebody->GetActorLocation() - Place).Size2D() < 350.0;
		}
		if (bTaken)
		{
			continue;
		}

		FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(PeopleFloor), /*bTraceComplex*/ false);
		FHitResult Floor;
		if (!GetWorld()->LineTraceSingleByObjectType(Floor, Place + FVector(0.0, 0.0, 180.0), Place - FVector(0.0, 0.0, 300.0), FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams))
		{
			continue; // the ground there is not loaded yet
		}

		int32 Kind = FMath::RandRange(0, PersonModels::Num - 1);
		if (Kind == LastKind)
		{
			Kind = (Kind + 3) % PersonModels::Num;
		}
		LastKind = Kind;
		if (Way.bWild)
		{
			// Every third one is after chamois. Nobody goes up there in a suit
			Kind = FMath::FRand() < 0.35f ? PersonModels::Hunter : Kind == PersonModels::Office || Kind == PersonModels::Manager ? PersonModels::Senior : Kind;
			LastKind = Kind;
		}
		const bool bHunter = Kind == PersonModels::Hunter;
		int32 Dice = FMath::RandRange(0, 99);
		int32 Temper = bHunter ? static_cast<int32>(ETemper::Brave) : 0;
		while (!bHunter && Temper < 3 && Dice >= Tempers[Kind][Temper])
		{
			Dice -= Tempers[Kind][Temper];
			++Temper;
		}
		// The army rifle at home in the cupboard, or a pistol for the dog walk
		int32 GunSlot = 0;
		if (bHunter)
		{
			GunSlot = 3; // the shotgun, slung on his back
		}
		else if (FMath::FRand() < 0.07f && Temper != 0)
		{
			GunSlot = Kind == PersonModels::Worker || Kind == PersonModels::Heavy || FMath::FRand() < 0.3f ? 4 : 1;
		}
		const int32 Step = FMath::RandBool() ? 1 : -1;
		const FVector Ahead = (Way.Points[Second] - Way.Points[First]) * Step;

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		ACitizen* Somebody = GetWorld()->SpawnActor<ACitizen>(ACitizen::StaticClass(), Floor.ImpactPoint + FVector(0.0, 0.0, 92.0), FRotator(0.0, Ahead.Rotation().Yaw, 0.0), Params);
		if (Somebody)
		{
			Somebody->Setup(this, Kind, FMath::RandRange(0, 2), static_cast<ETemper>(Temper), GunSlot, Way, Step > 0 ? Second : First, Step);
			Citizens.Add(Somebody);
		}
		return;
	}
}

void AStreetPeople::SpawnThing()
{
	Things.RemoveAll([this](const TWeakObjectPtr<AThrowable>& Thing)
	{
		if (Thing.IsValid() && Thing->IsLying() && (Thing->GetActorLocation() - HasanPlace).Size() > ForgetDistance)
		{
			Thing->Destroy();
			return true;
		}
		return !Thing.IsValid();
	});
	if (Things.Num() >= MaxThings || Ways.Num() == 0 || MaxPeople == 0)
	{
		return;
	}
	const FWalkway& Way = Ways[FMath::RandRange(0, Ways.Num() - 1)];
	const int32 First = FMath::RandRange(0, Way.Points.Num() - 2);
	const FVector Along = (Way.Points[First + 1] - Way.Points[First]).GetSafeNormal2D();
	const FVector Place = FMath::Lerp(Way.Points[First], Way.Points[First + 1], FMath::FRand()) + FVector(-Along.Y, Along.X, 0.0) * ((FMath::RandBool() ? 1.0 : -1.0) * (Way.HalfWidth + 15.0));
	const double Far = (Place - HasanPlace).Size2D();
	if (Far > FarSpawn || Far < 700.0 || (Far < 4000.0 && !bFirstCrowd && IsInView(Place)))
	{
		return;
	}
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(ThingFloor), /*bTraceComplex*/ false);
	FHitResult Floor;
	if (GetWorld()->LineTraceSingleByObjectType(Floor, Place + FVector(0.0, 0.0, 120.0), Place - FVector(0.0, 0.0, 300.0), FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams) && Floor.ImpactNormal.Z > 0.97)
	{
		const float Dice = FMath::FRand();
		const EThrowable Kind = Dice < 0.5f ? EThrowable::Bottle : Dice < 0.75f ? EThrowable::Brick : EThrowable::Cone;
		if (AThrowable* Thing = AThrowable::Place(GetWorld(), Kind, Floor.ImpactPoint, FMath::FRandRange(0.f, 360.f)))
		{
			Things.Add(Thing);
		}
	}
}

ACitizen* AStreetPeople::Make(const FVector& Place, float Yaw, int32 Kind, int32 Look, int32 Temper, int32 GunSlot)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACitizen* Somebody = GetWorld()->SpawnActor<ACitizen>(ACitizen::StaticClass(), Place + FVector(0.0, 0.0, 92.0), FRotator(0.f, Yaw, 0.f), Params);
	if (Somebody)
	{
		Somebody->Setup(this, Kind, Look, static_cast<ETemper>(Temper), GunSlot, FWalkway(), 0, 1);
		Citizens.Add(Somebody);
	}
	return Somebody;
}

// ---------------------------------------------------------------------------------------------
// Ways
// ---------------------------------------------------------------------------------------------

bool AStreetPeople::FindNextWay(const FVector& Place, const FWalkway& Old, FWalkway& OutWay, int32& OutPoint, int32& OutStep) const
{
	// One of the ways that start or end here, but not the one they come from
	int32 Found = 0;
	for (const FWalkway& Way : Ways)
	{
		const int32 Last = Way.Points.Num() - 1;
		if (Way.Points[0].Equals(Old.Points[0], 1.0) && Way.Points[Last].Equals(Old.Points.Last(), 1.0))
		{
			continue;
		}
		for (const int32 End : { 0, Last })
		{
			if ((Way.Points[End] - Place).Size() < 1100.0 && FMath::RandRange(0, Found++) == 0)
			{
				OutWay = Way;
				OutPoint = End;
				OutStep = End == 0 ? 1 : -1;
			}
		}
	}
	return Found > 0;
}

bool AStreetPeople::FindNearestWay(const FVector& Place, FWalkway& OutWay, int32& OutPoint) const
{
	double Nearest = 8000.0;
	const FWalkway* Best = nullptr;
	for (const FWalkway& Way : Ways)
	{
		for (int32 Index = 0; Index < Way.Points.Num(); ++Index)
		{
			const double Far = (Way.Points[Index] - Place).Size();
			if (Far < Nearest)
			{
				Nearest = Far;
				Best = &Way;
				OutPoint = Index;
			}
		}
	}
	if (Best)
	{
		OutWay = *Best;
	}
	return Best != nullptr;
}

bool AStreetPeople::FindSpot(double Near, double Far, FVector& OutGround, float& OutYaw) const
{
	for (int32 Try = 0; Try < 16 && Ways.Num() > 0 && MaxPeople > 0; ++Try)
	{
		const FWalkway& Way = Ways[FMath::RandRange(0, Ways.Num() - 1)];
		const int32 First = FMath::RandRange(0, Way.Points.Num() - 2);
		const FVector Along = Way.Points[First + 1] - Way.Points[First];
		const FVector Place = Way.Points[First] + Along * FMath::FRand();
		const double Distance = (Place - HasanPlace).Size2D();
		if (Distance < Near || Distance > Far || FMath::Abs(Place.Z - HasanPlace.Z) > 1500.0 || IsInView(Place + FVector(0.0, 0.0, 100.0)))
		{
			continue;
		}
		const FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(PeopleSpot), /*bTraceComplex*/ false);
		FHitResult Floor;
		if (GetWorld()->LineTraceSingleByObjectType(Floor, Place + FVector(0.0, 0.0, 180.0), Place - FVector(0.0, 0.0, 300.0), FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams))
		{
			OutGround = Floor.ImpactPoint;
			OutYaw = static_cast<float>(Along.Rotation().Yaw);
			return true;
		}
	}
	return false;
}

ACitizen* AStreetPeople::FindInFront(const FVector& Place, const FVector& Way, double Distance, double Cosine, bool bUprightOnly) const
{
	ACitizen* Best = nullptr;
	double BestScore = -1.0;
	for (const TObjectPtr<ACitizen>& Somebody : Citizens)
	{
		if (!IsValid(Somebody.Get()) || Somebody->IsDead() || (bUprightOnly && !Somebody->IsUpright()))
		{
			continue;
		}
		const FVector To = Somebody->GetMiddle() - Place;
		const double Far = To.Size();
		if (Far < 1.0 || Far > Distance)
		{
			continue;
		}
		const double Straight = FVector::DotProduct(To / Far, Way);
		const double Score = Straight * (1.4 - Far / Distance);
		if (Straight > Cosine && Score > BestScore)
		{
			BestScore = Score;
			Best = Somebody;
		}
	}
	return Best;
}

bool AStreetPeople::MayAttack(const ACitizen* Who) const
{
	// The nearest three
	int32 Nearer = 0;
	const double Mine = (Who->GetActorLocation() - HasanPlace).Size2D();
	for (const TObjectPtr<ACitizen>& Somebody : Citizens)
	{
		if (IsValid(Somebody.Get()) && Somebody.Get() != Who && Somebody->GetState() == ECitizenState::Fight && (Somebody->GetActorLocation() - HasanPlace).Size2D() < Mine)
		{
			++Nearer;
		}
	}
	return Nearer < 3;
}

// ---------------------------------------------------------------------------------------------
// Noise
// ---------------------------------------------------------------------------------------------

void AStreetPeople::Report(UWorld* World, EStreetNoise Noise, const FVector& Place, AActor* By, float Reach)
{
	AStreetPeople* People = World ? Find(World) : nullptr;
	if (!People)
	{
		return;
	}
	if (Noise == EStreetNoise::Scream || Noise == EStreetNoise::Fight)
	{
		if (People->ScreamPause > 0.f)
		{
			return;
		}
		People->ScreamPause = 0.8f;
	}
	if (Noise == EStreetNoise::Horn)
	{
		// Only who is in the way feels meant
		const FVector Ahead = By ? By->GetActorForwardVector().GetSafeNormal2D() : FVector::ForwardVector;
		for (const TObjectPtr<ACitizen>& Somebody : People->Citizens)
		{
			if (!IsValid(Somebody.Get()) || Somebody->IsDead())
			{
				continue;
			}
			const FVector Way = Somebody->GetActorLocation() - Place;
			const double Far = FVector::DotProduct(Way, Ahead);
			if (Far > 0.0 && Far < 1400.0 && (Way - Ahead * Far).Size2D() < 190.0)
			{
				Somebody->HearHorn(Place, Ahead);
			}
		}
		return;
	}
	if (Reach >= 1.f && Noise == EStreetNoise::Shot)
	{
		AHerds::Startle(World, Place);
	}
	if (Reach >= 1.f && (Noise == EStreetNoise::Shot || Noise == EStreetNoise::Explosion))
	{
		if (AMissions* Missions = AMissions::Find(World))
		{
			Missions->HearBang(Place);
		}
	}
	const double Loud = Reach * (Noise == EStreetNoise::Explosion ? 7000.0 : Noise == EStreetNoise::Shot ? 4200.0 : Noise == EStreetNoise::Scream ? 2200.0 : 1300.0);
	bool bHeard = Reach >= 1.f;
	for (const TObjectPtr<ACitizen>& Somebody : People->Citizens)
	{
		if (IsValid(Somebody.Get()) && Somebody.Get() != By && !Somebody->IsDead() && (Somebody->GetActorLocation() - Place).Size() < Loud)
		{
			bHeard = true;
			Somebody->Hear(Noise, Place, By);
		}
	}
	if (bHeard && By && By == People->Hasan.Get())
	{
		People->ReportCrime(Noise == EStreetNoise::Fight || Noise == EStreetNoise::Scream ? ECrime::Fight : Noise == EStreetNoise::Shot ? ECrime::Shot : ECrime::Blast, Place, nullptr);
	}
}

void AStreetPeople::ReportAlarm(UWorld* World, const FVector& Place)
{
	AStreetPeople* People = World ? Find(World) : nullptr;
	if (!People || !People->MaySpeak())
	{
		return;
	}
	ACitizen* Nearest = nullptr;
	double Far = 2600.0;
	for (const TObjectPtr<ACitizen>& Somebody : People->Citizens)
	{
		if (IsValid(Somebody.Get()) && Somebody->IsCalm() && (Somebody->GetActorLocation() - Place).Size() < Far)
		{
			Far = (Somebody->GetActorLocation() - Place).Size();
			Nearest = Somebody.Get();
		}
	}
	if (Nearest)
	{
		Nearest->Complain();
	}
}

void AStreetPeople::ReportBullet(UWorld* World, const FVector& From, const FVector& To, AActor* By)
{
	AStreetPeople* People = World ? Find(World) : nullptr;
	if (!People)
	{
		return;
	}
	const double Length = (To - From).Size();
	const FVector Way = (To - From) / FMath::Max(1.0, Length);
	for (const TObjectPtr<ACitizen>& Somebody : People->Citizens)
	{
		if (!IsValid(Somebody.Get()) || Somebody.Get() == By || Somebody->IsDead())
		{
			continue;
		}
		const FVector Ear = Somebody->GetActorLocation() + FVector(0.0, 0.0, 60.0) - From;
		const double Along = FMath::Clamp(FVector::DotProduct(Ear, Way), 0.0, Length);
		if ((Ear - Way * Along).Size() < 170.0)
		{
			Somebody->FeelBullet(From, By);
		}
	}
}

void AStreetPeople::ReportBlast(UWorld* World, const FVector& Location, float Power, double Radius, bool bByArmy)
{
	AStreetPeople* People = World ? Find(World) : nullptr;
	if (!People)
	{
		return;
	}
	for (const TObjectPtr<ACitizen>& Somebody : People->Citizens)
	{
		if (IsValid(Somebody.Get()))
		{
			Somebody->TakeBlast(Location, Power, Radius);
		}
	}
	AHerds::ReportBlast(World, Location, Power, Radius);
	Report(World, EStreetNoise::Explosion, Location, bByArmy ? nullptr : People->Hasan.Get());
}

void AStreetPeople::ReportCrime(ECrime Kind, const FVector& Place, const ACitizen* Victim)
{
	if (APolice* Police = APolice::Get(GetWorld()))
	{
		Police->NoteCrime(Kind, Place, Victim);
	}
}
