// Grand Theft Automechatroniker

#include "Officer.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanWeapons.h"
#include "PersonActing.h"
#include "PersonModels.h"
#include "Police.h"
#include "PoliceCar.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	/** Out of the seat and onto the road (seconds) */
	constexpr float StepOutTime = 0.75f;
	/** Closer than this they get hold of him (cm) */
	constexpr double ArrestReach = 175.0;
	constexpr double OfficerEyes = 6000.0;

	const TCHAR* const StopLines[] = {
		TEXT("Halt! Polizei!"), TEXT("Stahbliibe, Büebli!"), TEXT("Händ ufe! Ja, beidi!"), TEXT("Uswiis und Lehrvertrag, sofort!") };
	const TCHAR* const ChaseLines[] = {
		TEXT("Er rännt! Wieso rännt er?!"), TEXT("Ich ha erscht Znüni gha..."), TEXT("Zentrale, Verfolgig z Fuess. Leider."), TEXT("Das git Überstunde!") };
	const TCHAR* const ShootLines[] = {
		TEXT("Schusswaffe! Deckig!"), TEXT("Das git en Huufe Papierkram!"), TEXT("Letschti Warnig! Isch scho verbii!"), TEXT("Füür frei, aber ordentlich!") };
	const TCHAR* const SoldierStopLines[] = {
		TEXT("Halt! Schwiizer Armee!"), TEXT("Kompanie, vorwärts! Nach de Pause!"), TEXT("Ich ha nur no drü Täg WK, machs nöd komplizierter!"), TEXT("Kän Schritt wiiter! Das isch jetzt Sperrgebiet!") };
	const TCHAR* const SoldierShootLines[] = {
		TEXT("Das isch kei Üebig!"), TEXT("Füür frei! Ändlich!"), TEXT("Wer het d Munition underschribe?!"), TEXT("Deckig! Hinder d Feldchuchi!") };
	const TCHAR* const LostLines[] = {
		TEXT("Wo isch er hi?"), TEXT("Lueg i de Kompoststell!"), TEXT("De isch wie vom Erdbode verschluckt."), TEXT("Ich glaub, er isch da dure.") };
	const TCHAR* const ArrestLines[] = {
		TEXT("Schön still hebe..."), TEXT("So, Fiirabig für dich."), TEXT("Du häsch s Rächt z schwiige. Bitte nutz es.") };

	template <int32 Num>
	const TCHAR* AnyLine(const TCHAR* const (&Lines)[Num])
	{
		return Lines[FMath::RandRange(0, Num - 1)];
	}
}

AOfficer* AOfficer::Make(AHasanCar* ForCar, const FVector& Place, int32 Seat, EPoliceUnit Unit)
{
	UWorld* World = ForCar ? ForCar->GetWorld() : nullptr;
	AStreetPeople* Street = AStreetPeople::Get(World);
	if (!Street)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AOfficer* Officer = World->SpawnActor<AOfficer>(AOfficer::StaticClass(), ForCar->GetActorTransform().TransformPosition(Place), FRotator(0.0, ForCar->GetActorRotation().Yaw, 0.0), Params);
	if (!Officer)
	{
		return nullptr;
	}
	// The same bodies as UPoliceCarComponent::SetCrew
	const bool bHeavy = Unit != EPoliceUnit::Patrol;
	const int32 Kind = Unit == EPoliceUnit::Special ? PersonModels::Special : Unit == EPoliceUnit::Army ? PersonModels::Soldier : (ForCar->GetUniqueID() + Seat) % 2 == 0 ? PersonModels::Police : PersonModels::Policewoman;
	const int32 Look = (ForCar->GetUniqueID() / 2 + Seat) % PersonModels::Get(Kind).NumLooks;
	Officer->Setup(Street, Kind, Look, ETemper::Brave, bHeavy ? 4 : 1, FWalkway(), 0, 1);
	Officer->Toughness = bHeavy ? 2.2f : 1.2f;
	Officer->bSoldier = Unit == EPoliceUnit::Army;
	Officer->Car = ForCar;
	Officer->DoorSide = Seat % 2 == 0 ? -1.f : 1.f;
	Officer->DoorBack = Seat > 1 ? 85.f : 0.f;
	Officer->ShoutPause = FMath::FRandRange(0.3f, 1.4f);
	Street->Adopt(Officer);
	return Officer;
}

AOfficer* AOfficer::StepOut(AHasanCar* FromCar, int32 Seat, EPoliceUnit Unit)
{
	const float Side = Seat % 2 == 0 ? -1.f : 1.f;
	AOfficer* Officer = Make(FromCar, FromCar ? FromCar->GetSeatPlace(Side) : FVector::ZeroVector, Seat, Unit);
	if (Officer)
	{
		Officer->OutTime = 0.f;
		Officer->SitIn(FromCar, FromCar->GetSeatPlace(Side) - FVector(Officer->DoorBack, 0.0, 0.0));
		FromCar->ThrowDoorOpen(Side < 0.f ? 0 : 1);
	}
	return Officer;
}

AOfficer* AOfficer::Post(AHasanCar* AtCar, const FVector& Place, EPoliceUnit Unit)
{
	AOfficer* Officer = Make(AtCar, Place, Place.Y < 0.0 ? 0 : 1, Unit);
	if (Officer)
	{
		Officer->bPosted = true;
	}
	return Officer;
}

void AOfficer::ClimbOut(float DeltaSeconds)
{
	AHasanCar* From = Car.Get();
	OutTime += DeltaSeconds;
	if (!From || !bInSeat)
	{
		OutTime = -1.f;
		return;
	}
	const float Part = FMath::Clamp(OutTime / StepOutTime, 0.f, 1.f);
	const FVector Seat = From->GetSeatPlace(DoorSide) - FVector(DoorBack, 0.0, 0.0);
	const FVector Outside(-66.0 - DoorBack, 158.0 * DoorSide, HasanCarShape::GroundHeight + 91.0);
	const float Aside = FMath::SmoothStep(0.f, 1.f, Part);
	const float Rise = FMath::SmoothStep(0.25f, 0.85f, Part); // first out under the roof, then up
	SetActorRelativeLocation(FVector(FMath::Lerp(Seat.X, Outside.X, static_cast<double>(Aside)), FMath::Lerp(Seat.Y, Outside.Y, static_cast<double>(Aside)), FMath::Lerp(Seat.Z, Outside.Z, static_cast<double>(Rise))));
	SetActorRelativeRotation(FRotator(0.f, 70.f * DoorSide * Aside, 0.f));
	if (Part > 0.22f && Body->Acting.GetAct() == EPersonAct::Sit)
	{
		Body->Acting.SetAct(EPersonAct::None);
	}
	if (Part >= 1.f)
	{
		OutTime = -1.f;
		bInSeat = false;
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		SetActorRotation(FRotator(0.0, GetActorRotation().Yaw, 0.0));
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		Enter(ECitizenState::Stroll);
	}
}

void AOfficer::Shout(const TCHAR* Text, float Seconds)
{
	if (ShoutPause <= 0.f && People.IsValid() && People->MaySpeak())
	{
		ShoutPause = FMath::FRandRange(4.f, 9.f);
		Say(Text, Seconds);
	}
}

bool AOfficer::SendBack()
{
	const AHasanCar* To = Car.Get();
	if (!IsFit() || !To || To->IsWrecked() || To->HasDriver() || (To->GetActorLocation() - GetActorLocation()).Size() > 6000.0)
	{
		return false;
	}
	if (!bGoesBack)
	{
		bGoesBack = true;
		BackTime = 0.f;
	}
	return true;
}

void AOfficer::WalkBack()
{
	AHasanCar* To = Car.Get();
	BackTime += GetWorld()->GetDeltaSeconds();
	if (!To || To->IsWrecked() || To->HasDriver() || BackTime > 25.f)
	{
		bGoesBack = false;
		if (BackTime > 25.f)
		{
			Car = nullptr; // cannot get there
		}
		return;
	}
	// First beside the car, then along it to the door
	const FTransform& Place = To->GetActorTransform();
	const FVector Local = Place.InverseTransformPosition(GetActorLocation());
	const FVector Door(-66.0 - DoorBack, 150.0 * DoorSide, 0.0);
	FVector Next = Door;
	if (Local.Y * DoorSide < 100.0)
	{
		Next = FVector(Local.X > 0.0 ? 290.0 : -290.0, FMath::Abs(Local.X) > 230.0 ? 160.0 * DoorSide : Local.Y, 0.0);
	}
	const FVector Way = Place.TransformPosition(Next) - GetActorLocation();
	if (Next == Door && Way.Size2D() < 60.0)
	{
		To->ThrowDoorOpen(DoorSide < 0.f ? 0 : 1);
		bIsBack = true;
		return;
	}
	WantedWay = Way.GetSafeNormal2D();
	WantedSpeed = FMath::Min(480.f, 150.f + static_cast<float>(Way.Size2D()));
}

void AOfficer::Threaten(AActor* By)
{
	if (APolice* Police = APolice::Find(GetWorld()))
	{
		Police->NoteCrime(ECrime::Gun, GetActorLocation(), this);
	}
}

void AOfficer::FleeFrom(const FVector& Place, float Seconds)
{
	// Not the police. Whatever it was, the duty decides what comes next
	if (IsUpright() && GetState() != ECitizenState::Held)
	{
		Enter(ECitizenState::Stroll);
	}
}

void AOfficer::React(AActor* By, bool bWithGun)
{
	AHasanCharacter* Hasan = GetHasan();
	if (By && By == Hasan)
	{
		Enemy = By;
		if (APolice* Police = APolice::Get(GetWorld()))
		{
			Police->NoteCrime(ECrime::OfficerHurt, GetActorLocation(), this);
			if (bWithGun)
			{
				Police->AllowShooting(25.f);
			}
			if (Police->MayShoot() && !bArmHurt)
			{
				PullOutGun();
				Say(bSoldier ? AnyLine(SoldierShootLines) : AnyLine(ShootLines), 2.6f);
				return;
			}
		}
		if (!bLegHurt)
		{
			Enter(ECitizenState::Fight);
			return;
		}
	}
	Enter(ECitizenState::Stroll);
}

FVector AOfficer::FindShotTarget(const FVector& Him)
{
	// Into the tyres, as long as he only drives away
	const APolice* Police = APolice::Find(GetWorld());
	const AHasanCar* His = Police ? Police->GetHisCar() : nullptr;
	if (!His)
	{
		return Him;
	}
	int32 Best = -1;
	double Nearest = 1.0e9;
	for (int32 Wheel = 0; Wheel < 4; ++Wheel)
	{
		const double Far = (His->WheelHubs[Wheel]->GetComponentLocation() - GetActorLocation()).Size();
		if (His->GetFlat(Wheel) <= 0.f && Far < Nearest)
		{
			Nearest = Far;
			Best = Wheel;
		}
	}
	return Best >= 0 && FMath::FRand() < 0.6f ? His->WheelHubs[Best]->GetComponentLocation() : Him + FVector(0.0, 0.0, 10.0);
}

bool AOfficer::Act(float DeltaSeconds)
{
	if (OutTime >= 0.f)
	{
		ClimbOut(DeltaSeconds);
		return true;
	}
	ShoutPause -= DeltaSeconds;
	LookPause -= DeltaSeconds;
	APolice* Police = APolice::Find(GetWorld());
	AHasanCharacter* Hasan = GetHasan();
	const ECitizenState Now = GetState();
	if (!Police || !Hasan || !People.IsValid() || !IsFit() || Now == ECitizenState::GetUp)
	{
		bInView = false;
		return false;
	}

	const FVector Him = People->GetHasanPlace();
	const FVector ToHim = Him - GetActorLocation();
	const double Far = ToHim.Size2D();
	if (LookPause <= 0.f)
	{
		LookPause = 0.2f;
		bInView = Police->Recognises(GetActorLocation() + FVector(0.0, 0.0, 65.0), GetActorForwardVector(), OfficerEyes);
	}

	if (Police->GetStars() == 0 || Hasan->GetDownTime() >= 0.f)
	{
		// It is over
		if (Now != ECitizenState::Stroll && Now != ECitizenState::Pause)
		{
			Enter(ECitizenState::Stroll);
		}
		if (Hasan->GetDownTime() >= 0.f && Far < 2500.0)
		{
			bFacing = true;
			FacePlace = Him;
			Body->LookAt(Him);
			return true;
		}
		if (bGoesBack || SendBack())
		{
			WalkBack();
			return true;
		}
		return false;
	}

	// ---- Guns ----
	const bool bMayShoot = Police->MayShoot() && !bArmHurt;
	if (bMayShoot && bInView && Far < 4200.0)
	{
		bGoesBack = false;
		if (Now != ECitizenState::Shoot)
		{
			Enemy = Hasan;
			PullOutGun();
			LineTime = 0.f;
			Shout(bSoldier ? AnyLine(SoldierShootLines) : AnyLine(ShootLines));
		}
		return false;
	}
	if (Now == ECitizenState::Shoot)
	{
		if (bMayShoot && Police->IsSeen())
		{
			return false; // comes after him with the gun in the hand
		}
		Enter(ECitizenState::Stroll);
	}
	// ---- Fists ----
	if (Now == ECitizenState::Fight)
	{
		if (Far < 1200.0 && !People->IsHasanDriving() && !Hasan->HasSurrendered() && !bMayShoot && StateTime < 14.f)
		{
			return false;
		}
		Enter(ECitizenState::Stroll);
	}
	if (Now != ECitizenState::Stroll && GetState() != ECitizenState::Stroll)
	{
		Enter(ECitizenState::Stroll);
	}

	// ---- He drives: the car is faster than two legs ----
	const bool bDrives = People->IsHasanDriving();
	const double HisSpeed = Police->GetHisSpeed().Size2D();
	if (bDrives && (HisSpeed > 450.0 || Far > 2200.0) && !bPosted && (bGoesBack || SendBack()))
	{
		WalkBack();
		return true;
	}
	if (bInView)
	{
		bGoesBack = false;
		if (bPosted && Far > 2500.0)
		{
			bFacing = true;
			FacePlace = Him;
			return true;
		}
		bPosted = false;
		SpotsSeen = 0;
		SpotTime = 0.f;
		Spot = Him;
		ComeCloser(*Police, *Hasan, Him, DeltaSeconds);
		return true;
	}
	if (bGoesBack)
	{
		WalkBack();
		return true;
	}
	if (bPosted)
	{
		// Waits behind the car and looks where he should come from
		bFacing = true;
		FacePlace = Him;
		return true;
	}
	Search(*Police, DeltaSeconds);
	return true;
}

void AOfficer::ComeCloser(APolice& Police, AHasanCharacter& Hasan, const FVector& Him, float DeltaSeconds)
{
	const bool bDrives = People->IsHasanDriving();
	const FVector HisSpeed = Police.GetHisSpeed();
	FVector Goal = Him;
	double Reach = ArrestReach;
	if (bDrives)
	{
		// To his window
		if (const AHasanCar* His = Police.GetHisCar())
		{
			const double Side = His->GetActorTransform().InverseTransformPosition(GetActorLocation()).Y > 0.0 ? 1.0 : -1.0;
			Goal = His->GetActorTransform().TransformPosition(FVector(-20.0, 140.0 * Side, 0.0));
			Reach = 110.0;
		}
	}
	const FVector Way = Goal - GetActorLocation();
	const double Far = Way.Size2D();
	Body->LookAt(Him, 0.8f);
	if (Far < Reach && FMath::Abs(Way.Z) < 130.0)
	{
		bFacing = true;
		FacePlace = Him;
		if (HisSpeed.Size2D() < 160.0)
		{
			Police.HoldHim(DeltaSeconds);
			Shout(AnyLine(ArrestLines));
			if (Body->Acting.GetAct() != EPersonAct::Grab && !bDrives)
			{
				Body->Acting.SetAct(EPersonAct::Grab);
			}
			if (!bDrives && Far > 70.0)
			{
				WantedWay = Way.GetSafeNormal2D();
				WantedSpeed = 90.f;
			}
			return;
		}
	}
	if (Body->Acting.GetAct() == EPersonAct::Grab)
	{
		Body->Acting.SetAct(EPersonAct::None);
	}
	// Runs to where he will be. A little slower than Hasan, but with more breath
	const FVector Ahead = Way + HisSpeed * FMath::Min(0.8, Far / 900.0);
	WantedWay = Ahead.GetSafeNormal2D();
	WantedSpeed = Hasan.HasSurrendered() ? (Far > 500.0 ? 330.f : 170.f) : Far > 260.0 ? 545.f : 420.f;
	Shout(bSoldier ? AnyLine(SoldierStopLines) : HisSpeed.Size2D() > 250.0 && FMath::RandBool() ? AnyLine(ChaseLines) : AnyLine(StopLines));
}

void AOfficer::Search(APolice& Police, float DeltaSeconds)
{
	if (Body->Acting.GetAct() == EPersonAct::Grab)
	{
		Body->Acting.SetAct(EPersonAct::None);
	}
	SpotTime += DeltaSeconds;
	const FVector Last = Police.GetLastPlace();
	if (SpotsSeen == 0)
	{
		Spot = Last;
	}
	const FVector Way = Spot - GetActorLocation();
	const double Far = Way.Size2D();
	if (Far > 130.0 && SpotTime < 12.f)
	{
		WantedWay = Way.GetSafeNormal2D();
		WantedSpeed = SpotsSeen == 0 ? 520.f : 230.f;
		return;
	}
	// Looks around, then tries somewhere else
	bFacing = true;
	FacePlace = GetActorLocation() + FRotator(0.0, GetActorRotation().Yaw + 45.0 * FMath::Sin(SpotTime * 1.7), 0.0).Vector() * 500.0;
	Shout(AnyLine(LostLines));
	if (SpotTime > 13.5f || (Far <= 130.0 && FMath::FRand() < 0.5f * DeltaSeconds))
	{
		SpotTime = 0.f;
		++SpotsSeen;
		if (SpotsSeen > 3 && SendBack())
		{
			return;
		}
		// Behind the next corner: a place around the last one that can be reached on a straight line
		for (int32 Try = 0; Try < 6; ++Try)
		{
			const FVector Next = Last + FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0).Vector() * FMath::FRandRange(500.0, 2200.0);
			if (CanSee(FVector(Next.X, Next.Y, GetActorLocation().Z)))
			{
				Spot = Next;
				return;
			}
		}
		Spot = GetActorLocation() + FRotator(0.0, FMath::FRandRange(0.0, 360.0), 0.0).Vector() * 700.0;
	}
}
