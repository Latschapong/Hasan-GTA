// Grand Theft Automechatroniker

#include "Rowdy.h"
#include "CitizenBodyComponent.h"
#include "HasanCharacter.h"
#include "PersonModels.h"
#include "StreetPeople.h"

#include "Engine/World.h"

namespace
{
	/** From here on it is a normal fight: see ACitizen::Fight */
	constexpr double RowdyFightsFrom = 240.0;
	constexpr float RowdySpeed = 470.f;
}

ARowdy* ARowdy::Send(UWorld* World, const FVector& Ground, int32 Kind, int32 InGunSlot)
{
	AStreetPeople* Street = AStreetPeople::Get(World);
	if (!Street)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	const FRotator Turn(0.0, (Street->GetHasanPlace() - Ground).Rotation().Yaw, 0.0);
	ARowdy* Rowdy = World->SpawnActor<ARowdy>(ARowdy::StaticClass(), Ground + FVector(0.0, 0.0, 92.0), Turn, Params);
	if (Rowdy)
	{
		Rowdy->Setup(Street, Kind, FMath::RandRange(0, 2), ETemper::Aggressive, InGunSlot, FWalkway(), 0, 1);
		Street->Adopt(Rowdy);
	}
	return Rowdy;
}

void ARowdy::CalmDown()
{
	bAngry = false;
	if (IsUpright() && People.IsValid())
	{
		Super::FleeFrom(People->GetHasanPlace(), 12.f);
	}
}

void ARowdy::Threaten(AActor* By)
{
	if (!bAngry)
	{
		Super::Threaten(By);
	}
}

void ARowdy::Hear(EStreetNoise Noise, const FVector& Place, AActor* By)
{
	if (!bAngry)
	{
		Super::Hear(Noise, Place, By);
	}
}

void ARowdy::FeelBullet(const FVector& From, AActor* By)
{
	if (!bAngry)
	{
		Super::FeelBullet(From, By);
	}
}

void ARowdy::SeeHasan(float DeltaSeconds)
{
	if (!bAngry)
	{
		Super::SeeHasan(DeltaSeconds);
	}
}

void ARowdy::FleeFrom(const FVector& Place, float Seconds)
{
	if (bAngry)
	{
		SinceSeen = 0.f; // looks for him a bit longer
	}
	else
	{
		Super::FleeFrom(Place, Seconds);
	}
}

void ARowdy::React(AActor* By, bool bWithGun)
{
	if (!bAngry)
	{
		Super::React(By, bWithGun);
	}
}

bool ARowdy::Act(float DeltaSeconds)
{
	AHasanCharacter* Hasan = GetHasan();
	if (!bAngry || !Hasan || !People.IsValid() || Hasan->GetDownTime() >= 0.f || !IsUpright() || State == ECitizenState::Held || State == ECitizenState::GetUp)
	{
		return false;
	}
	const FVector ToHim = People->GetHasanPlace() - GetActorLocation();
	const double Far = ToHim.Size2D();
	LostTime = Far < Nearest - 60.0 || Far < 900.0 ? 0.f : LostTime + DeltaSeconds;
	Nearest = FMath::Min(Nearest, Far);

	if (GunSlot > 0 && !bArmHurt)
	{
		if (State != ECitizenState::Shoot)
		{
			Attack(Hasan);
		}
		return false;
	}
	if (State != ECitizenState::Fight)
	{
		Enemy = Hasan;
		Enter(ECitizenState::Fight);
	}
	StateTime = FMath::Min(StateTime, 30.f); // nobody gets bored
	if (People->IsHasanDriving() && Far < 1500.0 && (Stone.IsValid() || Far > 300.0) && FightWithStones(ToHim, DeltaSeconds))
	{
		bFacing = true;
		FacePlace = People->GetHasanPlace();
		return true;
	}
	if (Far > RowdyFightsFrom || People->IsHasanDriving())
	{
		bFacing = false;
		WantedWay = FindWayTo(People->GetHasanPlace());
		WantedSpeed = Far > 160.0 ? RowdySpeed * (Body->GetPerson().bOld ? 0.7f : 1.f) : 0.f;
		return true;
	}
	return false;
}
