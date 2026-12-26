// Grand Theft Automechatroniker

#include "StyleShop.h"
#include "AutoModel.h"
#include "GunSounds.h"
#include "HasanCharacter.h"
#include "HasanStyle.h"
#include "HasanWeapons.h"
#include "Mission.h"
#include "MissionCast.h"
#include "PersonActing.h"
#include "PersonModels.h"
#include "UsePlace.h"

#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/BarberShop.inl"
#include "ModelData/ClothesShop.inl"

namespace
{
	// ---- The same numbers as in Tools/Blender/stylists.py, with Y to the right ----
	const FVector StylistSpot(242.0, -352.0, 0.0);
	/** On the carpet in front of the mirror */
	const FVector TryOnSpot(-168.0, -200.0, 0.0);
	constexpr float TryOnFar = 215.f;
	/** The chair that has a customer today */
	const FVector ChairSpot(-250.0, -200.0, 0.0);
	constexpr float ChairFar = 138.f;
	const FVector BesideChair(-190.0, -85.0, 0.0);
	const FVector BehindChair(-172.0, -200.0, 0.0);

	const TCHAR* const ZwirnHelloLines[] = {
		TEXT("Grüezi. Please don't touch anything with those hands."),
		TEXT("Ah, a mechanic. The black things are over there."),
		TEXT("Grüezi. We also have clothes for people with money.") };
	const TCHAR* const ZwirnChatLines[] = {
		TEXT("It stretches. Everything stretches."),
		TEXT("I wouldn't. But I also have a mirror at home."),
		TEXT("That is Italian. The label, not the shirt."),
		TEXT("In Milan everybody wears this now. In 1994 too."),
		TEXT("Breathe out. No, all of it.") };
	const TCHAR* const ZwirnSoldLines[] = {
		TEXT("Very brave. No exchange, by the way."),
		TEXT("It suits you. It really suits my turnover."),
		TEXT("With that you get in anywhere. Except into clubs."),
		TEXT("Keep the receipt. You will want to show it to somebody.") };
	const TCHAR* const ZwirnByeLines[] = {
		TEXT("Adieu! Tell nobody where you have it from!"),
		TEXT("Uf Widerluege. The old things we burn for you.") };

	const TCHAR* const BarberHelloLines[] = {
		TEXT("Salü! Sit down, the last one has just stopped bleeding."),
		TEXT("Salü! No appointment? I can see that."),
		TEXT("Salü Hasan! The usual, or this time something nice?") };
	const TCHAR* const BarberChatLines[] = {
		TEXT("So, and what do you do for work? Ah yes. One can smell it."),
		TEXT("Don't move. The last one moved."),
		TEXT("Your cousin was here too. He cried, but only a little."),
		TEXT("I learned this on sheep. The sheep were happy."),
		TEXT("Holidays already planned? No? Me neither. Kreta.") };
	const TCHAR* const BarberSoldLines[] = {
		TEXT("Voilà. It grows again, don't worry."),
		TEXT("Oh. I mean: ah!"),
		TEXT("That is how footballers wear it. Third league, but still."),
		TEXT("Finished. The ear was like that before.") };
	const TCHAR* const BarberByeLines[] = {
		TEXT("Tschau! Don't look into a mirror for two days!"),
		TEXT("Tschau tschau! Greetings to your mother, she will call anyway.") };
	const TCHAR* const NoTillLines[] = {
		TEXT("There is no cash here! Everybody pays by phone!"),
		TEXT("Take the coins from the coffee box! It's four francs!"),
		TEXT("Please, not the mirror! Seven years of bad luck!") };

	void SayInMirror(AHasanCharacter& Hasan, TArrayView<const TCHAR* const> Lines)
	{
		Hasan.Style->SetSaid(Lines[FMath::RandRange(0, static_cast<int32>(Lines.Num()) - 1)]);
	}
}

AStyleShop* AStyleShop::Put(UWorld* World, const FVector& Ground, float Yaw, EStyleShop NewKind)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStyleShop* Shop = World->SpawnActor<AStyleShop>(AStyleShop::StaticClass(), Ground, FRotator(0.0, Yaw, 0.0), Params);
	if (Shop)
	{
		Shop->Kind = NewKind;
		Shop->Furnish();
	}
	return Shop;
}

void AStyleShop::Furnish()
{
	AddWall(FVector(165.0, -352.0, 49.0), FVector(37.0, 80.0, 49.0)); // the counter
	if (Kind == EStyleShop::Clothes)
	{
		AutoModels::Build(Place, AutoData_ClothesShop::Model);
		SignLamp->SetLightColor(FLinearColor(1.f, 0.86f, 0.6f));
		AddWall(FVector(-20.0, -70.0, 45.0), FVector(92.0, 49.0, 45.0));
		AddWall(FVector(-15.0, 120.0, 71.0), FVector(105.0, 24.0, 71.0));
		AddWall(FVector(-40.0, -HalfY + 32.0, 90.0), FVector(152.0, 28.0, 90.0));
		AddWall(FVector(-90.0, HalfY - 32.0, 105.0), FVector(270.0, 28.0, 105.0));
		AddWall(FVector(Back + 17.0, 150.0, 90.0), FVector(17.0, 165.0, 90.0));
		AddWall(FVector(60.0, 235.0, 95.0), FVector(24.0, 24.0, 95.0));
		AddWall(FVector(Back + 50.0, -366.0, 105.0), FVector(52.0, 74.0, 105.0));
		AddWall(FVector(Front - 38.0, -22.0, 90.0), FVector(36.0, 144.0, 90.0));
	}
	else
	{
		AutoModels::Build(Place, AutoData_BarberShop::Model);
		SignLamp->SetLightColor(FLinearColor(1.f, 0.94f, 0.86f));
		for (const double Side : { -200.0, 40.0 })
		{
			AddWall(FVector(-245.0, Side, 55.0), FVector(40.0, 32.0, 55.0));
			AddWall(FVector(Back + 21.0, Side, 58.0), FVector(21.0, 64.0, 58.0));
		}
		AddWall(FVector(-20.0, HalfY - 36.0, 48.0), FVector(145.0, 36.0, 48.0));
		AddWall(FVector(10.0, 300.0, 20.0), FVector(55.0, 27.0, 20.0));
	}

	const TWeakObjectPtr<AStyleShop> Self(this);
	FUsePlace Mirror;
	Mirror.Owner = this;
	Mirror.GetHint = [Self](const AHasanCharacter& Hasan) { return Self.IsValid() ? Self->FindHint(Hasan) : FString(); };
	Mirror.Use = [Self](AHasanCharacter& Hasan) { return Self.IsValid() && Self->Use(Hasan); };
	UsePlaces::Add(Mirror);
}

void AStyleShop::Greet()
{
	SayOne(Kind == EStyleShop::Clothes ? MakeArrayView(ZwirnHelloLines) : MakeArrayView(BarberHelloLines));
}

void AStyleShop::SendBack()
{
	if (HasClerk())
	{
		const FVector Till = ToWorld(FVector(StylistSpot.X - 300.0, StylistSpot.Y + 120.0, 120.0));
		Clerk->Stay(&Till);
	}
}

void AStyleShop::Live(AHasanCharacter& Hasan, float DeltaSeconds)
{
	static const int32 Sellers[] = { PersonModels::Manager, PersonModels::Office };
	static const int32 Barbers[] = { PersonModels::Casual, PersonModels::Gym };
	if (UpdateClerk(Hasan, Kind == EStyleShop::Clothes ? MakeArrayView(Sellers) : MakeArrayView(Barbers), StylistSpot, 180.f, /*GunSlot*/ 0, true))
	{
		SendBack();
	}
	if (bBusy)
	{
		UpdateMirror(Hasan, DeltaSeconds);
		return;
	}
	if (!HasClerk())
	{
		return;
	}
	// ---- There is nothing to rob here, but nobody knows that before ----
	const bool bAimed = IsAimedAt(Hasan);
	if (bAimed != bThreatened)
	{
		bThreatened = bAimed;
		Clerk->Play(bAimed ? EPersonAct::HandsUp : EPersonAct::None);
	}
	if (bAimed && LinePause <= 0.f)
	{
		SayOne(NoTillLines);
	}
	// The barber goes back behind the counter
	if (Kind == EStyleShop::Barber && Clerk->IsThere() && !bAimed)
	{
		const FVector Local = ToLocal(Clerk->GetActorLocation());
		if (FVector2D::Distance(FVector2D(Local), FVector2D(StylistSpot)) < 60.0)
		{
			SendBack();
		}
		else if (Local.X < 0.0)
		{
			Clerk->WalkTo({ ToWorld(FVector(90.0, -215.0, 0.0)), ToWorld(FVector(242.0, -225.0, 0.0)), ToWorld(StylistSpot) }, 130.f);
		}
	}
}

FString AStyleShop::FindHint(const AHasanCharacter& Hasan) const
{
	const FVector Local = ToLocal(Hasan.GetActorLocation());
	const bool bFree = !Missions.IsValid() || !Missions->IsInScene();
	if (bBusy || !bFree || !HasClerk() || bThreatened || !IsInside(Local) || Hasan.GetDownTime() >= 0.f)
	{
		return FString();
	}
	const FVector Spot = Kind == EStyleShop::Clothes ? TryOnSpot : ChairSpot;
	if (FVector2D::Distance(FVector2D(Local), FVector2D(Spot)) > 125.0)
	{
		return FString();
	}
	return Kind == EStyleShop::Clothes ? FString(TEXT("E / D-pad right: try something on")) : FString(TEXT("E / D-pad right: sit down"));
}

bool AStyleShop::Use(AHasanCharacter& Hasan)
{
	if (Hasan.Style->IsOpen() || FindHint(Hasan).IsEmpty())
	{
		return false;
	}
	const float ToMirror = static_cast<float>(GetActorRotation().Yaw) + 180.f;
	if (Kind == EStyleShop::Clothes)
	{
		Hasan.Style->Open(EStyleRoom::Shop, ToWorld(TryOnSpot), ToMirror, TryOnFar, TEXT("Modehaus Zwirn"));
	}
	else
	{
		Hasan.Style->Open(EStyleRoom::Barber, ToWorld(ChairSpot), ToMirror, ChairFar, TEXT("Coiffeur Chopf ab"));
		Hasan.Style->LeaveTo(ToWorld(BesideChair), static_cast<float>(GetActorRotation().Yaw));
		const FVector Head = ToWorld(ChairSpot + FVector(0.0, 0.0, 115.0));
		Clerk->PutAt(ToWorld(BehindChair), ToMirror);
		Clerk->Stay(&Head);
		Clerk->Play(EPersonAct::Fiddle);
	}
	bBusy = true;
	SeenBought = Hasan.Style->GetNumBought();
	ChatPause = 5.f;
	return true;
}

void AStyleShop::UpdateMirror(AHasanCharacter& Hasan, float DeltaSeconds)
{
	const bool bClothes = Kind == EStyleShop::Clothes;
	if (!Hasan.Style->IsOpen())
	{
		bBusy = false;
		if (HasClerk())
		{
			Clerk->Play(EPersonAct::None);
			if (Hasan.Style->GetPaid() > 0)
			{
				SayOne(bClothes ? MakeArrayView(ZwirnByeLines) : MakeArrayView(BarberByeLines));
			}
		}
		return;
	}
	if (!HasClerk())
	{
		Hasan.Style->Close();
		return;
	}
	ChatPause -= DeltaSeconds;
	if (Hasan.Style->GetNumBought() != SeenBought)
	{
		SeenBought = Hasan.Style->GetNumBought();
		SayInMirror(Hasan, bClothes ? MakeArrayView(ZwirnSoldLines) : MakeArrayView(BarberSoldLines));
		ChatPause = 12.f;
	}
	else if (ChatPause <= 0.f)
	{
		SayInMirror(Hasan, bClothes ? MakeArrayView(ZwirnChatLines) : MakeArrayView(BarberChatLines));
		ChatPause = FMath::FRandRange(13.f, 20.f);
	}
	if (!bClothes)
	{
		Clerk->LookTo(ToWorld(ChairSpot + FVector(0.0, 0.0, 118.0)), 0.5f);
	}
}
