// Grand Theft Automechatroniker

#include "Brawler.h"
#include "GunSounds.h"
#include "HasanWeapons.h"
#include "PersonActing.h"

#include "Engine/World.h"

namespace
{
	constexpr double BrawlReach = 118.0;

	const TCHAR* const BrawlLines[] = { TEXT("Säg das nomal!"), TEXT("Min Tisch isch das gsi!"), TEXT("Chumm doch, du Gipfeli!"), TEXT("Du häsch kei Ahnig vo Fondue!"), TEXT("Hopp Schliere! HOPP SCHLIERE!"), TEXT("Jasse chasch au nöd!"), TEXT("Ich bin im Turnverein gsi!"), TEXT("Uf d Nase? UF D NASE?!") };
	const TCHAR* const BrawlDownLines[] = { TEXT("Und? Gaht s no?"), TEXT("Stand uf, ich bin nonig fertig!"), TEXT("Das isch für s Fondue!") };
}

ABrawler* ABrawler::Send(UWorld* World, const FVector& Ground, float Yaw, int32 Kind, int32 Look, float Strength)
{
	AStreetPeople* Street = AStreetPeople::Get(World);
	if (!Street)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ABrawler* Brawler = World->SpawnActor<ABrawler>(ABrawler::StaticClass(), Ground + FVector(0.0, 0.0, 92.0), FRotator(0.0, Yaw, 0.0), Params);
	if (Brawler)
	{
		Brawler->Setup(Street, Kind, Look, ETemper::Aggressive, 0, FWalkway(), 0, 1);
		Brawler->Toughness = Strength;
		Street->Adopt(Brawler);
	}
	return Brawler;
}

void ABrawler::Brawl(ABrawler* NewRival)
{
	Rival = NewRival;
	bBrawls = NewRival != nullptr;
	AttackPause = FMath::FRandRange(0.4f, 1.6f);
}

void ABrawler::Stop(bool bAshamed)
{
	bBrawls = false;
	DrawTime = -1.f;
	if (IsUpright() && State != ECitizenState::Held)
	{
		Enter(ECitizenState::Stroll);
		if (bAshamed)
		{
			WaitHere(FMath::FRandRange(5.f, 9.f));
		}
	}
}

void ABrawler::DrawOn(ABrawler* Target)
{
	Rival = Target;
	bBrawls = Target != nullptr;
	GunSlot = 1;
	DrawTime = 0.f;
	DrawShots = 0;
}

void ABrawler::Threaten(AActor* By)
{
	bDisturbed = bDisturbed || bBrawls;
	bBrawls = false;
	Super::Threaten(By);
}

void ABrawler::Hear(EStreetNoise Noise, const FVector& Place, AActor* By)
{
	if (bBrawls)
	{
		// They only hear what is louder than they are, and not their own shots
		if (By == this || (Noise != EStreetNoise::Shot && Noise != EStreetNoise::Explosion))
		{
			return;
		}
		bDisturbed = true;
		bBrawls = false;
	}
	Super::Hear(Noise, Place, By);
}

void ABrawler::FeelBullet(const FVector& From, AActor* By)
{
	if (By == this)
	{
		return;
	}
	bDisturbed = bDisturbed || bBrawls;
	bBrawls = false;
	Super::FeelBullet(From, By);
}

void ABrawler::SeeHasan(float DeltaSeconds)
{
	if (!bBrawls)
	{
		Super::SeeHasan(DeltaSeconds);
	}
}

void ABrawler::React(AActor* By, bool bWithGun)
{
	if (bBrawls && By && By == Rival.Get() && !bWithGun)
	{
		return; // that was agreed
	}
	bDisturbed = bDisturbed || bBrawls;
	bBrawls = false;
	Super::React(By, bWithGun);
}

void ABrawler::Strike()
{
	const float Dice = FMath::FRand();
	bHeavyStrike = Dice > 0.78f;
	Body->Acting.SetAct(EPersonAct::Guard);
	Body->Acting.Start(bHeavyStrike ? (Dice > 0.9f ? EPersonMove::BellyPush : EPersonMove::Hook) : Dice > 0.4f ? EPersonMove::Cross : EPersonMove::Jab, bHeavyStrike ? 0.95f : 0.62f);
	bStriking = true;
	bStruck = false;
	AttackPause = FMath::FRandRange(0.8f, 1.9f) / Fury;
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Swing, GetActorLocation(), 0.5f);
}

bool ABrawler::Act(float DeltaSeconds)
{
	ABrawler* Other = Rival.Get();
	if (!bBrawls || !Other || !IsUpright() || State == ECitizenState::Held || State == ECitizenState::GetUp)
	{
		return false; // on the ground the rest of the body knows what to do
	}
	if (State != ECitizenState::Stroll)
	{
		Enter(ECitizenState::Stroll);
	}
	const FVector ToOther = Other->GetMiddle() - GetActorLocation();
	const double Far = ToOther.Size2D();
	const FVector Ahead = ToOther.GetSafeNormal2D();
	bFacing = true;
	FacePlace = Other->GetMiddle();
	WantedSpeed = 0.f;
	Body->LookAt(Other->GetMiddle(), 0.6f);

	// ---- He should not have done that ----
	if (DrawTime >= 0.f)
	{
		DrawTime += DeltaSeconds;
		if (DrawTime < 0.6f)
		{
			WantedWay = -Ahead;
			WantedSpeed = 170.f;
			return true;
		}
		if (!bGunOut)
		{
			bGunOut = true;
			MakeGun();
			GunMesh->SetVisibility(true);
			Say(TEXT("Jetzt lueg!"), 2.f);
		}
		GunRaised = 1.f;
		Body->Acting.SetAct(EPersonAct::None);
		Body->AimGun(1.f, Other->GetMiddle());
		if (DrawTime > 1.5f + 0.45f * DrawShots)
		{
			if (DrawShots >= 3 || Other->IsDead())
			{
				DrawTime = -1.f;
				bBrawls = false;
				PutGunAway();
				FleeFrom(Other->GetMiddle(), 25.f);
				return false;
			}
			++DrawShots;
			FireGun(Other->GetMiddle());
		}
		return true;
	}

	// ---- A blow on its way ----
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
			if (Far < BrawlReach + 20.0 && Other->IsUpright())
			{
				FPersonHit Hit;
				Hit.Kind = EHitKind::Fist;
				Hit.Way = Ahead;
				Hit.Point = Other->GetActorLocation() - Ahead * 18.0 + FVector(0.0, 0.0, bHeavyStrike ? 34.0 : 66.0);
				Hit.Damage = (bHeavyStrike ? 9.5f : 5.f) * Fury * FMath::Lerp(1.f, Toughness, 0.8f);
				Hit.Push = bHeavyStrike ? 210.f : 90.f;
				Hit.bHeavy = bHeavyStrike;
				Hit.By = this;
				UHasanWeaponsComponent::PlayAt(GetWorld(), bHeavyStrike ? EGunSound::PunchHeavy : EGunSound::Punch, Hit.Point, 0.7f);
				Other->TakeHit(Hit);
			}
		}
		else if (!bStruck && Far > 80.0)
		{
			WantedWay = Ahead;
			WantedSpeed = 150.f;
		}
		return true;
	}

	if (!Other->IsUpright())
	{
		// Waits until he is up again. There are rules
		Body->Acting.SetAct(EPersonAct::Scold);
		if (LineTime <= 0.f && People.IsValid() && People->MaySpeak() && FMath::FRand() < 0.6f * DeltaSeconds)
		{
			Say(BrawlDownLines[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(BrawlDownLines)) - 1)]);
		}
		return true;
	}
	AttackPause -= DeltaSeconds;
	const double Wanted = AttackPause < 0.35f ? 92.0 : 150.0;
	if (FMath::Abs(Far - Wanted) > 25.0)
	{
		WantedWay = Far > Wanted ? Ahead : -Ahead;
		WantedSpeed = Far > 400.0 ? 330.f : 130.f;
	}
	else
	{
		WantedWay = FVector(-Ahead.Y, Ahead.X, 0.0) * CircleSide;
		WantedSpeed = 45.f;
	}
	const EPersonAct NowAct = Body->Acting.GetAct();
	if (NowAct != EPersonAct::Guard && (NowAct != EPersonAct::Block || Body->Acting.GetActTime() > 0.7f))
	{
		Body->Acting.SetAct(EPersonAct::Guard);
	}
	else if (NowAct == EPersonAct::Guard && FMath::FRand() < 0.3f * DeltaSeconds)
	{
		Body->Acting.SetAct(EPersonAct::Block);
	}
	if (LineTime <= 0.f && People.IsValid() && People->MaySpeak() && FMath::FRand() < 0.22f * DeltaSeconds)
	{
		Say(BrawlLines[FMath::RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(BrawlLines)) - 1)]);
	}
	if (AttackPause <= 0.f && Far < BrawlReach)
	{
		Strike();
	}
	return true;
}
