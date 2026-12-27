// Grand Theft Automechatroniker

#include "Citizen.h"
#include "DroppedCash.h"
#include "AutoModel.h"
#include "AutoPlayerSettings.h"
#include "Automechatroniker.h"
#include "BulletMarks.h"
#include "CrashEffects.h"
#include "Crate.h"
#include "Explosive.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanCover.h"
#include "HasanHealth.h"
#include "HasanMelee.h"
#include "HasanSkills.h"
#include "HasanWeapons.h"
#include "LoosePart.h"
#include "PersonModels.h"
#include "Police.h"
#include "Throwable.h"
#include "Water.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ProceduralMeshComponent.h"

namespace
{
	constexpr float CitizenHalfHeight = 88.f;
	/** Below this they cannot stay on their feet */
	constexpr float WoundedHealth = 35.f;
	/** How long somebody lies there before getting up (s) */
	constexpr float LieTime = 0.7f;
	constexpr float GetUpTime = 0.75f;
	/** From the first number to "they are on their way" (seconds) */
	constexpr float CallLength = 7.5f;
	/** From here a fist reaches Hasan (cm) */
	constexpr double FistReach = 125.0;
	/** Cars slower than this only push (cm/s) */
	constexpr double KnockSpeed = 690.0;
	constexpr int32 PistolSlot = 1;
	constexpr int32 RifleSlot = 4;
	constexpr int32 ShotgunSlot = 3;

	const TCHAR* const LooksLines[] = {
		TEXT("Hoi Grosse, isch d Garage ohni dich z leise?"), TEXT("Suubere Buuch. Winterreife inklusive?"), TEXT("Mit dem Hoodie chunsch nöd is Tram."),
		TEXT("Schaffsch du au, oder luegsch nume?"), TEXT("Bisch du de Lehrling oder de Reifestapel?"), TEXT("Zum Znüni scho de dritti Gipfeli, gäll."),
		TEXT("Zieh de Buuch ii, da chunnt en Bus."), TEXT("Du riechsch nach Motorenöl und Paprika-Chips.") };
	const TCHAR* const HunterLines[] = {
		TEXT("Pssst! Du verschüüchsch mir d Gämse!"), TEXT("Mit dem Buuch gsehsch us wie en Dachs."), TEXT("Weidmannsheil! Oder was au immer du da machsch."),
		TEXT("Letscht Jahr han ich en Wanderer verwütscht. Fascht."), TEXT("Häsch en Hirsch gseh? Nei? Lüüg nöd."), TEXT("Kei Hund, kei Goof, kei Handy. So isch Jagd.") };
	const TCHAR* const HunterStrapLines[] = {
		TEXT("Schöni Flinte! Häsch s Patent?"), TEXT("Uf was gahsch? Gäms oder Steuerbehörd?"), TEXT("Das isch MIS Revier, gäll.") };
	const TCHAR* const HunterShootLines[] = {
		TEXT("Dich häng ich i d Stube!"), TEXT("Blattschuss, Bürschtli!"), TEXT("S isch Jagdsaison!"), TEXT("Du bisch z fett zum Verfähle!") };
	const TCHAR* const StrapLines[] = {
		TEXT("Aha, WK?"),
		TEXT("Muesch no is Schützehuus?"),
		TEXT("Isch das glade?"),
		TEXT("D Jagd isch im Herbscht, gäll."),
		TEXT("Hoffentlich häsch en Schii defür.")
	};
	const TCHAR* const GunSeenLines[] = {
		TEXT("Isch das... en ächti?"), TEXT("Ich han nüt gseh!"), TEXT("Das meld ich de Gmeind!"), TEXT("Isch scho wieder Schützefäscht?") };
	const TCHAR* const FollowedLines[] = {
		TEXT("Hä? Lauft de mir nah?"), TEXT("Chan ich hälfe?"), TEXT("Ich wohn nöd da, gäll!") };
	const TCHAR* const ConfrontLines[] = {
		TEXT("Was isch dis Problem?"), TEXT("Lauf wiiter, Chline!"), TEXT("Suechsch Ärger?"), TEXT("Hör uf mir nahzlaufe!") };
	const TCHAR* const HandsUpLines[] = {
		TEXT("Bitte nöd schüsse!"), TEXT("Nimm s Portemonnaie! Isch nume no d Punktecharte drin!"), TEXT("Ich han Chind und en Leasingvertrag!"), TEXT("Alles guet, alles guet...") };
	const TCHAR* const PanicLines[] = {
		TEXT("Hilfe!"), TEXT("Er het e Waffe!"), TEXT("Polizei!"), TEXT("Weg da!"), TEXT("Aaaah!") };
	const TCHAR* const AngryLines[] = {
		TEXT("Jetzt chunsch dra!"), TEXT("Spinnsch eigentlich?!"), TEXT("Chum, chum, chum!"), TEXT("Das git Schmerzensgeld!") };
	const TCHAR* const PulledOutLines[] = {
		TEXT("Hey! Das isch es Firmenauto!"), TEXT("De Leasingvertrag lauft no drü Jahr!"), TEXT("Nei! Mis Halbtax lit no im Handschuehfach!"), TEXT("Ich ha en Chindersitz hine, du Sauhund!") };
	const TCHAR* const RuinedLines[] = {
		TEXT("Hesch du dini Prüefig im Lotto gwunne?!"), TEXT("Uusstiige! Mir fülled jetzt es Unfallprotokoll us!"), TEXT("Das isch früsch poliert gsi!"), TEXT("Min Aawalt frisst dich zum Znüni!") };
	const TCHAR* const CallStartLines[] = {
		TEXT("Polizei? Chömed Sie schnäll!"), TEXT("Grüezi, ich möcht öppis mälde..."), TEXT("117? Ja, da isch de Wahnsinn los!"), TEXT("Ich bin s wieder, d Frau Hugentobler!") };
	const TCHAR* const CallMiddleLines[] = {
		TEXT("En Feschte, Brülle, dunkle Hoodie..."), TEXT("Nei, ich warte NÖD i de Warteschlaufe!"), TEXT("Er staht no da! Nei, ich gang nöd ane!"), TEXT("Buechstabiere? Jetzt?!") };
	const TCHAR* const GunmanLines[] = {
		TEXT("Ich han 21 Wiederholigskürs gmacht!"), TEXT("Das isch s Sturmgwehr vom Vatter Staat!"), TEXT("Im Wald triff ich besser, aber guet!"), TEXT("Waffeschii isch gültig!") };
	const TCHAR* const BegLines[] = {
		TEXT("Bitte... nöd..."), TEXT("Rüef d Ambulanz..."), TEXT("Ich... gspür mini Bei nüm..."), TEXT("D Franchise... isch nonig ufbruucht...") };
	const TCHAR* const BlindLines[] = {
		TEXT("Mini Auge! MINI AUGE!"), TEXT("Ich gseh nüt me! Bisch eigentli nöd ganz bache?"), TEXT("Hueresiech, das brännt!"), TEXT("Das gaht nie me use us em Bart!"),
		TEXT("Wer isch da? Wo isch da?") };
	const TCHAR* const PushedLines[] = {
		TEXT("Hey, pass doch uf!"), TEXT("Gaht s no?!"), TEXT("Trottoir! Das isch es Trottoir!") };
	const TCHAR* const HornLines[] = {
		TEXT("Ich ha Vortritt!"), TEXT("Hup dini Mueter!"), TEXT("Heb emal d Füess still am Hupi!"), TEXT("Jaja, isch ja guet!") };
	const TCHAR* const AlarmLines[] = {
		TEXT("Nachtruhe! Es isch Nachtruhe!"), TEXT("Stell das ab, ich schaffe Schicht!"), TEXT("Ich schriibe de Verwaltig es Mail!"), TEXT("Wem ghört die Charre?!") };
	const TCHAR* const WonLines[] = {
		TEXT("Und bliib lige!"), TEXT("So. Und jetzt go Zmittag."), TEXT("Nächschts Mal bringsch din Meischter mit.") };

	template <int32 Num>
	const TCHAR* AnyOf(const TCHAR* const (&Lines)[Num])
	{
		return Lines[FMath::RandRange(0, Num - 1)];
	}

	bool IsArm(EHasanBone Bone)
	{
		return Bone == EHasanBone::UpperArmL || Bone == EHasanBone::ForearmL || Bone == EHasanBone::UpperArmR || Bone == EHasanBone::ForearmR;
	}
	bool IsLeg(EHasanBone Bone)
	{
		return Bone >= EHasanBone::ThighL;
	}
}

ACitizen::ACitizen()
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationYaw = false;

	GetCapsuleComponent()->InitCapsuleSize(28.f, CitizenHalfHeight);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->bRunPhysicsWithNoController = true;
	MoveComp->bOrientRotationToMovement = false;
	MoveComp->MaxAcceleration = 1100.f;
	MoveComp->BrakingDecelerationWalking = 900.f;
	MoveComp->GroundFriction = 6.f;
	MoveComp->MaxStepHeight = 40.f;

	Body = CreateDefaultSubobject<UCitizenBodyComponent>(TEXT("Body"));
	Body->SetupAttachment(GetRootComponent());
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetRelativeLocation(FVector(0.0, 0.0, -CitizenHalfHeight));
	Body->AddTickPrerequisiteActor(this);
}

void ACitizen::Setup(AStreetPeople* InPeople, int32 Kind, int32 Look, ETemper InTemper, int32 InGunSlot, const FWalkway& InWay, int32 InPoint, int32 InStep)
{
	People = InPeople;
	Temper = InTemper;
	GunSlot = InGunSlot;
	Path = InWay;
	WayPoint = InPoint;
	WayStep = InStep;
	WaySide = FMath::FRandRange(-1.0, 1.0) * Path.HalfWidth;
	NextPause = FMath::FRandRange(8.f, 45.f);
	CircleSide = FMath::RandBool() ? 1.f : -1.f;
	Size = FMath::FRandRange(0.95f, 1.05f);
	Body->SetPerson(Kind, Look, Size);
	const FPersonModel& Person = Body->GetPerson();
	Toughness = Kind == PersonModels::Gym || Kind == PersonModels::Heavy ? 1.35f : Person.bOld ? 0.65f : Person.bFemale ? 0.9f : 1.f;
	Body->SetStiffness(Person.bOld ? 0.9f : 0.f);
	ShotsLeft = GunSlot == RifleSlot ? 20 : 12;
}

void ACitizen::Say(const TCHAR* Text, float Seconds)
{
	Line = Text;
	LineTime = Seconds;
	if (People.IsValid())
	{
		People->NoteSpeech(Seconds * 0.8f);
	}
}

void ACitizen::WaitHere(float Seconds)
{
	Patience = Seconds;
	Enter(ECitizenState::Pause);
}

void ACitizen::Occupy(const FVector& What, EPersonAct Act, float Seconds)
{
	WaitHere(Seconds);
	bOccupied = State == ECitizenState::Pause;
	OccupiedWith = What;
	if (bOccupied)
	{
		Body->Acting.SetAct(Act);
	}
}

void ACitizen::LookBehind(const FVector& Place)
{
	if (State == ECitizenState::Pause)
	{
		bOccupied = true;
		OccupiedWith = Place;
		Body->Acting.SetAct(EPersonAct::None);
	}
}

void ACitizen::SetPurse(int32 Francs, ACitizen* From)
{
	Purse = Francs;
	PurseOwner = From;
}

int32 ACitizen::TakePurse()
{
	const int32 Francs = Purse;
	Purse = 0;
	return Francs;
}

void ACitizen::DropPurse()
{
	if (Purse > 0)
	{
		ADroppedCash::Put(GetWorld(), GetMiddle() + GetActorForwardVector() * 55.0, TakePurse(), PurseOwner.Get());
	}
}

AHasanCharacter* ACitizen::GetHasan() const
{
	return People.IsValid() ? People->GetHasan() : nullptr;
}

FVector ACitizen::GetMiddle() const
{
	return Body->IsLimp() ? Body->GetRagdoll().GetMiddle() : GetActorLocation();
}

bool ACitizen::CanSee(const FVector& Place) const
{
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(CitizenEyes), /*bTraceComplex*/ false, this);
	FHitResult Hit;
	return !GetWorld()->LineTraceSingleByObjectType(Hit, GetActorLocation() + FVector(0.0, 0.0, 65.0), Place + FVector(0.0, 0.0, 55.0), FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams);
}

double ACitizen::GetWalkingPace() const
{
	const FPersonModel& Person = Body->GetPerson();
	return (Person.bOld ? 82.0 : 128.0 - 18.0 * Person.Weight) * (0.92 + 0.16 * (GetUniqueID() % 7) / 6.0);
}

void ACitizen::Enter(ECitizenState NewState)
{
	if (State == ECitizenState::Dead)
	{
		return;
	}
	if (NewState != ECitizenState::Fight)
	{
		DropStone();
	}
	if (PhoneMesh)
	{
		PhoneMesh->SetVisibility(false);
	}
	CallTime = 0.f;
	bFilming = false;
	bOccupied = false;
	if (NewState == ECitizenState::HandsUp || NewState >= ECitizenState::Fallen)
	{
		DropPurse();
	}
	State = NewState;
	StateTime = 0.f;
	bFacing = false;
	bComesCloser = false;
	bStriking = false;
	WantedWay = FVector::ZeroVector;
	WantedSpeed = 0.f;
	FreeWayPause = 0.f;
	if (NewState != ECitizenState::Shoot)
	{
		GunRaised = 0.f;
	}

	const EPersonAct Hurting = bGutHurt ? EPersonAct::HoldBelly : bArmHurt ? EPersonAct::HoldArm : EPersonAct::None;
	switch (NewState)
	{
	case ECitizenState::HandsUp:
		Body->Acting.SetAct(EPersonAct::HandsUp);
		break;
	case ECitizenState::Cower:
		Body->Acting.SetAct(EPersonAct::Cower);
		break;
	case ECitizenState::Fight:
		Body->Acting.SetAct(EPersonAct::Guard);
		AttackPause = FMath::FRandRange(0.5f, 1.1f);
		Patience = FMath::FRandRange(9.f, 16.f);
		break;
	case ECitizenState::Held:
		Body->Acting.SetAct(EPersonAct::Held);
		break;
	case ECitizenState::Confront:
		Body->Acting.SetAct(EPersonAct::Scold);
		Patience = FMath::FRandRange(2.4f, 4.f);
		break;
	default:
		Body->Acting.SetAct(Hurting);
		break;
	}
	Body->SetLimp(bLegHurt ? 1.f : bGutHurt ? 0.5f : 0.f);
	if (NewState == ECitizenState::Stroll || NewState == ECitizenState::Pause || NewState == ECitizenState::Flee)
	{
		Body->StopLooking();
	}
}

// ---------------------------------------------------------------------------------------------
// Every picture
// ---------------------------------------------------------------------------------------------

void ACitizen::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	StateTime += DeltaSeconds;
	SinceHurt += DeltaSeconds;
	SinceAimed += DeltaSeconds;
	AimedTime = SinceAimed < 0.3f ? AimedTime + DeltaSeconds : 0.f;
	LineTime -= DeltaSeconds;
	ScreamPause -= DeltaSeconds;

	UpdateCars(DeltaSeconds);
	UpdateBlood(DeltaSeconds);
	if (State == ECitizenState::Dead)
	{
		UpdateDead(DeltaSeconds);
		return;
	}
	if (Body->IsLimp())
	{
		UpdateFallen(DeltaSeconds);
		return;
	}

	WantedSpeed = 0.f;
	if (BlindTime > 0.f && IsUpright() && State != ECitizenState::Held)
	{
		StumbleBlind(DeltaSeconds);
		return;
	}
	SeeHasan(DeltaSeconds);
	const bool bOnDuty = Act(DeltaSeconds);
	const FVector Him = People.IsValid() ? People->GetHasanPlace() : GetActorLocation() + GetActorForwardVector() * 1000.0;
	switch (bOnDuty ? ECitizenState::GetUp : State)
	{
	case ECitizenState::Stroll:
	case ECitizenState::Wary:
		Stroll(DeltaSeconds);
		break;

	case ECitizenState::Pause:
		if (bOccupied)
		{
			bFacing = true;
			FacePlace = OccupiedWith;
			Body->LookAt(OccupiedWith, 0.7f);
		}
		if (StateTime > Patience)
		{
			NextPause = FMath::FRandRange(20.f, 60.f);
			Enter(ECitizenState::Stroll);
		}
		break;

	case ECitizenState::Stare:
		if (bFilming)
		{
			// The phone is upright in front of the face, and the back of it looks at him
			Danger = Him;
			const FVector Way = (Him - GetActorLocation()).GetSafeNormal2D();
			const FTransform Hand = Body->GetRightHand();
			PhoneMesh->SetWorldTransform(FTransform(FRotationMatrix::MakeFromXZ(FVector(0.0, 0.0, 1.0), Way).ToQuat(), Hand.GetLocation() + FVector(0.0, 0.0, 5.0) + Way * 1.5));
		}
		bFacing = true;
		FacePlace = Danger;
		Body->LookAt(Danger);
		if ((GetActorLocation() - Him).Size2D() < 550.0 && bSawGun)
		{
			FleeFrom(Him, FMath::FRandRange(6.f, 10.f));
		}
		else if (StateTime > Patience)
		{
			Enter(ECitizenState::Stroll);
		}
		break;

	case ECitizenState::Confront:
		Confront(DeltaSeconds);
		break;

	case ECitizenState::HandsUp:
		bFacing = true;
		FacePlace = Danger;
		Body->LookAt(Danger);
		if (AimedTime > 7.f && Body->Acting.GetAct() != EPersonAct::Kneel)
		{
			Body->Acting.SetAct(EPersonAct::Kneel);
		}
		if (SinceAimed > Patience)
		{
			FleeFrom(Danger, FMath::FRandRange(9.f, 15.f));
		}
		// Close enough, and brave enough: goes for the gun
		else if ((Temper == ETemper::Brave || Temper == ETemper::Aggressive) && StateTime > 1.2f && (GetActorLocation() - Him).Size2D() < 165.0 && FMath::FRand() < 0.35f * DeltaSeconds)
		{
			Enemy = GetHasan();
			Say(AnyOf(AngryLines));
			Enter(ECitizenState::Fight);
			AttackPause = 0.f;
		}
		break;

	case ECitizenState::Cower:
		if (StateTime > Patience && SinceAimed > 1.f)
		{
			FleeFrom(Danger, FMath::FRandRange(8.f, 14.f));
		}
		break;

	case ECitizenState::Flee:
		Flee(DeltaSeconds);
		break;

	case ECitizenState::Fight:
		Fight(DeltaSeconds);
		break;

	case ECitizenState::Shoot:
		Shoot(DeltaSeconds);
		break;

	case ECitizenState::Call:
		Call(DeltaSeconds);
		break;

	case ECitizenState::GetUp:
		if (!bOnDuty && StateTime > GetUpTime)
		{
			React(Enemy.Get(), false);
		}
		break;

	case ECitizenState::Wounded:
		UpdateWounded(DeltaSeconds);
		break;

	case ECitizenState::Held:
		if (bInSeat)
		{
			// The car is gone
			if (!GetAttachParentActor())
			{
				ThrowOut(FVector(0.0, 0.0, 100.0), nullptr);
			}
			break;
		}
		// The brave ones wriggle, the others hope that it is over soon
		Struggle += DeltaSeconds * (Temper == ETemper::Aggressive ? 0.13f : Temper == ETemper::Brave ? 0.11f : 0.055f) * Toughness;
		if (!Holder.IsValid())
		{
			Release(FVector::ZeroVector);
		}
		break;

	default:
		break;
	}
	if (State == ECitizenState::Dead || Body->IsLimp())
	{
		return;
	}
	UpdateGun(DeltaSeconds);
	if (State != ECitizenState::Held)
	{
		Walk(DeltaSeconds);
	}
}

// ---------------------------------------------------------------------------------------------
// Walking
// ---------------------------------------------------------------------------------------------

double ACitizen::GetFreePart(const FVector& Way, double Distance) const
{
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(CitizenWay), /*bTraceComplex*/ false, this);
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Vehicle);
	const FVector From = GetActorLocation() - FVector(0.0, 0.0, 28.0);
	const FVector To = From + Way * Distance;
	double Free = 1.0;
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByObjectType(Hit, From, To, Objects, TraceParams) && Hit.ImpactNormal.Z < 0.6)
	{
		Free = FMath::Max(0.0, (Hit.Distance - 30.0) / Distance);
	}
	// Nobody jumps off a bridge or into the lake
	const FVector Foot = From + Way * (Distance * Free);
	if (Water::GetDepth(GetWorld(), Foot - FVector(0.0, 0.0, 62.0)) > 70.0)
	{
		Free *= 0.1;
	}
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, Foot + FVector(0.0, 0.0, 60.0), Foot - FVector(0.0, 0.0, 190.0), FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams))
	{
		Free *= 0.2;
	}
	return Free;
}

FVector ACitizen::FindFreeWay(const FVector& Wanted, double Distance) const
{
	const double Straight = GetFreePart(Wanted, Distance);
	if (Straight > 0.98)
	{
		return Wanted;
	}
	FVector Best = Wanted;
	double BestScore = Straight * 1.1;
	for (const double Angle : { 35.0, 70.0, 110.0, 150.0 })
	{
		for (const double Side : { 1.0, -1.0 })
		{
			const FVector Way = FRotator(0.0, Angle * Side * CircleSide, 0.0).RotateVector(Wanted);
			const double Score = GetFreePart(Way, Distance) * (0.62 + 0.38 * FMath::Cos(FMath::DegreesToRadians(Angle)));
			if (Score > BestScore)
			{
				BestScore = Score;
				Best = Way;
			}
		}
	}
	return Best;
}

void ACitizen::Walk(float DeltaSeconds)
{
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	const float Pain = 1.f - (bLegHurt ? 0.6f : 0.f) - (bGutHurt ? 0.3f : 0.f);
	MoveComp->MaxWalkSpeed = FMath::Max(20.f, WantedSpeed * Pain);

	if (WantedSpeed > 0.f && !WantedWay.IsNearlyZero())
	{
		// Look ahead a few times per second
		FreeWayPause -= DeltaSeconds;
		if (FreeWayPause <= 0.f)
		{
			FreeWayPause = FMath::FRandRange(0.16f, 0.26f);
			FreeWay = FindFreeWay(WantedWay, WantedSpeed > 250.f ? 330.0 : 130.0);
			// Keep to the right of others
			if (People.IsValid())
			{
				const ACitizen* Other = People->FindInFront(GetActorLocation(), FreeWay, 130.0, 0.6, true);
				if (Other && Other != this)
				{
					FreeWay = FRotator(0.0, 38.0, 0.0).RotateVector(FreeWay);
				}
			}
		}
		AddMovementInput(FreeWay, 1.f);

		// Runs against something all the time: try the other side
		Stuck = GetVelocity().Size2D() < 0.25 * WantedSpeed ? Stuck + DeltaSeconds : 0.f;
		if (Stuck > 1.2f)
		{
			Stuck = 0.f;
			CircleSide = -CircleSide;
			FreeWayPause = 0.7f;
			FreeWay = FRotator(0.0, 100.0 * CircleSide, 0.0).RotateVector(WantedWay);
		}
	}

	const FVector Look = bFacing ? (FacePlace - GetActorLocation()).GetSafeNormal2D() : GetVelocity().Size2D() > 15.0 ? GetVelocity().GetSafeNormal2D() : FVector::ZeroVector;
	if (!Look.IsNearlyZero() && Body->Acting.GetAct() != EPersonAct::Cower)
	{
		const double Now = GetActorRotation().Yaw;
		const double Turn = FRotator::NormalizeAxis(Look.Rotation().Yaw - Now);
		SetActorRotation(FRotator(0.0, Now + Turn * (1.0 - FMath::Exp(-(bFacing ? 7.0 : 9.0) * DeltaSeconds)), 0.0));
	}
}

void ACitizen::GetAngryAt(AActor* By, const TCHAR* Text)
{
	if (!By || !IsUpright() || State == ECitizenState::Held || Body->IsLimp())
	{
		return;
	}
	Enemy = By;
	Enter(ECitizenState::Confront);
	bComesCloser = true;
	Patience = FMath::FRandRange(6.f, 9.f);
	Say(Text ? Text : AnyOf(RuinedLines), 3.4f);
}

void ACitizen::Confront(float DeltaSeconds)
{
	const FVector Him = People.IsValid() ? People->GetHasanPlace() : GetActorLocation() + GetActorForwardVector() * 1000.0;
	const FVector ToHim = Him - GetActorLocation();
	const double Far = ToHim.Size2D();
	const bool bDriving = People.IsValid() && People->IsHasanDriving();
	bFacing = true;
	FacePlace = Him;
	Body->LookAt(Him);
	if (bComesCloser)
	{
		// Right up to his face, or to his window. But not after a car that drives away
		const double Wanted = bDriving ? 210.0 : 130.0;
		if (Far > Wanted && Far < 1500.0)
		{
			WantedWay = ToHim.GetSafeNormal2D();
			WantedSpeed = Far > 450.0 && !bDriving ? 330.f : 190.f;
		}
		else if (!bDriving && Far < 200.0)
		{
			Patience = FMath::Min(Patience, StateTime + 2.2f); // has said enough soon
		}
		const AHasanCharacter* Hasan = GetHasan();
		if (Hasan && Hasan->GetDownTime() < 0.f && Hasan->Weapons->HasFirearm() && Temper != ETemper::Aggressive && !bDriving)
		{
			FleeFrom(Him, FMath::FRandRange(6.f, 10.f));
			return;
		}
	}
	if (StateTime <= Patience)
	{
		return;
	}
	FollowTime = 0.f;
	FollowStep = 0;
	const bool bWantsMore = Temper == ETemper::Aggressive || (bComesCloser && Temper == ETemper::Brave);
	if (Far < 260.0 && bWantsMore && People.IsValid() && !bDriving)
	{
		Enemy = GetHasan();
		Say(AnyOf(AngryLines));
		Enter(ECitizenState::Fight);
	}
	else if (Far < 500.0 && Temper != ETemper::Aggressive && Temper != ETemper::Brave && !bComesCloser)
	{
		FleeFrom(Him, 6.f);
	}
	else
	{
		Enter(ECitizenState::Stroll);
	}
}

void ACitizen::Attack(AActor* Whom)
{
	if (!Whom || !IsUpright() || Body->IsLimp())
	{
		return;
	}
	Enemy = Whom;
	Danger = Whom->GetActorLocation();
	if (GunSlot > 0)
	{
		PullOutGun();
	}
	else
	{
		Enter(ECitizenState::Fight);
	}
}

bool ACitizen::StartCall(const FVector& About)
{
	if (!IsUpright() || Body->IsLimp() || bGunOut || State > ECitizenState::Cower || State == ECitizenState::HandsUp || State == ECitizenState::Call || IsOfficer())
	{
		return false;
	}
	Enter(ECitizenState::Call);
	Danger = About;
	bCallDone = false;
	return true;
}

void ACitizen::ShowPhone()
{
	if (!PhoneMesh)
	{
		PhoneMesh = NewObject<UProceduralMeshComponent>(this);
		PhoneMesh->SetupAttachment(Body);
		PhoneMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PhoneMesh->RegisterComponent();
		AutoModels::BuildBox(PhoneMesh, FVector(7.4, 0.45, 3.6), FLinearColor(0.012f, 0.012f, 0.014f));
	}
	PhoneMesh->SetVisibility(true);
}

bool ACitizen::Film(float Seconds)
{
	// Who runs away only turns round again when it is far enough
	const bool bSafe = State == ECitizenState::Flee && People.IsValid() && (GetActorLocation() - People->GetHasanPlace()).Size() > 900.0;
	if (Body->IsLimp() || bGunOut || bArmHurt || IsOfficer() || !(IsCalm() || State == ECitizenState::Wary || bSafe))
	{
		return false;
	}
	Enter(ECitizenState::Stare);
	Patience = Seconds;
	bFilming = true;
	Body->Acting.SetAct(EPersonAct::Film);
	ShowPhone();
	return true;
}

float ACitizen::GetCallPart() const
{
	return State == ECitizenState::Call ? FMath::Clamp(CallTime / CallLength, 0.f, 1.f) : 0.f;
}

bool ACitizen::TakeCallDone()
{
	const bool bDone = bCallDone;
	bCallDone = false;
	return bDone;
}

void ACitizen::Call(float DeltaSeconds)
{
	const FVector Him = People.IsValid() ? People->GetHasanPlace() : Danger;
	const FVector Away = GetActorLocation() - Him;
	const double Far = Away.Size2D();
	if (CallTime <= 0.f && StateTime < 4.5f && Far < 1500.0)
	{
		// First out of his reach
		WantedWay = Away.GetSafeNormal2D();
		WantedSpeed = Body->GetPerson().bOld ? 170.f : 300.f;
		return;
	}
	if (Far < 230.0 && CanSee(Him))
	{
		FleeFrom(Him, FMath::FRandRange(8.f, 13.f)); // too close: no call
		return;
	}
	if (CallTime <= 0.f)
	{
		Body->Acting.SetAct(EPersonAct::Phone);
		ShowPhone();
	}
	const float Before = CallTime;
	CallTime += DeltaSeconds;
	if (Before < 1.4f && CallTime >= 1.4f)
	{
		Say(AnyOf(CallStartLines), 2.6f);
	}
	else if (Before < 4.3f && CallTime >= 4.3f)
	{
		Say(AnyOf(CallMiddleLines), 2.6f);
	}
	Body->LookAt(Him, 0.7f);
	WantedWay = Away.GetSafeNormal2D();
	WantedSpeed = Far < 2200.0 ? 75.f : 0.f;
	PhoneMesh->SetWorldTransform(Body->GetRightHand());
	if (CallTime >= CallLength)
	{
		bCallDone = true;
		Path.Points.Reset();
		Enter(ECitizenState::Stroll);
	}
}

void ACitizen::PutGunAway()
{
	bGunOut = false;
	if (GunMesh)
	{
		GunMesh->SetVisibility(false);
	}
}

void ACitizen::NextPoint()
{
	const int32 Num = Path.Points.Num();
	const int32 Next = WayPoint + WayStep;
	if (Path.bRing)
	{
		WayPoint = (Next + Num) % Num;
		return;
	}
	if (Next >= 0 && Next < Num)
	{
		WayPoint = Next;
		return;
	}
	FWalkway NewWay;
	int32 NewPoint = 0;
	int32 NewStep = 1;
	if (People.IsValid() && People->FindNextWay(Path.Points[WayPoint], Path, NewWay, NewPoint, NewStep))
	{
		Path = NewWay;
		WayPoint = NewPoint;
		WayStep = NewStep;
	}
	else
	{
		WayStep = -WayStep;
		WayPoint = FMath::Clamp(WayPoint + WayStep, 0, Num - 1);
	}
}

void ACitizen::Stroll(float DeltaSeconds)
{
	if (Path.Points.Num() < 2)
	{
		int32 Nearest = 0;
		if (People.IsValid() && People->FindNearestWay(GetActorLocation(), Path, Nearest))
		{
			WayPoint = Nearest;
		}
		return;
	}
	const FVector Point = Path.Points[WayPoint];
	const int32 Num = Path.Points.Num();
	const FVector Along = (Path.Points[(WayPoint + 1) % Num] - Path.Points[(WayPoint + Num - (Path.bRing || WayPoint > 0 ? 1 : 0)) % Num]).GetSafeNormal2D();
	const FVector Target = Point + FVector(-Along.Y, Along.X, 0.0) * WaySide;
	const FVector Way = Target - GetActorLocation();
	if (Way.Size2D() < 95.0)
	{
		NextPoint();
	}
	WantedWay = Way.GetSafeNormal2D();
	WantedSpeed = static_cast<float>(State == ECitizenState::Wary && FollowStep > 1 ? FMath::Min(235.0, GetWalkingPace() * 1.75) : GetWalkingPace());

	if (State == ECitizenState::Stroll && StateTime > NextPause)
	{
		// Looks into a window, at the clouds, or for the keys
		Patience = FMath::FRandRange(2.5f, 7.f);
		Enter(ECitizenState::Pause);
		Body->LookAt(GetActorLocation() + FRotator(FMath::FRandRange(-20.0, 15.0), GetActorRotation().Yaw + FMath::FRandRange(-80.0, 80.0), 0.0).Vector() * 500.0, 0.8f);
	}
}

void ACitizen::FleeFrom(const FVector& Place, float Seconds)
{
	Danger = Place;
	DangerTime = Seconds;
	if (State != ECitizenState::Flee)
	{
		Enter(ECitizenState::Flee);
		if (People.IsValid() && People->MaySpeak() && FMath::FRand() < 0.6f)
		{
			Say(AnyOf(PanicLines), 1.8f);
		}
	}
	else
	{
		StateTime = 0.f;
	}
}

void ACitizen::Flee(float DeltaSeconds)
{
	const FVector From = GetActorLocation() - Danger;
	const double Far = From.Size2D();
	if ((StateTime > DangerTime && Far > 1800.0) || Far > 7000.0)
	{
		Path.Points.Reset();
		Enter(ECitizenState::Stroll);
		return;
	}
	WantedWay = From.GetSafeNormal2D();
	if (WantedWay.IsNearlyZero())
	{
		WantedWay = GetActorForwardVector();
	}
	const FPersonModel& Person = Body->GetPerson();
	const float Fast = Person.bOld ? 235.f : 455.f - 130.f * Person.Weight - (Person.bFemale ? 25.f : 0.f);
	WantedSpeed = StateTime > 13.f ? Fast * 0.7f : Fast;
	// In a corner with him in front of it: down on the floor
	if (Far < 420.0 && Stuck > 0.8f)
	{
		Patience = FMath::FRandRange(3.f, 6.f);
		Enter(ECitizenState::Cower);
	}
}

// ---------------------------------------------------------------------------------------------
// What they notice
// ---------------------------------------------------------------------------------------------

void ACitizen::SeeHasan(float DeltaSeconds)
{
	NervePause -= DeltaSeconds;
	AHasanCharacter* Hasan = GetHasan();
	if (NervePause > 0.f || !Hasan || State > ECitizenState::Confront)
	{
		return;
	}
	const float Step = 0.2f;
	NervePause = Step;
	const FVector ToHim = People->GetHasanPlace() - GetActorLocation();
	const double Far = ToHim.Size2D();
	const double Ahead = FVector::DotProduct(ToHim.GetSafeNormal2D(), GetActorForwardVector());
	// Whoever sneaks is not heard from behind, and not seen from far away
	const bool bUnseen = Hasan->IsSneaking() && (Ahead < 0.1 || Far > 900.0);
	if (Far > 2200.0 || bUnseen || People->IsHasanDriving() || Hasan->GetDownTime() >= 0.f)
	{
		FollowTime = FMath::Max(0.f, FollowTime - Step);
		return;
	}

	// ---- A weapon in his hand ----
	const bool bGunInHand = Hasan->Weapons->HasFirearm();
	if (!bGunInHand && Hasan->Weapons->GetArmedLook() == EArmedLook::LongGun && !bSawStrap && State == ECitizenState::Stroll && Far < 600.0 && Ahead > 0.4)
	{
		// Only on his back: that is worth a look and a word, in this country people carry one home from the army every weekend
		bSawStrap = true;
		Danger = People->GetHasanPlace();
		if (FMath::FRand() < 0.5f)
		{
			Patience = FMath::FRandRange(1.2f, 2.6f);
			Enter(ECitizenState::Stare);
			if (People->MaySpeak())
			{
				Say(HasSlungGun() ? AnyOf(HunterStrapLines) : AnyOf(StrapLines));
			}
			return;
		}
	}
	if (!bGunInHand)
	{
		bSawGun = bSawGun && Far < 1200.0;
	}
	else if (!bSawGun && Far < 1500.0 && (Ahead > 0.25 || Far < 260.0) && CanSee(People->GetHasanPlace()))
	{
		bSawGun = true;
		Danger = People->GetHasanPlace();
		if (Temper == ETemper::Scared || (Far < 500.0 && Temper == ETemper::Nosy))
		{
			FleeFrom(Danger, FMath::FRandRange(7.f, 12.f));
		}
		else
		{
			Patience = FMath::FRandRange(1.5f, 3.5f);
			Enter(ECitizenState::Stare);
			if (People->MaySpeak())
			{
				Say(AnyOf(GunSeenLines));
			}
		}
		return;
	}

	// ---- Somebody walks behind them all the time ----
	const bool bBehind = Far < 850.0 && Ahead < -0.35 && GetVelocity().Size2D() > 40.0 && Hasan->GetVelocity().Size2D() > 40.0 && FVector::DotProduct(Hasan->GetVelocity().GetSafeNormal2D(), GetActorForwardVector()) > 0.5;
	FollowTime = bBehind ? FollowTime + Step : FMath::Max(0.f, FollowTime - Step * 0.5f);
	if (FollowTime < 1.f && State == ECitizenState::Wary)
	{
		FollowStep = 0;
		Enter(ECitizenState::Stroll);
	}
	if (FollowStep == 0 && FollowTime > 6.f)
	{
		FollowStep = 1;
		Enter(ECitizenState::Wary);
	}
	else if (FollowStep == 1 && FollowTime > 10.f)
	{
		FollowStep = 2;
		if (People->MaySpeak())
		{
			Say(AnyOf(FollowedLines));
		}
	}
	else if (FollowStep == 2 && FollowTime > 15.f)
	{
		FollowTime = 0.f;
		FollowStep = 0;
		if (Temper == ETemper::Scared)
		{
			FleeFrom(People->GetHasanPlace(), 8.f);
		}
		else
		{
			Say(AnyOf(ConfrontLines));
			Enter(ECitizenState::Confront);
		}
		return;
	}
	if (State == ECitizenState::Wary)
	{
		// Over the shoulder, again and again
		if (FMath::Fmod(StateTime, 2.6f) < 0.9f)
		{
			Body->LookAt(People->GetHasanPlace());
		}
		else
		{
			Body->StopLooking();
		}
		return;
	}

	// ---- Passing by: a look, and sometimes a remark about his looks ----
	if (State == ECitizenState::Stroll && Far < 420.0 && Ahead > 0.2)
	{
		Body->LookAt(People->GetHasanPlace(), 0.85f);
		if (Far < 300.0 && Temper != ETemper::Scared && People->MaySpeak() && FMath::FRand() < 0.05f)
		{
			Say(HasSlungGun() ? AnyOf(HunterLines) : AnyOf(LooksLines), 3.2f);
			if (Temper == ETemper::Aggressive)
			{
				Enter(ECitizenState::Confront);
			}
		}
	}
	else if (State == ECitizenState::Stroll)
	{
		Body->StopLooking();
	}
}

void ACitizen::Threaten(AActor* By)
{
	const bool bNew = SinceAimed > 1.f;
	SinceAimed = 0.f;
	if (!By || !IsUpright() || State == ECitizenState::Held)
	{
		return;
	}
	Danger = By->GetActorLocation();
	const double Far = (GetActorLocation() - Danger).Size2D();
	if (State == ECitizenState::HandsUp || State == ECitizenState::Cower || State == ECitizenState::Shoot)
	{
		return;
	}
	if (State == ECitizenState::Fight && Far < 220.0)
	{
		return; // too close to stop now
	}
	if (State == ECitizenState::Flee)
	{
		DangerTime = FMath::Max(DangerTime, StateTime + 5.f);
		// "Stop!" works now and then
		if (!bNew || Far > 1100.0 || FMath::FRand() > (StateTime < 1.5f ? 0.85f : 0.4f))
		{
			return;
		}
	}
	// Does not see that somebody aims at the back of the head
	const double Ahead = FVector::DotProduct((Danger - GetActorLocation()).GetSafeNormal2D(), GetActorForwardVector());
	if (Ahead < -0.1 && Far > 350.0 && IsUnaware())
	{
		return;
	}
	Enemy = By;
	if (GunSlot > 0 && !bArmHurt && Temper != ETemper::Scared && FMath::FRand() < 0.6f)
	{
		PullOutGun();
		return;
	}
	if (Far > 1700.0)
	{
		FleeFrom(Danger, FMath::FRandRange(8.f, 13.f));
		return;
	}
	Patience = FMath::FRandRange(1.f, 2.2f);
	Enter(ECitizenState::HandsUp);
	if (People.IsValid())
	{
		People->ReportCrime(ECrime::Gun, GetActorLocation(), this);
	}
	if (People.IsValid() && People->MaySpeak())
	{
		Say(AnyOf(HandsUpLines));
	}
}

void ACitizen::Hear(EStreetNoise Noise, const FVector& Place, AActor* By)
{
	if (State >= ECitizenState::HandsUp && State != ECitizenState::Cower)
	{
		if (State == ECitizenState::Flee && Noise <= EStreetNoise::Explosion)
		{
			Danger = Place;
			DangerTime = StateTime + 7.f;
		}
		return;
	}
	const double Far = (Place - GetActorLocation()).Size2D();
	const float Dice = FMath::FRand();
	Danger = Place;
	switch (Noise)
	{
	case EStreetNoise::Horn:
		// Has its own way, see HearHorn
		break;

	case EStreetNoise::Shot:
	case EStreetNoise::Explosion:
		if (GunSlot > 0 && Noise == EStreetNoise::Shot && By && Far < 2600.0 && Temper != ETemper::Scared && Dice < 0.7f && CanSee(Place))
		{
			Enemy = By;
			PullOutGun();
		}
		else if (Temper == ETemper::Scared && Far < 1200.0 && Dice < 0.4f)
		{
			Patience = FMath::FRandRange(2.f, 5.f);
			Enter(ECitizenState::Cower);
		}
		else if ((Temper == ETemper::Nosy || Temper == ETemper::Aggressive) && Far > 2600.0)
		{
			Patience = FMath::FRandRange(2.f, 5.f);
			Enter(ECitizenState::Stare);
		}
		else
		{
			FleeFrom(Place, FMath::FRandRange(8.f, 15.f));
		}
		break;

	case EStreetNoise::Scream:
	case EStreetNoise::Fight:
	{
		if (!CanSee(Place))
		{
			break;
		}
		const AHasanCharacter* Hasan = Cast<AHasanCharacter>(By);
		const bool bUnarmed = Hasan && !Hasan->Weapons->HasFirearm();
		if (bUnarmed && Far < 1100.0 && ((Temper == ETemper::Brave && Dice < 0.55f) || (Temper == ETemper::Aggressive && Dice < 0.35f)))
		{
			Enemy = By;
			if (People.IsValid() && People->MaySpeak())
			{
				Say(AnyOf(AngryLines));
			}
			Enter(ECitizenState::Fight);
		}
		else if (Temper == ETemper::Scared || (Noise == EStreetNoise::Scream && !bUnarmed) || (Far < 450.0 && Temper == ETemper::Nosy))
		{
			FleeFrom(Place, FMath::FRandRange(5.f, 9.f));
		}
		else
		{
			Patience = FMath::FRandRange(4.f, 9.f);
			Enter(ECitizenState::Stare);
		}
		break;
	}
	}
}

void ACitizen::FeelBullet(const FVector& From, AActor* By)
{
	if (!IsUpright() || State == ECitizenState::Held || State == ECitizenState::Shoot)
	{
		return;
	}
	Danger = From;
	if (State == ECitizenState::Fight || State == ECitizenState::HandsUp || FMath::FRand() > 0.35f)
	{
		FleeFrom(From, FMath::FRandRange(8.f, 14.f));
	}
	else if (State != ECitizenState::Cower)
	{
		Patience = FMath::FRandRange(1.5f, 4.f);
		Enter(ECitizenState::Cower);
	}
}

void ACitizen::React(AActor* By, bool bWithGun)
{
	if (!By)
	{
		// Nobody did it: brush the dust off and go on
		Path.Points.Reset();
		Enter(ECitizenState::Stroll);
		return;
	}
	Enemy = By;
	Danger = By->GetActorLocation();
	const float Dice = FMath::FRand();
	if (GunSlot > 0 && !bArmHurt && Dice < 0.8f)
	{
		PullOutGun();
	}
	else if (!bWithGun && Health > WoundedHealth + 8.f && !bLegHurt && !Body->HasLost(~0) && ((Temper == ETemper::Brave && Dice < 0.9f) || Temper == ETemper::Aggressive))
	{
		if (State != ECitizenState::Fight)
		{
			Enter(ECitizenState::Fight);
			if (People.IsValid() && People->MaySpeak())
			{
				Say(AnyOf(AngryLines));
			}
		}
	}
	else
	{
		FleeFrom(Danger, FMath::FRandRange(9.f, 16.f));
	}
}

// ---------------------------------------------------------------------------------------------
// Fighting
// ---------------------------------------------------------------------------------------------

void ACitizen::Fight(float DeltaSeconds)
{
	AHasanCharacter* Hasan = Cast<AHasanCharacter>(Enemy.Get());
	if (!Hasan || !People.IsValid())
	{
		Enter(ECitizenState::Stroll);
		return;
	}
	const FVector Him = People->GetHasanPlace();
	const FVector ToHim = Him - GetActorLocation();
	const double Far = ToHim.Size2D();
	bFacing = true;
	FacePlace = Him;
	Body->LookAt(Him, 0.6f);
	if (Hasan->GetDownTime() >= 0.f)
	{
		Say(AnyOf(WonLines));
		Path.Points.Reset();
		Enter(ECitizenState::Stroll);
		return;
	}
	if (People->IsHasanDriving() || Far > 1600.0 || StateTime > 45.f)
	{
		Say(AnyOf(ConfrontLines));
		Enter(ECitizenState::Confront);
		return;
	}
	if (Hasan->Weapons->HasFirearm() && Far > 260.0)
	{
		// That is not fair any more
		FleeFrom(Him, FMath::FRandRange(8.f, 13.f));
		return;
	}

	// ---- A blow on its way: it lands when the arm is stretched, if he is still there ----
	if (bStriking)
	{
		const EPersonMove Move = Body->Acting.GetMove();
		if (Move == EPersonMove::None)
		{
			bStriking = false;
		}
		else if (!bStruck && Body->Acting.GetMovePart() >= FPersonActing::GetHitPart(Move))
		{
			bStruck = true;
			const double Straight = FVector::DotProduct(ToHim.GetSafeNormal2D(), GetActorForwardVector());
			if (Far < FistReach + 25.0 && Straight > 0.6 && FMath::Abs(ToHim.Z) < 90.0)
			{
				FPersonHit Hit;
				Hit.Kind = EHitKind::Fist;
				Hit.Way = ToHim.GetSafeNormal2D();
				Hit.Point = Him - Hit.Way * 20.0 + FVector(0.0, 0.0, bHeavyStrike ? 40.0 : 60.0);
				Hit.Damage = (bHeavyStrike ? 11.f : 6.f) * FMath::Lerp(1.f, Toughness, 0.7f);
				Hit.Push = bHeavyStrike ? 260.f : 110.f;
				Hit.bHeavy = bHeavyStrike;
				Hit.By = this;
				Hasan->TakeHit(Hit);
			}
		}
		else if (!bStruck && Far > 85.0)
		{
			WantedWay = ToHim.GetSafeNormal2D(); // steps into it
			WantedSpeed = 170.f;
		}
		return;
	}

	AttackPause -= DeltaSeconds;
	if (FightWithStones(ToHim, DeltaSeconds))
	{
		return;
	}
	const bool bMyTurn = People->MayAttack(this);
	const double Wanted = bMyTurn && AttackPause < 0.4f ? 95.0 : bMyTurn ? 165.0 : 310.0;
	const FVector Ahead = ToHim.GetSafeNormal2D();
	if (Far > Wanted + 35.0)
	{
		WantedWay = FindWayTo(Him);
		WantedSpeed = Far > 500.0 ? 420.f : 210.f;
	}
	else if (Far < Wanted - 35.0)
	{
		WantedWay = -Ahead;
		WantedSpeed = 120.f;
	}
	else
	{
		WantedWay = FVector(-Ahead.Y, Ahead.X, 0.0) * CircleSide;
		WantedSpeed = 60.f;
	}

	// Sometimes the arms go up in front of the face
	const EPersonAct Act = Body->Acting.GetAct();
	if (Act == EPersonAct::Block && Body->Acting.GetActTime() > 0.9f)
	{
		Body->Acting.SetAct(EPersonAct::Guard);
	}
	else if (Act == EPersonAct::Guard && Far < 200.0 && AttackPause > 0.5f && FMath::FRand() < 0.35f * DeltaSeconds)
	{
		Body->Acting.SetAct(EPersonAct::Block);
	}

	if (bMyTurn && AttackPause <= 0.f && Far < FistReach)
	{
		const float Dice = FMath::FRand();
		const bool bRight = Dice > 0.4f && !bArmHurt;
		bHeavyStrike = Dice > 0.72f;
		const EPersonMove Move = bHeavyStrike ? (Dice > 0.88f ? EPersonMove::Kick : EPersonMove::Hook) : bRight ? EPersonMove::Cross : EPersonMove::Jab;
		Body->Acting.SetAct(EPersonAct::Guard);
		Body->Acting.Start(Move, bHeavyStrike ? 0.95f : 0.62f);
		bStriking = true;
		bStruck = false;
		AttackPause = FMath::FRandRange(0.9f, 2.1f) * (Temper == ETemper::Aggressive ? 0.7f : 1.f);
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Swing, GetActorLocation(), 0.5f);
	}
}

bool ACitizen::FightWithStones(const FVector& ToHim, float DeltaSeconds)
{
	const double Far = ToHim.Size2D();
	const EPersonMove Move = Body->Acting.GetMove();
	AThrowable* Held = Stone.Get();
	if (!Held)
	{
		if (Far < 230.0 || bArmHurt || AttackPause > 0.9f)
		{
			return false;
		}
		AThrowable* Near = AThrowable::FindNear(GetWorld(), GetActorLocation() - FVector(0.0, 0.0, 70.0), 420.0);
		if (!Near)
		{
			return false;
		}
		const FVector Way = Near->GetActorLocation() - GetActorLocation();
		if (Way.Size2D() > 75.0)
		{
			WantedWay = Way.GetSafeNormal2D();
			WantedSpeed = 330.f;
			return true;
		}
		if (Move != EPersonMove::PickUp)
		{
			Body->Acting.Start(EPersonMove::PickUp, 0.7f);
		}
		else if (Body->Acting.GetMovePart() >= FPersonActing::GetHitPart(EPersonMove::PickUp))
		{
			Stone = Near;
			Near->PickUp(Body);
			AttackPause = FMath::FRandRange(0.7f, 1.2f);
		}
		return true;
	}

	const FTransform Hand = Body->GetRightHand();
	Held->SetActorLocationAndRotation(Hand.GetLocation(), Hand.GetRotation());
	if (Move == EPersonMove::Throw)
	{
		if (Body->Acting.GetMovePart() >= FPersonActing::GetHitPart(EPersonMove::Throw))
		{
			Stone = nullptr;
			// Towards where he will be, and not every one of them would play for the national team
			const AHasanCharacter* Hasan = GetHasan();
			const FVector Lead = Hasan ? Hasan->GetVelocity() * (Far / 1500.0) : FVector::ZeroVector;
			const FVector Aim = GetActorLocation() + ToHim + Lead + FMath::VRand() * (0.05 * Far) + FVector(0.0, 0.0, 30.0);
			Held->Throw(AExplosive::FindThrow(Hand.GetLocation(), Aim, 1700.0), this);
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Throw, Hand.GetLocation(), 0.7f);
			AttackPause = FMath::FRandRange(1.f, 2.f);
		}
		return true;
	}
	if (AttackPause <= 0.f && Move == EPersonMove::None)
	{
		if (Far < 1200.0 && CanSee(People->GetHasanPlace()))
		{
			Body->Acting.Start(EPersonMove::Throw, 0.7f);
		}
		else
		{
			WantedWay = ToHim.GetSafeNormal2D();
			WantedSpeed = 330.f;
		}
	}
	return true;
}

void ACitizen::DropStone()
{
	if (AThrowable* Held = Stone.Get())
	{
		Held->Drop();
	}
	Stone = nullptr;
}

void ACitizen::PullOutGun()
{
	if (State != ECitizenState::Shoot)
	{
		Enter(ECitizenState::Shoot);
		SinceSeen = 0.f;
		AttackPause = FMath::FRandRange(0.35f, 0.8f);
		if (People.IsValid() && People->MaySpeak())
		{
			Say(HasSlungGun() ? AnyOf(HunterShootLines) : AnyOf(GunmanLines), 3.f);
		}
	}
	if (bGunOut)
	{
		return;
	}
	bGunOut = true;
	MakeGun();
	GunMesh->SetVisibility(true);
}

void ACitizen::MakeGun()
{
	if (!GunMesh)
	{
		GunMesh = NewObject<UProceduralMeshComponent>(this);
		GunMesh->SetupAttachment(Body);
		GunMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GunMesh->RegisterComponent();
		AutoModels::Build(GunMesh, AutoModels::Weapon(GunSlot - 1));
	}
}

bool ACitizen::HasSlungGun() const
{
	return GunSlot == ShotgunSlot && !IsOfficer() && &Body->GetPerson() == &PersonModels::Get(PersonModels::Hunter);
}

FVector ACitizen::FindWayTo(const FVector& Him) const
{
	const FVector Here = GetActorLocation();
	return ((Guide && !CanSee(Him) ? Guide(Here, Him) : Him) - Here).GetSafeNormal2D();
}

void ACitizen::Shoot(float DeltaSeconds)
{
	AActor* Target = Enemy.Get();
	if (!Target || !People.IsValid() || GunSlot <= 0 || bArmHurt)
	{
		FleeFrom(Danger, 10.f);
		return;
	}
	const AHasanCharacter* Hasan = Cast<AHasanCharacter>(Target);
	const FVector Him = Hasan ? People->GetHasanPlace() : Target->GetActorLocation();
	const FVector ToHim = Him - GetActorLocation();
	const double Far = ToHim.Size2D();
	bFacing = true;
	FacePlace = Him;
	Danger = Him;
	const ACitizen* Other = Hasan ? nullptr : Cast<ACitizen>(Target);
	if (Hasan ? Hasan->GetDownTime() >= 0.f : Other && (Other->GetState() == ECitizenState::Wounded || Other->GetState() == ECitizenState::Dead))
	{
		Say(AnyOf(WonLines));
		bGunOut = false;
		GunMesh->SetVisibility(false);
		Path.Points.Reset();
		Enter(ECitizenState::Stroll);
		return;
	}
	const bool bSees = CanSee(Him);
	SinceSeen = bSees ? 0.f : SinceSeen + DeltaSeconds;
	if (SinceSeen > (Guide ? 25.f : 7.f) || Far > 5000.0)
	{
		FleeFrom(Him, 10.f);
		return;
	}

	GunRaised = FMath::FInterpConstantTo(GunRaised, StateTime > 0.25f && bSees ? 1.f : 0.f, DeltaSeconds, 3.5f);
	Body->AimGun(GunRaised, Him + FVector(0.0, 0.0, 25.0));

	// Keeps some distance, and does not stand still
	const FVector Ahead = ToHim.GetSafeNormal2D();
	if (!bSees || Far > 1900.0)
	{
		WantedWay = FindWayTo(Him);
		WantedSpeed = 210.f;
	}
	else if (Far < 550.0)
	{
		WantedWay = (-Ahead + FVector(-Ahead.Y, Ahead.X, 0.0) * (0.6 * CircleSide)).GetSafeNormal();
		WantedSpeed = 150.f;
	}
	else if (FMath::Fmod(StateTime, 4.f) > 2.2f)
	{
		WantedWay = FVector(-Ahead.Y, Ahead.X, 0.0) * CircleSide;
		WantedSpeed = 120.f;
	}

	AttackPause -= DeltaSeconds;
	if (AttackPause <= 0.f && Hasan && Hasan->Melee->IsHolding() && FMath::FRand() < 0.65f)
	{
		AttackPause = 0.7f; // they could hit the wrong one
	}
	if (GunRaised > 0.95f && bSees && AttackPause <= 0.f)
	{
		FireGun(FindShotTarget(Him + FVector(0.0, 0.0, 15.0)));
		if (--ShotsLeft <= 0)
		{
			ShotsLeft = GunSlot == RifleSlot ? 20 : 12;
			AttackPause = 2.6f;
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, GetActorLocation(), 0.7f);
		}
		else if (GunSlot == RifleSlot)
		{
			AttackPause = ShotsLeft % 3 == 0 ? FMath::FRandRange(0.9f, 1.8f) : 0.13f;
		}
		else
		{
			AttackPause = FMath::FRandRange(0.5f, 1.2f);
		}
	}
}

void ACitizen::FireGun(const FVector& Target)
{
	if (!GunMesh)
	{
		return;
	}
	const bool bShotgun = GunSlot == ShotgunSlot;
	const FVector Muzzle = GunMesh->GetComponentTransform().TransformPosition(GunSlot == RifleSlot ? FVector(53.2, 0.0, 6.6) : bShotgun ? FVector(62.3, 0.0, 6.9) : FVector(15.6, 0.0, 6.1));
	for (int32 Pellet = 0; Pellet < (bShotgun ? 5 : 1); ++Pellet)
	{
		FirePellet(Muzzle, Target);
	}
	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		Effects->AddMuzzleFlash(Muzzle, (Target - Muzzle).GetSafeNormal(), GunSlot == RifleSlot ? 1.1f : bShotgun ? 1.5f : 0.8f);
	}
	UHasanWeaponsComponent::PlayAt(GetWorld(), GunSlot == RifleSlot ? EGunSound::Rifle : bShotgun ? EGunSound::Shotgun : EGunSound::Pistol, Muzzle, 0.85f);
	AStreetPeople::Report(GetWorld(), EStreetNoise::Shot, Muzzle, this);
}

void ACitizen::FirePellet(const FVector& Muzzle, const FVector& Target)
{
	// Not as good as in the shooting club
	const double Opening = GunSlot == RifleSlot ? 0.045 : GunSlot == ShotgunSlot ? 0.08 : 0.06;
	const FVector Shot = ((Target - Muzzle).GetSafeNormal() + FMath::VRand() * (Opening * FMath::Sqrt(FMath::FRandRange(0.0, 1.0)))).GetSafeNormal();
	const FBulletHit Hit = UHasanWeaponsComponent::Trace(GetWorld(), Muzzle - Shot * 40.0, Muzzle + Shot * 9000.0, this);
	FVector End = Hit.bHit ? Hit.Point : Muzzle + Shot * 9000.0;

	FPersonHit Blow;
	Blow.Kind = EHitKind::Bullet;
	Blow.Way = Shot;
	Blow.Damage = (GunSlot == RifleSlot ? 9.f : GunSlot == ShotgunSlot ? 5.f : 7.f) * (IsOfficer() ? 0.7f : 1.f); // there are many of them
	Blow.Push = 90.f;
	Blow.By = this;
	Blow.Range = static_cast<float>((Target - Muzzle).Size());

	// Is Hasan on the line, before anything else?
	AHasanCharacter* Hasan = GetHasan();
	bool bHitHasan = false;
	if (Hasan && !People->IsHasanDriving())
	{
		const FVector ToHim = Hasan->GetActorLocation() - Muzzle;
		const double Along = FVector::DotProduct(ToHim, Shot);
		const FVector Miss = Muzzle + Shot * Along - Hasan->GetActorLocation();
		if (Along > 0.0 && Along < (End - Muzzle).Size() + 40.0 && Miss.Size2D() < 26.0 && Miss.Z > -85.0 && Miss.Z < 85.0 - 45.0 * Hasan->Body->GetSneak() - Hasan->Cover->GetDucked())
		{
			End = Muzzle + Shot * (Along - 14.0);
			Blow.Point = End;
			Hasan->TakeHit(Blow);
			bHitHasan = true;
		}
	}
	ACrashEffects* Effects = ACrashEffects::Get(GetWorld());
	if (!bHitHasan && Hit.bHit)
	{
		if (ACitizen* Other = Cast<ACitizen>(Hit.Actor))
		{
			Blow.Point = Hit.Point;
			Blow.Damage *= 4.f;
			Other->TakeHit(Blow);
		}
		else if (AHasanCar* Car = Cast<AHasanCar>(Hit.Actor))
		{
			Car->TakeBullet(Cast<UProceduralMeshComponent>(Hit.Target), Hit.Section, Hit.Point, Shot, 2600.f, 0.3f);
			if (Hasan && Car->IsDrivenBy(Hasan))
			{
				// Through the window or the thin metal: does it go through his seat?
				const FVector ToSeat = People->GetHasanPlace() - Hit.Point;
				if ((ToSeat - Shot * FVector::DotProduct(ToSeat, Shot)).Size() < 38.0 && FVector::DotProduct(ToSeat, Shot) > 0.0)
				{
					Hasan->Health->Hurt(0.6f * Blow.Damage);
				}
			}
			if (Effects)
			{
				Effects->AddSparks(Hit.Point, Hit.Normal, FVector::ZeroVector, 6, 0.4f);
			}
		}
		else if (ACrate* Crate = Cast<ACrate>(Hit.Actor))
		{
			UBulletMarksComponent::AddMark(Hit.Target, Hit.Point, Hit.Normal, /*bMetal*/ false, 0.8f);
			Crate->TakeBullet(Cast<UProceduralMeshComponent>(Hit.Target), Hit.Point, Shot, GunSlot == RifleSlot ? 0.42f : 0.36f);
			if (Effects)
			{
				Effects->AddChips(Hit.Point, Hit.Normal, FVector::ZeroVector, FLinearColor(0.42f, 0.27f, 0.13f), 6, 1.6f);
			}
			UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::HitWood, Hit.Point, 0.7f);
		}
		else if (Effects)
		{
			Effects->AddDust(Hit.Point + Hit.Normal * 4.0, Hit.Normal, 10.f);
		}
	}
	if (Effects)
	{
		Effects->AddTracer(Muzzle, End);
	}
}

void ACitizen::UpdateGun(float DeltaSeconds)
{
	if (bGunOut && State != ECitizenState::Shoot && State != ECitizenState::Wounded && State != ECitizenState::GetUp)
	{
		// Put away as soon as it is over, hands are needed for running
		bGunOut = false;
		GunMesh->SetVisibility(false);
	}
	if (State != ECitizenState::Shoot && State != ECitizenState::Wounded)
	{
		GunRaised = FMath::FInterpConstantTo(GunRaised, 0.f, DeltaSeconds, 4.f);
		Body->AimGun(GunRaised, Danger);
	}
	if (bGunOut && GunMesh)
	{
		const FTransform Hand = Body->GetRightHand();
		GunMesh->SetWorldLocationAndRotation(Hand.GetLocation(), Hand.GetRotation());
	}
	else if (HasSlungGun())
	{
		MakeGun();
		GunMesh->SetVisibility(Body->IsVisible());
		const FTransform Slung = Body->GetSlungGun(FVector(15.0, 0.0, 2.5), 3.2);
		GunMesh->SetWorldLocationAndRotation(Slung.GetLocation(), Slung.GetRotation());
	}
}

void ACitizen::LoseGun()
{
	if ((bGunOut || HasSlungGun()) && GunMesh)
	{
		ALoosePart::BreakOff(GunMesh, GetVelocity() + FMath::VRand() * 120.0 + FVector(0.0, 0.0, 160.0), FMath::VRand() * 300.0);
		GunMesh->SetVisibility(false);
	}
	bGunOut = false;
	GunSlot = 0;
	GunRaised = 0.f;
}

// ---------------------------------------------------------------------------------------------
// Getting hurt
// ---------------------------------------------------------------------------------------------

bool ACitizen::TakeHit(const FPersonHit& Hit)
{
	UWorld* World = GetWorld();
	AGore* Gore = AGore::Get(World);
	const bool bShot = Hit.Kind == EHitKind::Bullet || Hit.Kind == EHitKind::Pellet;
	const EHasanBone Bone = Body->FindBone(Hit.Point);
	const bool bHead = Bone == EHasanBone::Head;
	const bool bWasUpright = IsUpright();
	const bool bWasDead = IsDead();
	bool bGoesOn = Hit.Kind == EHitKind::Bullet && Hit.Damage > 40.f;
	SinceHurt = 0.f;
	LastWound = Hit.Point;
	if (Hit.By && Hit.By != this)
	{
		Enemy = Hit.By;
	}

	if (bShot)
	{
		Body->AddWound(Hit.Point, Hit.Kind == EHitKind::Pellet ? 2.6f : 3.6f);
		if (Gore)
		{
			Gore->Hit(Hit.Point, Hit.Way, Hit.Kind == EHitKind::Pellet ? 0.55f : Hit.Damage > 40.f ? 1.35f : 1.f, this);
		}
		if (FMath::FRand() < 0.5f)
		{
			UHasanWeaponsComponent::PlayAt(World, EGunSound::Flesh, Hit.Point, 0.7f);
		}
		const bool bClose = Hit.Range < 650.f;
		if (bHead)
		{
			// A pistol makes a hole. A shotgun or a rifle from near leaves nothing to look at
			const float Chance = Hit.Kind == EHitKind::Pellet ? (bClose ? 0.45f : 0.06f) : Hit.Damage > 40.f ? (Hit.Range < 1800.f ? 0.75f : 0.35f) : Hit.Range < 160.f ? 0.4f : 0.05f;
			if (!Body->HasLost(PersonParts::Head) && FMath::FRand() < Chance)
			{
				LosePart(PersonParts::Head, Hit.Way, 1.f);
			}
		}
		else if (Hit.Kind == EHitKind::Pellet && bClose && FMath::FRand() < 0.22f)
		{
			switch (Bone)
			{
			case EHasanBone::ForearmL: LosePart(PersonParts::ForearmL, Hit.Way, 0.8f); break;
			case EHasanBone::ForearmR: LosePart(PersonParts::ForearmR, Hit.Way, 0.8f); break;
			case EHasanBone::UpperArmL: LosePart(PersonParts::ArmL, Hit.Way, 0.8f); break;
			case EHasanBone::UpperArmR: LosePart(PersonParts::ArmR, Hit.Way, 0.8f); break;
			case EHasanBone::ShinL: case EHasanBone::FootL: LosePart(PersonParts::ShinL, Hit.Way, 0.8f); break;
			case EHasanBone::ShinR: case EHasanBone::FootR: LosePart(PersonParts::ShinR, Hit.Way, 0.8f); break;
			default: break;
			}
		}
	}
	else if (Hit.Damage > 9.f || Hit.Kind == EHitKind::Tool)
	{
		const bool bTool = Hit.Kind == EHitKind::Tool;
		if (bHead || bTool)
		{
			Body->AddWound(Hit.Point, bTool ? 4.2f : 2.2f);
		}
		if (Gore)
		{
			Gore->Hit(Hit.Point, (Hit.Way + FVector(0.0, 0.0, 0.25)).GetSafeNormal(), bTool ? 0.7f : 0.3f, this);
		}
	}

	if (bWasDead)
	{
		Body->GetRagdoll().Push(Hit.Point, Hit.Way * Hit.Push * 1.6 + FVector(0.0, 0.0, 40.0), 38.0);
		return bGoesOn;
	}

	// ---- How bad is it? ----
	float Harm = Hit.Damage / Toughness;
	const bool bBlocked = Hit.Kind <= EHitKind::Thrown && !bShot && Body->Acting.GetAct() == EPersonAct::Block && !Hit.bHeavy;
	if (bShot)
	{
		Harm *= bHead ? 6.f : IsArm(Bone) || IsLeg(Bone) ? 0.55f : 1.f;
		Bleeding += bHead ? 4.f : IsArm(Bone) || IsLeg(Bone) ? 0.7f : 1.6f;
		if (IsArm(Bone))
		{
			bArmHurt = true;
			if (bGunOut)
			{
				LoseGun();
			}
		}
		bLegHurt = bLegHurt || IsLeg(Bone);
		bGutHurt = bGutHurt || Bone == EHasanBone::Chest || Bone == EHasanBone::Pelvis;
	}
	else if (bBlocked)
	{
		Harm *= 0.2f;
	}
	else if (bHead)
	{
		Harm *= 1.4f;
	}
	if (bWasUpright && IsUnaware() && !bShot)
	{
		Harm *= 1.5f; // did not see it coming
	}
	Health -= Harm;
	const FVector Thrown = Hit.Way * Hit.Push;

	if (Health <= 0.f || Body->HasLost(PersonParts::Head))
	{
		const bool bHeld = State == ECitizenState::Held;
		if (!Body->IsLimp())
		{
			Collapse(GetVelocity() * 0.7 + Thrown * (bHeld ? 0.1 : 0.45));
		}
		Body->GetRagdoll().Push(Hit.Point, Thrown + FVector(0.0, 0.0, 30.0), 45.0);
		Die(Hit.By);
		return bGoesOn;
	}
	if (Body->IsLimp())
	{
		Body->GetRagdoll().Push(Hit.Point, Thrown, 45.0);
		return bGoesOn;
	}
	if (!bWasUpright)
	{
		return bGoesOn; // lies there already
	}
	if (ScreamPause <= 0.f && (bShot || Hit.bHeavy))
	{
		ScreamPause = FMath::FRandRange(2.f, 4.f);
		UHasanWeaponsComponent::PlayAt(World, Body->GetPerson().bFemale ? EGunSound::ScreamFemale : EGunSound::ScreamMale, Hit.Point, 0.9f);
	}
	if (State == ECitizenState::Held)
	{
		return bGoesOn; // he keeps them on their feet
	}

	const bool bDown = Health < WoundedHealth * 0.6f || Body->HasLost(PersonParts::ShinL | PersonParts::ShinR) || (bShot && IsLeg(Bone))
		|| (Hit.bHeavy && !bBlocked && FMath::FRand() < 0.75f / Toughness) || (bShot && Health < WoundedHealth);
	if (bDown)
	{
		Collapse(GetVelocity() * 0.8 + Thrown * 0.55);
		Body->GetRagdoll().Push(Hit.Point, Thrown, 45.0);
		return bGoesOn;
	}

	// ---- Staggers, and then does what somebody like that does ----
	Body->Acting.Start(bBlocked ? EPersonMove::FlinchBack : bHead ? EPersonMove::FlinchHigh : EPersonMove::FlinchLow, bShot ? 0.5f : 0.42f, FMath::RandBool());
	bStriking = false;
	AttackPause = FMath::Max(AttackPause, 0.35f);
	LaunchCharacter(Hit.Way.GetSafeNormal2D() * FMath::Min(330.0, Hit.Push * 0.8), true, false);
	if (State != ECitizenState::Shoot || bArmHurt)
	{
		React(Hit.By, bShot);
	}
	if (State == ECitizenState::Fight || State == ECitizenState::Flee)
	{
		Body->Acting.SetAct(State == ECitizenState::Fight ? EPersonAct::Guard : bGutHurt ? EPersonAct::HoldBelly : bArmHurt ? EPersonAct::HoldArm : EPersonAct::None);
		Body->SetLimp(bLegHurt ? 1.f : bGutHurt ? 0.5f : 0.f);
	}
	return bGoesOn;
}

void ACitizen::LosePart(PersonParts::EPart Part, const FVector& Way, float Strength)
{
	FBodyPiece Piece;
	if (UAutoPlayerSettings::Get()->GetBlood() != EBloodAmount::All || !Body->CutOff(Part, Piece))
	{
		return;
	}
	if (bGunOut && (Part == PersonParts::ArmR || Part == PersonParts::ForearmR))
	{
		LoseGun();
	}
	SquirtTime = 5.f;
	Bleeding += 6.f;
	if (AGore* Gore = AGore::Get(GetWorld()))
	{
		const FVector Away = Way * (260.0 * Strength) + FVector(0.0, 0.0, FMath::FRandRange(140.0, 330.0)) + FMath::VRand() * 90.0;
		if (Part == PersonParts::Head && FMath::FRand() < 0.7f)
		{
			Gore->Burst(Piece.Middle, Way, 1.4f * Strength); // nothing left to fly
		}
		else
		{
			Gore->Burst(Piece.Middle, Way, 0.6f * Strength);
			Gore->AddPiece(Piece, Body->GetPerson().Looks[Body->GetLook()], Away);
		}
	}
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Splat, Piece.Middle, 1.f);
}

void ACitizen::BurnOn(float DeltaSeconds, AActor* By)
{
	const float Before = Burnt;
	Burnt += DeltaSeconds;
	if (FMath::FloorToInt32(Burnt * 3.f) != FMath::FloorToInt32(Before * 3.f))
	{
		Body->Burn(FMath::Min(0.85f, 0.12f * Burnt));
	}
	if (IsDead())
	{
		return;
	}
	Health -= 10.f * DeltaSeconds / Toughness;
	SinceHurt = 0.f;
	if (By)
	{
		Enemy = By;
	}
	if (ScreamPause <= 0.f)
	{
		ScreamPause = FMath::FRandRange(1.3f, 2.4f);
		UHasanWeaponsComponent::PlayAt(GetWorld(), Body->GetPerson().bFemale ? EGunSound::ScreamFemale : EGunSound::ScreamMale, GetMiddle(), 0.95f);
		AStreetPeople::Report(GetWorld(), EStreetNoise::Scream, GetMiddle(), By);
	}
	if (Health <= 0.f)
	{
		if (!Body->IsLimp())
		{
			Collapse(GetVelocity() * 0.7);
		}
		Die(By);
		return;
	}
	if (!IsUpright() || State == ECitizenState::Held)
	{
		return;
	}
	if (Health < WoundedHealth * 0.5f)
	{
		Collapse(GetVelocity() * 0.8);
		return;
	}
	// Away from it, but it always comes along: another direction every second
	PanicTurn -= DeltaSeconds;
	if (PanicTurn <= 0.f || State != ECitizenState::Flee)
	{
		PanicTurn = FMath::FRandRange(0.5f, 1.2f);
		const FVector Way = FRotator(0.0, GetActorRotation().Yaw + FMath::FRandRange(-75.f, 75.f), 0.0).Vector();
		FleeFrom(GetActorLocation() - Way * 500.0, 6.f);
	}
}

void ACitizen::SprayFace(const FLinearColor& Color, AActor* By)
{
	if (IsDead())
	{
		return;
	}
	Body->PaintFace(Color);
	if (!IsUpright() || State == ECitizenState::Held || Body->IsLimp())
	{
		return;
	}
	if (BlindTime <= 0.f)
	{
		Enter(ECitizenState::GetUp);
		LoseGun();
		CoughPause = 0.f;
		PanicTurn = 0.f;
		Say(AnyOf(BlindLines));
		AStreetPeople::Report(GetWorld(), EStreetNoise::Fight, GetMiddle(), By);
	}
	Enemy = By;
	SinceHurt = 0.f;
	BlindTime = FMath::Min(9.f, FMath::Max(4.f, BlindTime + 0.2f));
}

void ACitizen::StumbleBlind(float DeltaSeconds)
{
	BlindTime -= DeltaSeconds;
	if (BlindTime <= 0.f)
	{
		Body->Acting.SetAct(EPersonAct::None);
		React(Enemy.Get(), false);
		return;
	}
	bFacing = false;
	Body->StopLooking();
	Body->Acting.SetAct(EPersonAct::RubEyes);
	CoughPause -= DeltaSeconds;
	if (CoughPause <= 0.f)
	{
		CoughPause = FMath::FRandRange(1.6f, 3.f);
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Cough, GetMiddle(), 0.8f);
	}
	// A few steps, somewhere
	PanicTurn -= DeltaSeconds;
	if (PanicTurn <= 0.f)
	{
		PanicTurn = FMath::FRandRange(0.7f, 1.6f);
		WantedWay = FRotator(0.0, GetActorRotation().Yaw + FMath::FRandRange(-120.f, 120.f), 0.0).Vector();
		FreeWayPause = 0.f;
	}
	WantedSpeed = 62.f;
	Walk(DeltaSeconds);
}

void ACitizen::TakeBlast(const FVector& Location, float Power, double Radius)
{
	const FVector Middle = GetMiddle();
	const FVector Away = (Middle + FVector(0.0, 0.0, 30.0) - Location).GetSafeNormal();
	const double Far = (Middle - Location).Size();
	const float Push = static_cast<float>(Power * FMath::Clamp(1.0 - Far / Radius, 0.0, 1.0));
	if (Push <= 0.02f)
	{
		return;
	}
	Body->Burn(FMath::Clamp(Push * 1.1f - 0.2f, 0.f, 0.62f));
	const FVector Speed = Away * (200.0 + 480.0 * Push) + FVector(0.0, 0.0, 120.0 + 330.0 * Push);
	if (!Body->IsLimp() && (Push > 0.16f || IsDead()))
	{
		Collapse(Speed);
	}
	else if (Body->IsLimp())
	{
		Body->GetRagdoll().PushAll(Speed);
	}
	if (Body->IsLimp())
	{
		// The blast comes from below: it takes the legs away first, so they turn over in the air
		Body->GetRagdoll().Push(Middle - FVector(0.0, 0.0, 85.0), (Away + FMath::VRand() * 0.5) * (650.0 * Push), 95.0);
	}
	if (Push > 0.5f)
	{
		using namespace PersonParts;
		const EPart All[] = { ShinL, ShinR, ArmL, ArmR, ForearmL, ForearmR, Head };
		const int32 Count = Push > 0.72f ? 4 : 2;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			LosePart(All[FMath::RandRange(0, UE_ARRAY_COUNT(All) - 1)], Away, 1.f + Push);
		}
		if (AGore* Gore = AGore::Get(GetWorld()))
		{
			Gore->Burst(Middle, (Away + FVector(0.0, 0.0, 0.6)).GetSafeNormal(), 2.f);
		}
	}
	else if (Push > 0.2f)
	{
		for (int32 Wound = 0; Wound < 3; ++Wound)
		{
			Body->AddWound(Middle - Away * 15.0 + FMath::VRand() * 35.0, FMath::FRandRange(2.f, 4.f));
		}
		Bleeding += 2.f;
	}
	if (IsDead())
	{
		return;
	}
	Health -= 260.f * Push * Push / Toughness;
	if (Health <= 0.f || Body->HasLost(PersonParts::Head))
	{
		Die(GetHasan());
	}
}

void ACitizen::Knock(const FVector& Velocity)
{
	if (!IsDead() && !Body->IsLimp())
	{
		Collapse(Velocity);
	}
}

void ACitizen::TakeDown(AActor* By)
{
	Enemy = By;
	Health = 0.f;
	Bleeding = 0.f;
	Holder = nullptr;
	Collapse(GetActorForwardVector() * 60.0);
	Die(By);
}

void ACitizen::Toss(const FVector& Velocity)
{
	if (Body->IsLimp())
	{
		Body->GetRagdoll().PushAll(Velocity);
	}
	else if (!bInSeat)
	{
		Collapse(Velocity);
	}
}

void ACitizen::Collapse(const FVector& Velocity)
{
	if (State == ECitizenState::Held)
	{
		Holder = nullptr;
	}
	if (bInSeat)
	{
		bInSeat = false;
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		SetActorRotation(FRotator(0.0, GetActorRotation().Yaw, 0.0));
	}
	Body->Acting.StopMove();
	Body->Collapse(Velocity);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	RestTime = 0.f;
	if (State != ECitizenState::Dead)
	{
		if (State != ECitizenState::Wounded)
		{
			WoundedTime = 0.f;
		}
		Enter(ECitizenState::Fallen);
	}
}

void ACitizen::Die(AActor* By)
{
	if (IsDead())
	{
		return;
	}
	Enter(ECitizenState::Dead);
	Health = 0.f;
	Struggle = 0.f;
	LoseGun();
	Line = nullptr;
	LineTime = 0.f;
	if (!Body->IsLimp())
	{
		Body->Acting.StopMove();
		Body->Collapse(FVector::ZeroVector);
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GetCharacterMovement()->DisableMovement();
	}
	if (People.IsValid() && By && By == GetHasan())
	{
		People->ReportCrime(IsOfficer() ? ECrime::OfficerKilled : ECrime::Kill, GetMiddle(), this);
		GetHasan()->Skills->Count(EHasanCount::KnockedDown);
	}
}

void ACitizen::UpdateFallen(float DeltaSeconds)
{
	const FPersonRagdoll& Doll = Body->GetRagdoll();
	const FVector Middle = Doll.GetMiddle();
	if ((Middle - GetActorLocation()).Size() > 70.0)
	{
		SetActorLocation(Middle, false, nullptr, ETeleportType::TeleportPhysics);
	}

	// ---- Hard landings hurt too ----
	FVector Place;
	FVector Normal;
	const float Impact = Doll.GetImpact(Place, Normal);
	if (Impact > 620.f && StateTime > 0.1f && SinceHurt > 0.15f)
	{
		SinceHurt = 0.f;
		Health -= (Impact - 500.f) * 0.05f / Toughness;
		Body->AddWound(Place, 3.f);
		if (AGore* Gore = AGore::Get(GetWorld()))
		{
			Gore->Hit(Place + Normal * 6.0, -Normal, 0.5f, this);
		}
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Thud, Place, 0.8f);
		if (Health <= 0.f)
		{
			Die(Enemy.Get());
			return;
		}
	}
	RestTime = Doll.GetSpeed() < 45.0 ? RestTime + DeltaSeconds : 0.f;
	if (RestTime > LieTime || StateTime > 9.f)
	{
		StandUp();
	}
}

void ACitizen::StandUp()
{
	const FPersonRagdoll& Doll = Body->GetRagdoll();
	const FVector Middle = Doll.GetMiddle();
	bOnBack = !Doll.LiesOnBelly();
	const FVector Spine = Doll.GetSpine();
	const double Yaw = (bOnBack ? -Spine : Spine).Rotation().Yaw;

	FVector Stand = Middle + FVector(0.0, 0.0, CitizenHalfHeight);
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(CitizenFloor), /*bTraceComplex*/ false, this);
	FHitResult Floor;
	if (GetWorld()->LineTraceSingleByObjectType(Floor, Middle + FVector(0.0, 0.0, 60.0), Middle - FVector(0.0, 0.0, 250.0), FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams))
	{
		Stand.Z = Floor.ImpactPoint.Z + CitizenHalfHeight + 2.0;
	}
	SetActorLocationAndRotation(Stand, FRotator(0.0, Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	const bool bBadlyHurt = Health < WoundedHealth || Body->HasLost(~0) || (bLegHurt && FMath::FRand() < 0.75f);
	Enter(bBadlyHurt ? ECitizenState::Wounded : ECitizenState::GetUp);
	Body->Recover();
	Body->Acting.SetAct(bBadlyHurt ? (bOnBack ? EPersonAct::LieOnBack : EPersonAct::Crawl) : EPersonAct::None);
	if (bBadlyHurt)
	{
		WoundedTime = 0.f;
		LastSmear = FVector::ZeroVector;
		Bleeding = FMath::Max(Bleeding, 1.f);
		Patience = FMath::FRandRange(3.f, 7.f);
	}
}

void ACitizen::UpdateWounded(float DeltaSeconds)
{
	WoundedTime += DeltaSeconds;
	Health -= DeltaSeconds * FMath::Clamp(Bleeding, 1.f, 3.5f);
	if (Health <= 0.f)
	{
		Die(Enemy.Get());
		return;
	}
	const FVector Him = Enemy.IsValid() && People.IsValid() && Enemy == GetHasan() ? People->GetHasanPlace() : Danger;
	const double Far = (Him - GetActorLocation()).Size2D();
	const EPersonAct Act = Body->Acting.GetAct();

	if (Act == EPersonAct::LieOnBack)
	{
		bFacing = false;
		Body->LookAt(Him);
		// One hand is still good enough for one last shot
		if (bGunOut && !bArmHurt && !bLastShotDone && !Body->HasLost(PersonParts::ArmR | PersonParts::ForearmR))
		{
			GunRaised = FMath::FInterpConstantTo(GunRaised, StateTime > 0.9f ? 1.f : 0.f, DeltaSeconds, 1.6f);
			Body->AimGun(GunRaised, Him);
			if (GunRaised >= 1.f && StateTime > 2.f)
			{
				FireGun(Him + FVector(0.0, 0.0, 10.0));
				bLastShotDone = FMath::FRand() < 0.6f;
				StateTime = 1.4f;
				if (bLastShotDone)
				{
					LoseGun();
				}
			}
			return;
		}
		if (Far < 700.0 && People.IsValid() && People->MaySpeak() && FMath::FRand() < 0.5f * DeltaSeconds)
		{
			Say(AnyOf(BegLines), 3.f);
		}
		if (StateTime > Patience && Far > 250.0)
		{
			// Over on the belly, and away
			StateTime = 0.f;
			Patience = FMath::FRandRange(6.f, 12.f);
			Body->Acting.SetAct(EPersonAct::Crawl);
			LastSmear = FVector::ZeroVector;
		}
		return;
	}

	// ---- Drags on, and leaves a trail ----
	WantedWay = (GetActorLocation() - Him).GetSafeNormal2D();
	if (Far > 3500.0)
	{
		WantedWay = GetActorForwardVector();
	}
	WantedSpeed = StateTime > 0.6f ? 75.f : 0.f; // the pain makes 30 of it
	Body->SetLimp(0.f);
	const FVector Belly = GetActorLocation() - FVector(0.0, 0.0, CitizenHalfHeight - 4.0) - GetActorForwardVector() * 25.0;
	if (LastSmear.IsZero())
	{
		LastSmear = Belly;
	}
	else if ((Belly - LastSmear).Size2D() > 18.0)
	{
		if (AGore* Gore = AGore::Get(GetWorld()))
		{
			Gore->AddSmear(LastSmear, Belly, 11.f, FMath::Clamp(Bleeding * 0.3f, 0.35f, 1.f));
		}
		LastSmear = Belly;
	}
	if (StateTime > Patience || (Far < 170.0 && StateTime > 2.f))
	{
		StateTime = 0.f;
		Patience = FMath::FRandRange(5.f, 9.f);
		// Turns round to him with a hand up
		SetActorRotation(FRotator(0.0, GetActorRotation().Yaw + 180.0, 0.0));
		Body->Acting.SetAct(EPersonAct::LieOnBack);
	}
}

void ACitizen::UpdateDead(float DeltaSeconds)
{
	const FPersonRagdoll& Doll = Body->GetRagdoll();
	const FVector Middle = Doll.GetMiddle();
	if ((Middle - GetActorLocation()).Size() > 70.0 && !Doll.IsResting())
	{
		SetActorLocation(Middle, false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (!bPoolMade && Doll.GetSpeed() < 60.0 && StateTime > 0.5f)
	{
		bPoolMade = true;
		if (Bleeding > 0.f)
		{
			if (AGore* Gore = AGore::Get(GetWorld()))
			{
				const FVector Chest = Doll.GetPoint(FPersonRagdoll::Neck);
				const FVector Place = Body->HasLost(PersonParts::Head) ? Chest : FMath::Lerp(Middle, Chest, 0.6);
				Gore->AddPool(Place, FMath::Clamp(32.f + Bleeding * 9.f, 40.f, 95.f), FMath::FRandRange(12.f, 20.f));
			}
		}
	}
}

void ACitizen::UpdateBlood(float DeltaSeconds)
{
	AGore* Gore = Bleeding > 0.f || SquirtTime > 0.f || LastStep != Body->GetStepCount() ? AGore::Get(GetWorld()) : nullptr;
	if (!Gore)
	{
		return;
	}
	if (SquirtTime > 0.f)
	{
		SquirtTime -= DeltaSeconds;
		using namespace PersonParts;
		for (const EPart Part : { Head, ArmL, ArmR, ForearmL, ForearmR, ShinL, ShinR })
		{
			if (Body->HasLost(Part))
			{
				FVector Place;
				FVector Way;
				Body->GetStump(Part, Place, Way);
				Gore->Squirt(Place, Way, FMath::Min(1.f, SquirtTime / 3.f));
			}
		}
	}
	DripPause -= DeltaSeconds;
	if (Bleeding > 0.f && DripPause <= 0.f && !IsDead() && !Body->IsLimp())
	{
		DripPause = FMath::FRandRange(0.25f, 0.8f) / FMath::Clamp(Bleeding * 0.5f, 0.5f, 2.f);
		Gore->Drip(GetMiddle() + GetActorForwardVector() * 12.0, GetVelocity() * 0.5, 1);
		if (State != ECitizenState::Wounded)
		{
			Health = FMath::Max(1.f, Health - 0.25f * Bleeding);
		}
	}
	if (LastStep != Body->GetStepCount())
	{
		LastStep = Body->GetStepCount();
		const bool bLeft = LastStep % 2 == 0;
		Gore->Step(Feet[bLeft ? 0 : 1], Body->GetFootPlace(bLeft), GetActorForwardVector(), bLeft);
	}
}

// ---------------------------------------------------------------------------------------------
// Cars
// ---------------------------------------------------------------------------------------------

void ACitizen::HearHorn(const FVector& Place, const FVector& CarWay)
{
	if (!IsUpright() || State == ECitizenState::Held || CarPause > 0.f)
	{
		return;
	}
	CarPause = 2.5f;
	const FVector From = GetActorLocation() - Place;
	const FVector Beside = From - CarWay * FVector::DotProduct(From, CarWay);
	const FVector Aside = Beside.Size2D() > 5.0 ? Beside.GetSafeNormal2D() : FVector(-CarWay.Y, CarWay.X, 0.0);
	LaunchCharacter(Aside * 380.0 + FVector(0.0, 0.0, 150.0), true, true);
	Body->Acting.Start(FVector::DotProduct(Aside, GetActorRightVector()) > 0.0 ? EPersonMove::DodgeRight : EPersonMove::DodgeLeft, 0.7f);
	if (People.IsValid() && People->MaySpeak())
	{
		Say(AnyOf(HornLines));
	}
}

void ACitizen::Complain()
{
	Say(AnyOf(AlarmLines));
}

void ACitizen::UpdateCars(float DeltaSeconds)
{
	CarPause -= DeltaSeconds;
	bool bCarNear = false;
	const FVector Middle = GetMiddle();
	const TArray<TWeakObjectPtr<AHasanCar>> Nobody;
	for (const TWeakObjectPtr<AHasanCar>& Pointer : People.IsValid() ? People->GetFastCars() : Nobody)
	{
		AHasanCar* Car = Pointer.Get();
		if (!Car)
		{
			continue;
		}
		const FVector CarSpeed = Car->GetVelocity();
		const double Speed = CarSpeed.Size();
		const FVector FromCar = Middle - Car->GetActorLocation();
		const double Far = FromCar.Size();
		if (Far > 300.0 + Speed * 1.3)
		{
			continue;
		}
		bCarNear = bCarNear || Far < 330.0 + Speed * 0.12;

		// ---- Jump out of its way ----
		const FVector CarWay = CarSpeed.GetSafeNormal2D();
		const double Along = FVector::DotProduct(FromCar, CarWay);
		const FVector Beside = FromCar.GetSafeNormal2D() * FromCar.Size2D() - CarWay * Along;
		if (IsUpright() && State != ECitizenState::Held && Speed > 600.0 && Along > 100.0 && Along < Speed * 0.75 && Beside.Size2D() < 170.0 && CarPause <= 0.f)
		{
			CarPause = 1.5f;
			const float Quick = Temper == ETemper::Aggressive ? 0.35f : Body->GetPerson().bOld ? 0.3f : 0.65f;
			if (FMath::FRand() < Quick)
			{
				const FVector Aside = Beside.Size2D() > 5.0 ? Beside.GetSafeNormal2D() : FVector(-CarWay.Y, CarWay.X, 0.0);
				LaunchCharacter(Aside * 420.0 + FVector(0.0, 0.0, 190.0), true, true);
				Body->Acting.Start(FVector::DotProduct(Aside, GetActorRightVector()) > 0.0 ? EPersonMove::DodgeRight : EPersonMove::DodgeLeft, 0.7f);
				Enemy = nullptr;
				FleeFrom(Car->GetActorLocation(), 4.f);
				if (People->MaySpeak())
				{
					Say(AnyOf(PushedLines));
				}
			}
		}

		// ---- Too late ----
		const FVector Local = Car->GetActorTransform().InverseTransformPositionNoScale(Middle);
		const FVector LocalSpeed = Car->GetActorTransform().InverseTransformVectorNoScale(CarSpeed);
		const FVector& Half = HasanCarShape::BodyExtent;
		const bool bLying = !IsUpright();
		const double Margin = bLying ? 4.0 : 24.0;
		if (FMath::Abs(Local.X) > Half.X + Margin || FMath::Abs(Local.Y) > Half.Y + Margin || Local.Z > (bLying ? 20.0 : 150.0) || Local.Z < -140.0)
		{
			continue;
		}
		AActor* const Driver = Car->HasDriver() ? static_cast<AActor*>(GetHasan()) : nullptr;
		if (bLying)
		{
			// Under the wheels
			if (Speed > 220.0 && SinceHurt > 0.22f && StateTime > 0.25f)
			{
				SinceHurt = 0.f;
				Body->AddWound(Middle, 6.f);
				Bleeding += 3.f;
				if (AGore* Gore = AGore::Get(GetWorld()))
				{
					Gore->Hit(Middle, (CarWay + FVector(0.0, 0.0, 0.3)).GetSafeNormal(), 1.2f, this);
					Gore->AddSmear(Middle, Middle + CarWay * 90.0, 24.f, 0.9f);
				}
				UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Splat, Middle, 0.8f);
				if (Body->IsLimp())
				{
					Body->GetRagdoll().PushAll(CarSpeed * 0.3 + FVector(0.0, 0.0, 90.0));
				}
				if (Speed > 1500.0 && FMath::FRand() < 0.35f)
				{
					const PersonParts::EPart Limbs[] = { PersonParts::ShinL, PersonParts::ShinR, PersonParts::ForearmL, PersonParts::ForearmR, PersonParts::Head };
					LosePart(Limbs[FMath::RandRange(0, 4)], CarWay, 1.f);
				}
				if (!IsDead())
				{
					Enemy = Driver;
					Health -= 45.f / Toughness;
					if (Health <= 0.f || Body->HasLost(PersonParts::Head))
					{
						Die(Driver);
					}
				}
			}
			continue;
		}

		// Which side hits, and how fast does that side come?
		const double GapX = Half.X - FMath::Abs(Local.X);
		const double GapY = Half.Y - FMath::Abs(Local.Y);
		const FVector Side = GapX < GapY ? FVector(FMath::Sign(Local.X), 0.0, 0.0) : FVector(0.0, FMath::Sign(Local.Y), 0.0);
		const double Closing = FVector::DotProduct(LocalSpeed, Side);
		if (Closing < 60.0)
		{
			continue;
		}
		const FVector Out = Car->GetActorTransform().TransformVectorNoScale(Side).GetSafeNormal2D();
		if (Closing < KnockSpeed)
		{
			if (SinceHurt > 0.8f)
			{
				SinceHurt = 0.f;
				LaunchCharacter(Out * (Closing * 0.9 + 120.0) + FVector(0.0, 0.0, 80.0), true, true);
				Body->Acting.Start(EPersonMove::FlinchLow, 0.6f);
				Health = FMath::Max(12.f, Health - static_cast<float>(Closing) * 0.012f);
				UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Thud, Middle, 0.5f);
				Say(AnyOf(PushedLines));
				if (Temper == ETemper::Scared || Temper == ETemper::Nosy)
				{
					FleeFrom(Car->GetActorLocation(), 5.f);
				}
				else if (State < ECitizenState::Confront)
				{
					Enter(ECitizenState::Confront);
				}
			}
			continue;
		}

		// ---- Over the bonnet ----
		const float Hard = static_cast<float>(Closing / 2778.0); // 1 = 100 km/h
		Enemy = Driver;
		SinceHurt = 0.f;
		const FVector Contact = Middle - Out * 18.0 - FVector(0.0, 0.0, 25.0);
		Collapse(CarSpeed * 0.62 + Out * 120.0 + FVector(0.0, 0.0, 160.0 + 300.0 * Hard));
		// The legs are taken away first, the head comes down on the windscreen
		Body->GetRagdoll().Push(Middle - FVector(0.0, 0.0, 60.0), CarSpeed * 0.45, 55.0);
		Body->AddWound(Contact, 5.f);
		Body->AddWound(Contact + FVector(0.0, 0.0, 45.0), 4.f);
		Bleeding += 2.f + 4.f * Hard;
		if (AGore* Gore = AGore::Get(GetWorld()))
		{
			Gore->Hit(Contact, (CarWay + FVector(0.0, 0.0, 0.35)).GetSafeNormal(), 0.8f + Hard, this);
			if (Hard > 0.75f)
			{
				Gore->Burst(Contact, (CarWay + FVector(0.0, 0.0, 0.5)).GetSafeNormal(), Hard);
			}
		}
		if (Hard > 0.75f)
		{
			LosePart(FMath::RandBool() ? PersonParts::ShinL : PersonParts::ShinR, CarWay, 1.4f);
			if (Hard > 1.05f)
			{
				LosePart(FMath::RandBool() ? PersonParts::ArmL : PersonParts::Head, CarWay, 1.6f);
			}
		}
		UHasanWeaponsComponent::PlayAt(GetWorld(), Hard > 0.7f ? EGunSound::Splat : EGunSound::Thud, Contact, 1.f);
		// A body is not a wall, but the car feels it
		Car->Chassis->AddImpulse(-CarWay * (75.0 * FMath::Min(1400.0, Closing) * 0.6));
		Health -= (22.f + 175.f * Hard) / Toughness;
		AStreetPeople::Report(GetWorld(), EStreetNoise::Scream, Middle, Driver);
		if (Driver)
		{
			People->ReportCrime(ECrime::RunOver, Middle, this);
		}
		if (Health <= 0.f || Body->HasLost(PersonParts::Head))
		{
			Die(Driver);
		}
	}

	// A capsule would stop a car like a post. Close to a fast one it is not there
	if (!Body->IsLimp())
	{
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Vehicle, bCarNear ? ECR_Ignore : ECR_Block);
	}
}

// ---------------------------------------------------------------------------------------------
// In Hasan's arm
// ---------------------------------------------------------------------------------------------

bool ACitizen::Grab(AHasanCharacter* By)
{
	if (!IsUpright() || State == ECitizenState::Held || Body->IsLimp())
	{
		return false;
	}
	LoseGun();
	Enter(ECitizenState::Held);
	Enemy = By;
	Holder = By;
	Struggle = 0.f;
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Say(AnyOf(HandsUpLines));
	if (People.IsValid())
	{
		People->ReportCrime(ECrime::Gun, GetActorLocation(), this);
	}
	return true;
}

void ACitizen::CarryTo(const FVector& Location, float Yaw, const FVector& Velocity)
{
	SetActorLocationAndRotation(Location, FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->Velocity = Velocity; // so that the legs keep up
}

void ACitizen::Release(const FVector& Velocity)
{
	if (State != ECitizenState::Held)
	{
		return;
	}
	Holder = nullptr;
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	GetCharacterMovement()->Velocity = FVector::ZeroVector;
	if (Velocity.Size() > 250.0)
	{
		Collapse(Velocity);
		return;
	}
	React(Enemy.Get(), Temper == ETemper::Scared);
}

// ---------------------------------------------------------------------------------------------
// In a car
// ---------------------------------------------------------------------------------------------

void ACitizen::SitIn(AActor* Car, const FVector& Place)
{
	Enter(ECitizenState::Held);
	bInSeat = true;
	Body->Acting.SetAct(EPersonAct::Sit);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AttachToActor(Car, FAttachmentTransformRules::KeepWorldTransform);
	SetActorRelativeLocation(Place);
	SetActorRelativeRotation(FRotator::ZeroRotator);
}

void ACitizen::DragOut(const FVector& Place, float Yaw, bool bOnFeet)
{
	if (!bInSeat)
	{
		return;
	}
	if (bOnFeet && Body->Acting.GetAct() != EPersonAct::Held)
	{
		Body->Acting.SetAct(EPersonAct::Held);
		Say(AnyOf(PulledOutLines), 3.f);
	}
	SetActorRelativeLocation(Place);
	SetActorRelativeRotation(FRotator(0.f, Yaw, 0.f));
}

void ACitizen::ThrowOut(const FVector& Velocity, AActor* By)
{
	if (bInSeat)
	{
		Enemy = By;
		if (By && LineTime <= 0.f)
		{
			Say(AnyOf(PulledOutLines), 3.f);
		}
		Collapse(Velocity);
	}
}
