// Grand Theft Automechatroniker

#include "HasanHome.h"
#include "AutoMaterials.h"
#include "AutoModel.h"
#include "AutoSave.h"
#include "CrashEffects.h"
#include "GameClock.h"
#include "GunSounds.h"
#include "HasanBodyComponent.h"
#include "HasanCharacter.h"
#include "HasanHealth.h"
#include "HasanInstinct.h"
#include "HasanStyle.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "LootBag.h"
#include "Mission.h"
#include "MissionCast.h"
#include "PersonActing.h"
#include "PersonModels.h"
#include "Police.h"
#include "Tiefgarage.h"
#include "UsePlace.h"
#include "WaterSound.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

/** One piece of furniture. Places as in ATiefgarage: X out through the gate, Y to the right */
struct FFurniture
{
	/** Where he stands to use it, and how far away he may be */
	FVector2D Spot;
	double Reach;
	const TCHAR* Hint;
	void (AHasanHome::*Use)();

	static const FFurniture Pieces[4];
};

const FFurniture FFurniture::Pieces[4] = {
	{ FVector2D(-650.0, 655.0), 95.0, TEXT("sit down"), &AHasanHome::SitDown },
	{ FVector2D(-795.0, 735.0), 75.0, TEXT("look into the fridge"), &AHasanHome::OpenFridge },
	{ FVector2D(-800.0, 545.0), 85.0, TEXT("take a shower"), &AHasanHome::Shower },
	{ FVector2D(-465.0, 690.0), 80.0, TEXT("change clothes"), &AHasanHome::ChangeClothes } };

namespace
{
	/** The seats of the sofa: where the feet are below the hips, and the height of the cushions */
	const FVector HomeSeatHasan(-592.0, 733.0, 0.0);
	const FVector HomeSeatKevin(-712.0, 733.0, 0.0);
	const FVector HomeBed(-646.0, 727.0, 45.0);
	const FVector HomeHose(-858.0, 556.0, 196.0);
	/** Kevin comes and goes while Hasan is further away than this */
	constexpr double HomeAway = 4500.0;
	constexpr float KevinChance = 0.35f;
	constexpr int32 HomeWaterQuads = 90;

	const FTalkLine HomeAloneLines[][1] = {
		{ { ESpeaker::Hasan, TEXT("Twelve square metres of heaven. Eleven, if you count the puddle.") } },
		{ { ESpeaker::Hasan, TEXT("The back seat of a Göppel. Heated once. In 1998.") } },
		{ { ESpeaker::Hasan, TEXT("No rent, no heating, no window. Frau Hufschmid calls it \"bay 13\". I call it home.") } },
		{ { ESpeaker::Hasan, TEXT("Luka drew that car on the wall. Four wheels, two exhausts. The boy has talent.") } } };

	const FTalkLine HomeHelloLines[][2] = {
		{ { ESpeaker::Kevin, TEXT("Brüetsch! Your lock is a joke. I replaced it with a better joke.") }, { ESpeaker::Hasan, TEXT("There is no lock, Kevin. There is no door.") } },
		{ { ESpeaker::Kevin, TEXT("I ate the pizza. Before you say something: it was me or the mould.") }, { ESpeaker::Hasan, TEXT("The mould paid rent.") } },
		{ { ESpeaker::Kevin, TEXT("Don't ask why I'm here. Also, if somebody asks, I've been here since Tuesday.") }, { ESpeaker::Hasan, TEXT("What happened on Tuesday?") } },
		{ { ESpeaker::Kevin, TEXT("Heidi threw me out of the caravan. The goat, bro. My own goat.") }, { ESpeaker::Hasan, TEXT("She pays more attention to the house rules than you.") } } };

	const FTalkLine HomeKevinTalks[][4] = {
		{ { ESpeaker::Kevin, TEXT("Do you ever think about space, Brüetsch?") },
			{ ESpeaker::Hasan, TEXT("I think about parking space.") },
			{ ESpeaker::Kevin, TEXT("Same thing. Endless, dark, and somebody in Zürich charges four francs an hour for it.") },
			{ ESpeaker::Hasan, TEXT("...That's the smartest thing you've ever said.") } },
		{ { ESpeaker::Kevin, TEXT("I invented something. A weed burner, but for the inside of the oven.") },
			{ ESpeaker::Hasan, TEXT("That's an oven, Kevin. You invented the oven.") },
			{ ESpeaker::Kevin, TEXT("And nobody told me it was taken?!") },
			{ ESpeaker::Hasan, TEXT("Four thousand years ago.") } },
		{ { ESpeaker::Kevin, TEXT("If we ever get caught, I say it was your idea.") },
			{ ESpeaker::Hasan, TEXT("It's always your idea.") },
			{ ESpeaker::Kevin, TEXT("Yes, but I have a record. You have cheeks. Judges like cheeks.") },
			{ ESpeaker::Hasan, TEXT("Leave my cheeks out of this.") } },
		{ { ESpeaker::Kevin, TEXT("My follower number 213 wrote me. He wants to know where you live.") },
			{ ESpeaker::Hasan, TEXT("What did you write?") },
			{ ESpeaker::Kevin, TEXT("\"In a garage, below an old witch, second bay from the back.\" No address. I'm not stupid.") },
			{ ESpeaker::Hasan, TEXT("I need new friends.") } } };

	const FTalkLine HomeSnoreLines[][2] = {
		{ { ESpeaker::Hasan, TEXT("Chrrr... no, Frau Hufschmid... that is not my bicycle...") }, { ESpeaker::Hasan, TEXT("Chrrrrr...") } },
		{ { ESpeaker::Hasan, TEXT("Chrrr... Mama, I did eat...") }, { ESpeaker::Hasan, TEXT("...twice... chrrrrr...") } },
		{ { ESpeaker::Hasan, TEXT("Chrrr... thirteen millimetres... it was thirteen...") }, { ESpeaker::Hasan, TEXT("Chrrrrr...") } } };

	const FTalkLine HomeMorningLines[][1] = {
		{ { ESpeaker::Hasan, TEXT("My back. Göppel seats are for driving, not for dreaming.") } },
		{ { ESpeaker::Hasan, TEXT("Good morning, neon light. Good morning, puddle.") } },
		{ { ESpeaker::Hasan, TEXT("I dreamt that I passed the LAP. Then I dreamt of the bill for it.") } } };

	const FTalkLine HomeBagLines[][1] = {
		{ { ESpeaker::Hasan, TEXT("A bag full of other people's problems.") } },
		{ { ESpeaker::Hasan, TEXT("First the shoes off. Then crime.") } } };
	const FTalkLine HomeCountLines[][3] = {
		{ { ESpeaker::Hasan, TEXT("Twenty, forty, sixty... why does everything smell of cervelat?") },
			{ ESpeaker::Hasan, TEXT("Some of the numbers are in a row. That's bad. That's what they look for on TV.") },
			{ ESpeaker::Hasan, TEXT("Edi could swap them. Edi also takes a quarter. Everybody is a bank these days.") } },
		{ { ESpeaker::Hasan, TEXT("Hundred, two hundred, a receipt for washing powder, three hundred...") },
			{ ESpeaker::Hasan, TEXT("New notes. Too new. Somebody has written these down.") },
			{ ESpeaker::Hasan, TEXT("The apprentice's wage for half a year. In a sports bag. I should have learned this at school.") } } };

	// ---- The same in the flats, from cheap to expensive ----
	const FTalkLine FlatAloneLines[][2][1] = {
		{ { { ESpeaker::Hasan, TEXT("One room, one tap, one neighbour who counts how often I flush. Mine. All of it mine.") } },
			{ { ESpeaker::Hasan, TEXT("The damp spot on the ceiling looks like the canton of Aargau. It even smells like it.") } } },
		{ { { ESpeaker::Hasan, TEXT("A floor made of wood. A window with a view. Mama is going to cry.") } },
			{ { ESpeaker::Hasan, TEXT("Two and a half rooms. The half one is the shower.") } } },
		{ { { ESpeaker::Hasan, TEXT("From here you can see people who have never been under a car.") } },
			{ { ESpeaker::Hasan, TEXT("The picture was in the price. Luka could paint that. Luka DID paint that, I think.") } } } };

	const FTalkLine FlatMorningLines[][2][1] = {
		{ { { ESpeaker::Hasan, TEXT("Somebody has knocked on the wall all night. I was the one who snored.") } },
			{ { ESpeaker::Hasan, TEXT("The radiator came on at four. In a way that one could hear in Dietikon.") } } },
		{ { { ESpeaker::Hasan, TEXT("I slept like a normal person. Suspicious.") } },
			{ { ESpeaker::Hasan, TEXT("No neon light, no puddle. What do I complain about now?") } } },
		{ { { ESpeaker::Hasan, TEXT("The sun comes up over the lake, and the neighbours' lawyers wake up too.") } },
			{ { ESpeaker::Hasan, TEXT("Silk. I'm sweating on silk. This is what the rich call a problem.") } } } };

	const FTalkLine FlatFridgeLines[][1] = {
		{ { ESpeaker::Hasan, TEXT("Half a pizza, three energy drinks. And cheese that was already here.") } },
		{ { ESpeaker::Hasan, TEXT("There's a drawer for vegetables. I keep the energy drinks in it.") } },
		{ { ESpeaker::Hasan, TEXT("The fridge asked me how I feel. It's the fridge. It should be cold, that's all.") } } };

	const FTalkLine FlatShowerLines[][2] = {
		{ { ESpeaker::Hasan, TEXT("Lukewarm! That's twice as warm as at home!") }, { ESpeaker::Hasan, TEXT("The clothes stay on. The laundry room is Frau Keller's until 2031.") } },
		{ { ESpeaker::Hasan, TEXT("WARM water! Out of the WALL!") }, { ESpeaker::Hasan, TEXT("The clothes stay on. Two birds, one shower.") } },
		{ { ESpeaker::Hasan, TEXT("It rains from the ceiling. They pay extra for rain. We have rain for nothing.") }, { ESpeaker::Hasan, TEXT("The clothes stay on. I don't trust that window.") } } };

	const FTalkLine HomeFridgeLines[] = { { ESpeaker::Hasan, TEXT("Half a pizza, three energy drinks, and Kevin's \"special\" jar. Nobody opens the jar.") } };
	const FTalkLine HomePizzaLines[] = { { ESpeaker::Hasan, TEXT("Cold pizza. The breakfast of people with two jobs and no contract.") } };
	const FTalkLine HomeDrinkLines[] = { { ESpeaker::Hasan, TEXT("Tastes like battery acid with raspberry. I should know, I've had both.") } };
	const FTalkLine HomeShowerLines[] = {
		{ ESpeaker::Hasan, TEXT("Cold! COLD! Gopferdammi, who turned off the... there is no warm water. There has never been warm water.") },
		{ ESpeaker::Hasan, TEXT("The clothes stay on. That's not lazy. That's two machines of laundry.") } };

	double HomeDice(int32 Drop, int32 Which)
	{
		return FMath::Frac(FMath::Abs(FMath::Sin(Drop * 12.9898 + Which * 78.233) * 43758.5453));
	}

	template <int32 Num>
	void HomeSay(FSceneShot& Shot, const TCHAR* Voice, const FTalkLine (&Lines)[Num])
	{
		Shot.Voice = Voice;
		Shot.Lines = TArray<FTalkLine>(Lines, Num);
	}

	/** One of several, by turns. The recordings are called HomeKevin1_01 and so on */
	template <int32 Count, int32 Num>
	void HomeSayOne(FSceneShot& Shot, const TCHAR* Voice, const FTalkLine (&Lines)[Count][Num], int32 Which)
	{
		HomeSay(Shot, *FString::Printf(TEXT("%s%d"), Voice, Which % Count + 1), Lines[Which % Count]);
	}

	template <int32 Count, int32 Num>
	void HomeStartOne(FMissionTalk& Talk, const TCHAR* Voice, const FTalkLine (&Lines)[Count][Num], int32 Which)
	{
		Talk.Start(*FString::Printf(TEXT("%s%d"), Voice, Which % Count + 1), Lines[Which % Count]);
	}
}

AHasanHome::AHasanHome()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	const auto MakeMesh = [this](const TCHAR* Name)
	{
		UProceduralMeshComponent* Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(Name);
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetVisibility(false);
		return Mesh;
	};
	Water = MakeMesh(TEXT("Water"));
	Water->SetCastShadow(false);
	Food = MakeMesh(TEXT("Food"));
	WaterSound = CreateDefaultSubobject<UWaterSoundComponent>(TEXT("WaterSound"));
}

AHasanHome* AHasanHome::Put(ATiefgarage* InGarage)
{
	if (!InGarage)
	{
		return nullptr;
	}
	return Put(InGarage->GetWorld(), InGarage->GetActorTransform(), INDEX_NONE);
}

AHasanHome* AHasanHome::Put(UWorld* World, const FTransform& NewRoom, int32 NewLevel)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AHasanHome* Home = World ? World->SpawnActor<AHasanHome>(AHasanHome::StaticClass(), NewRoom.TransformPosition(HomeHose), NewRoom.Rotator(), Params) : nullptr;
	if (Home)
	{
		Home->Room = NewRoom;
		Home->bReady = true;
		Home->Level = FMath::Min(NewLevel, static_cast<int32>(UE_ARRAY_COUNT(FlatAloneLines)) - 1);
	}
	return Home;
}

AHasanHome* AHasanHome::Find(const UWorld* World)
{
	for (TActorIterator<AHasanHome> It(World); It; ++It)
	{
		if (It->Level < 0)
		{
			return *It;
		}
	}
	return nullptr;
}

void AHasanHome::BeginPlay()
{
	Super::BeginPlay();

	// ---- The water: always the same few quads, moved every frame ----
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<int32> Triangles;
	Positions.Init(FVector::ZeroVector, HomeWaterQuads * 4);
	Normals.Init(FVector(0.0, 0.0, 1.0), HomeWaterQuads * 4);
	for (int32 Quad = 0; Quad < HomeWaterQuads; ++Quad)
	{
		for (const FVector2D& Corner : { FVector2D(0.0, 0.0), FVector2D(1.0, 0.0), FVector2D(1.0, 1.0), FVector2D(0.0, 1.0) })
		{
			UVs.Add(Corner);
		}
		for (const int32 Step : { 0, 1, 2, 0, 2, 3 })
		{
			Triangles.Add(Quad * 4 + Step);
		}
	}
	Water->CreateMeshSection(0, Positions, Triangles, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
	if (UMaterialInterface* Puff = AutoMaterials::SoftPuff())
	{
		WaterLook = UMaterialInstanceDynamic::Create(Puff, this);
		WaterLook->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.60f, 0.68f, 0.73f, 0.55f));
		WaterLook->SetScalarParameterValue(TEXT("Soft"), 2.f);
		Water->SetMaterial(0, WaterLook);
	}

	const TWeakObjectPtr<AHasanHome> Self(this);
	FUsePlace Furniture;
	Furniture.Owner = this;
	Furniture.GetHint = [Self](const AHasanCharacter& Hasan)
	{
		const FFurniture* Piece = Self.IsValid() ? Self->FindPiece(Hasan) : nullptr;
		if (!Piece)
		{
			return FString();
		}
		const APolice* Police = APolice::Find(Self->GetWorld());
		return Police && Police->GetStars() > 0 ? FString(TEXT("Not now: first get rid of the police")) : FString::Printf(TEXT("E / D-pad right: %s"), Piece->Hint);
	};
	Furniture.Use = [Self](AHasanCharacter& Hasan)
	{
		const FFurniture* Piece = Self.IsValid() ? Self->FindPiece(Hasan) : nullptr;
		const APolice* Police = Piece ? APolice::Find(Self->GetWorld()) : nullptr;
		if (!Piece || (Police && Police->GetStars() > 0))
		{
			return false;
		}
		(Self.Get()->*Piece->Use)();
		return true;
	};
	UsePlaces::Add(Furniture);

}

// ---------------------------------------------------------------------------------------------
// Where everything is
// ---------------------------------------------------------------------------------------------

FVector AHasanHome::At(double X, double Y, double Z) const
{
	return Room.TransformPosition(FVector(X, Y, Z));
}

float AHasanHome::GetYaw(float Local) const
{
	return static_cast<float>(GetActorRotation().Yaw) + Local;
}

const FFurniture* AHasanHome::FindPiece(const AHasanCharacter& Hasan) const
{
	if (!bReady || !Missions.IsValid() || Missions->GetPhase() != EMissionPhase::Free || Missions->IsInScene() || Hasan.GetDownTime() >= 0.f)
	{
		return nullptr;
	}
	const FVector Here = Room.InverseTransformPosition(Hasan.GetActorLocation());
	const FFurniture* Best = nullptr;
	double Nearest = 1.0;
	for (const FFurniture& Piece : FFurniture::Pieces)
	{
		// Only the clothes have another place in the flats: in the wardrobe
		const bool bWardrobe = Level >= 0 && Piece.Use == &AHasanHome::ChangeClothes;
		const double Far = FVector2D::Distance(FVector2D(Here), bWardrobe ? FVector2D(-365.0, 590.0) : Piece.Spot) / Piece.Reach;
		if (Far < Nearest && Here.Z > 0.0 && Here.Z < 200.0)
		{
			Nearest = Far;
			Best = &Piece;
		}
	}
	return Best;
}

void AHasanHome::Place(const FVector& Local, float LocalYaw)
{
	AHasanCharacter* Hasan = Missions.IsValid() ? Missions->GetHasan() : nullptr;
	if (Hasan)
	{
		Missions->PutHasan(At(Local.X, Local.Y, Local.Z), GetYaw(LocalYaw));
		Hasan->SetActorLocation(At(Local.X, Local.Y, Local.Z + 92.0), false, nullptr, ETeleportType::TeleportPhysics);
		Hasan->GetCharacterMovement()->DisableMovement();
	}
}

void AHasanHome::StandUp(const FVector& Local, float LocalYaw)
{
	AHasanCharacter* Hasan = Missions.IsValid() ? Missions->GetHasan() : nullptr;
	if (Hasan)
	{
		Hasan->ActOut(EPersonAct::None);
		Hasan->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		Missions->PutHasan(At(Local.X, Local.Y, Local.Z), GetYaw(LocalYaw));
	}
	Food->SetVisibility(false);
}

void AHasanHome::Play(FMissionScene&& Scene)
{
	bSleeps = false;
	Missions->PlayScene(MoveTemp(Scene));
}

// ---------------------------------------------------------------------------------------------
// The sofa
// ---------------------------------------------------------------------------------------------

int32 AHasanHome::GetWakingHour(double Now)
{
	return Now >= 19.0 || Now < 4.0 ? 7 : FMath::FloorToInt32(Now + 6.0) % 24;
}

void AHasanHome::SitDown()
{
	FMissionScene Scene;
	Scene.Name = TEXT("HomeSofa");
	Scene.Begin = [this]()
	{
		Place(HomeSeatHasan, -90.f);
	};
	FSceneShot Sits;
	Sits.From = At(-505.0, 430.0, 135.0);
	Sits.To = At(-535.0, 460.0, 128.0);
	Sits.Look = Sits.LookTo = At(-650.0, 735.0, 78.0);
	Sits.FieldOfView = 44.f;
	Sits.Seconds = 1.2f;
	Sits.Begin = [this]()
	{
		Missions->GetHasan()->ActOut(EPersonAct::Lounge);
	};
	const bool bGuest = Kevin.IsValid() && Kevin->IsUpright();
	const bool bMoney = Missions->GetHasan()->Bag->GetValue() > 0;
	if (bMoney)
	{
		HomeSayOne(Sits, TEXT("HomeBag"), HomeBagLines, Topic++);
	}
	else if (bGuest)
	{
		HomeSayOne(Sits, TEXT("HomeKevin"), HomeKevinTalks, Topic++);
	}
	else
	{
		if (Level >= 0)
		{
			HomeSayOne(Sits, *FString::Printf(TEXT("Flat%dAlone"), Level), FlatAloneLines[Level], Topic++);
		}
		else
		{
			HomeSayOne(Sits, TEXT("HomeAlone"), HomeAloneLines, Topic++);
		}
	}
	Sits.Options[0] = FString::Printf(TEXT("Sleep until %02d:00 (saves the game)"), GetWakingHour(GameClock::GetHour(GetWorld())));
	Sits.Options[1] = bMoney ? TEXT("Count the money in the bag") : TEXT("Get up");
	Sits.Chosen = [this, bMoney](int32 Choice)
	{
		if (Choice == 0)
		{
			Sleep();
		}
		else if (bMoney)
		{
			CountMoney();
		}
	};
	Scene.Shots.Add(Sits);
	Scene.End = [this]()
	{
		StandUp(FVector(-640.0, 655.0, 0.0), -90.f);
		if (!bSleeps)
		{
			return;
		}
		GameClock::SetHour(GetWorld(), GetWakingHour(GameClock::GetHour(GetWorld())));
		Missions->GetHasan()->Health->Heal();
		if (OnMorning)
		{
			OnMorning();
		}
		AutoSaves::Save(GetWorld(), /*bAuto*/ false);
		if (Level >= 0)
		{
			HomeStartOne(Missions->Talk, *FString::Printf(TEXT("Flat%dMorning"), Level), FlatMorningLines[Level], Topic);
		}
		else
		{
			HomeStartOne(Missions->Talk, TEXT("HomeMorning"), HomeMorningLines, Topic);
		}
	};
	Play(MoveTemp(Scene));
}

void AHasanHome::CountMoney()
{
	FSceneShot Counts;
	Counts.From = At(-520.0, 640.0, 122.0);
	Counts.To = At(-530.0, 655.0, 116.0);
	Counts.Look = Counts.LookTo = At(-604.0, 738.0, 78.0);
	Counts.FieldOfView = 48.f;
	Counts.Seconds = 2.f;
	HomeSayOne(Counts, TEXT("HomeCount"), HomeCountLines, Topic);
	Counts.Begin = [this]()
	{
		AHasanCharacter& Hasan = *Missions->GetHasan();
		Hasan.ActOut(EPersonAct::Fiddle);
		const int32 Francs = Hasan.Bag->GetValue();
		const int32 Marked = Hasan.Bag->GetMarked();
		Hasan.Bag->Clear();
		Hasan.Wallet->AddCash(Francs);
		Hasan.Wallet->SetMarkedCash(Hasan.Wallet->GetMarkedCash() + Marked);
		Hasan.Weapons->Say(*FString::Printf(TEXT("%s in his pocket, about %s of it with numbers that somebody knows"),
			*UHasanWalletComponent::ToText(Francs), *UHasanWalletComponent::ToText(50 * ((Marked + 25) / 50))));
	};
	Missions->AddShots({ Counts });
}

void AHasanHome::Sleep()
{
	bSleeps = true;
	FSceneShot Lies;
	Lies.From = At(-470.0, 560.0, 165.0);
	Lies.To = At(-500.0, 590.0, 150.0);
	Lies.Look = Lies.LookTo = At(-655.0, 730.0, 52.0);
	Lies.FieldOfView = 46.f;
	Lies.Seconds = 4.f;
	HomeSayOne(Lies, TEXT("HomeSnore"), HomeSnoreLines, Topic);
	Lies.Begin = [this]()
	{
		// There is only one sofa
		Invite(false);
		Place(HomeBed, 0.f);
		Missions->GetHasan()->ActOut(EPersonAct::Sleep);
	};
	Missions->AddShots({ Lies });
}

// ---------------------------------------------------------------------------------------------
// The fridge
// ---------------------------------------------------------------------------------------------

void AHasanHome::OpenFridge()
{
	FMissionScene Scene;
	Scene.Name = TEXT("HomeFridge");
	Scene.Begin = [this]()
	{
		Place(FVector(-795.0, 738.0, 0.0), 170.f);
	};
	FSceneShot Looks;
	Looks.From = At(-655.0, 505.0, 158.0);
	Looks.To = At(-680.0, 530.0, 155.0);
	Looks.Look = Looks.LookTo = At(-815.0, 745.0, 128.0);
	Looks.FieldOfView = 52.f;
	Looks.Seconds = 1.f;
	if (Level >= 0)
	{
		HomeSay(Looks, *FString::Printf(TEXT("Flat%dFridge"), Level), FlatFridgeLines[Level]);
	}
	else
	{
		HomeSay(Looks, TEXT("HomeFridge"), HomeFridgeLines);
	}
	Looks.Options[0] = TEXT("Cold pizza (health)");
	Looks.Options[1] = TEXT("Energy drink (stamina)");
	Looks.Chosen = [this](int32 Choice)
	{
		Snack(Choice == 1);
	};
	Scene.Shots.Add(Looks);
	Scene.End = [this]()
	{
		StandUp(FVector(-780.0, 715.0, 0.0), -35.f);
	};
	Play(MoveTemp(Scene));
}

void AHasanHome::Snack(bool bDrink)
{
	FSceneShot Eats;
	Eats.From = At(-650.0, 560.0, 150.0);
	Eats.To = At(-668.0, 580.0, 150.0);
	Eats.Look = Eats.LookTo = At(-790.0, 725.0, 146.0);
	Eats.FieldOfView = 42.f;
	Eats.Seconds = 5.f;
	if (bDrink)
	{
		HomeSay(Eats, TEXT("HomeDrink"), HomeDrinkLines);
	}
	else
	{
		HomeSay(Eats, TEXT("HomePizza"), HomePizzaLines);
	}
	Eats.Begin = [this, bDrink]()
	{
		Place(FVector(-790.0, 728.0, 0.0), -50.f);
		AHasanCharacter* Hasan = Missions->GetHasan();
		Hasan->ActOut(EPersonAct::Eat);
		AutoModels::BuildBox(Food, bDrink ? FVector(2.7, 2.7, 6.5) : FVector(8.0, 5.0, 0.8), bDrink ? FLinearColor(0.02f, 0.16f, 0.42f) : FLinearColor(0.55f, 0.24f, 0.06f));
		Food->SetVisibility(true);
		UHasanHealthComponent& Health = *Hasan->Health;
		if (bDrink)
		{
			Health.UseStamina(-100.f);
			Hasan->Instinct->Fill();
		}
		else
		{
			Health.Restore(100.f * Health.GetPart() + 60.f, 100.f * Health.GetVest());
		}
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, Hasan->GetActorLocation(), 0.4f);
	};
	Missions->AddShots({ Eats });
}

// ---------------------------------------------------------------------------------------------
// The shower
// ---------------------------------------------------------------------------------------------

void AHasanHome::Shower()
{
	FMissionScene Scene;
	Scene.Name = TEXT("HomeShower");
	Scene.Begin = [this]()
	{
		Place(FVector(-860.0, 554.0, 9.0), -75.f);
		bShowers = true;
		WaterAge = 0.f;
	};
	FSceneShot Washes;
	Washes.From = At(-835.0, 285.0, 150.0);
	Washes.To = At(-848.0, 325.0, 146.0);
	Washes.Look = Washes.LookTo = At(-858.0, 556.0, 126.0);
	Washes.FieldOfView = 56.f;
	Washes.Seconds = 6.5f;
	if (Level >= 0)
	{
		HomeSay(Washes, *FString::Printf(TEXT("Flat%dShower"), Level), FlatShowerLines[Level]);
	}
	else
	{
		HomeSay(Washes, TEXT("HomeShower"), HomeShowerLines);
	}
	Washes.Begin = [this]()
	{
		Missions->GetHasan()->ActOut(EPersonAct::Wash);
	};
	Scene.Shots.Add(Washes);
	Scene.End = [this]()
	{
		bShowers = false;
		Missions->GetHasan()->Body->Wash();
		StandUp(FVector(-775.0, 530.0, 0.0), -20.f);
	};
	Play(MoveTemp(Scene));
}

void AHasanHome::DrawWater(float DeltaSeconds)
{
	WaterSound->Wanted = bShowers ? 0.32f : 0.f;
	Water->SetVisibility(bShowers);
	if (!bShowers)
	{
		return;
	}
	const float Before = WaterAge;
	WaterAge += DeltaSeconds;
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const FVector Eye = Player && Player->PlayerCameraManager ? GetActorTransform().InverseTransformPosition(Player->PlayerCameraManager->GetCameraLocation()) : FVector(200.0, -200.0, -50.0);
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	Normals.Init(FVector(0.0, 0.0, 1.0), HomeWaterQuads * 4);
	const double Fall = FMath::Clamp(WaterAge * 3.0, 0.0, 1.0);
	for (int32 Quad = 0; Quad < HomeWaterQuads; ++Quad)
	{
		// A cone out of the rose, wider and faster on its way down. Most of it hits his head and runs off his shoulders
		const double Part = FMath::Frac(HomeDice(Quad, 1) + WaterAge * (1.9 + 0.5 * HomeDice(Quad, 2)));
		const double Down = Part * (0.55 + 0.45 * Part);
		const double Angle = UE_TWO_PI * HomeDice(Quad, 3);
		const double Out = 5.0 + (10.0 + 22.0 * HomeDice(Quad, 4)) * FMath::Sqrt(Part);
		const FVector Middle(FMath::Cos(Angle) * Out, FMath::Sin(Angle) * Out, -184.0 * Down * Fall);
		const FVector Across = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), Eye - Middle).GetSafeNormal() * (0.35 + 0.35 * HomeDice(Quad, 5));
		const FVector Along(0.0, 0.0, 4.0 + 13.0 * Part);
		Positions.Append({ Middle - Along - Across, Middle + Along - Across, Middle + Along + Across, Middle - Along + Across });
	}
	Water->UpdateMeshSection(0, Positions, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
	if (FMath::FloorToInt32(WaterAge * 4.f) != FMath::FloorToInt32(Before * 4.f))
	{
		if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
		{
			Effects->AddSmoke(At(HomeHose.X + FMath::FRandRange(-24.0, 24.0), HomeHose.Y + FMath::FRandRange(-24.0, 24.0), 25.0), FVector(0.0, 0.0, 30.0), 0.f);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// The wardrobe
// ---------------------------------------------------------------------------------------------

void AHasanHome::ChangeClothes()
{
	if (Level >= 0)
	{
		Missions->GetHasan()->Style->Open(EStyleRoom::Home, At(-478.0, 700.0, 0.0), GetYaw(0.f), 222.f, TEXT("Wardrobe"));
		return;
	}
	// The mirror hangs on the pillar opposite, between the clothes line and the wall
	Missions->GetHasan()->Style->Open(EStyleRoom::Home, At(-478.0, 690.0, 0.0), GetYaw(-113.f), 235.f, TEXT("Clothes line"));
}

// ---------------------------------------------------------------------------------------------
// Kevin
// ---------------------------------------------------------------------------------------------

void AHasanHome::Invite(bool bKevin)
{
	if (AMate* Old = Kevin.Get())
	{
		Old->Destroy();
	}
	Kevin = nullptr;
	bGreeted = false;
	if (bKevin && Missions.IsValid())
	{
		AMate* Guest = AMate::Make(GetWorld(), PersonModels::Kevin, At(HomeSeatKevin.X, HomeSeatKevin.Y, HomeSeatKevin.Z), GetYaw(-90.f));
		if (Guest)
		{
			Guest->SitAt(At(HomeSeatKevin.X, HomeSeatKevin.Y, HomeSeatKevin.Z), GetYaw(-90.f));
			Missions->Talk.SetActor(ESpeaker::Kevin, Guest);
			Kevin = Guest;
		}
	}
}

void AHasanHome::UpdateGuest(const AHasanCharacter& Hasan)
{
	const double Far = FVector::Dist(Hasan.GetActorLocation(), At(-650.0, 650.0, 90.0));
	const bool bFree = Missions->GetPhase() == EMissionPhase::Free;
	if (Kevin.IsValid() && (!bFree || Far > HomeAway * 1.15))
	{
		Invite(false);
	}
	if (Far > HomeAway)
	{
		bDecided = false;
		return;
	}
	if (!bDecided && bFree)
	{
		bDecided = true;
		if (FMath::FRand() < KevinChance)
		{
			Invite(true);
		}
	}
	AMate* Guest = Kevin.Get();
	if (Guest && !Guest->IsUpright())
	{
		Guest->Play(EPersonAct::None); // whoever has been thrown off the sofa does not sit in the air
	}
	else if (Guest && !bGreeted && Far < 650.0 && !Missions->IsInScene() && !Missions->Talk.IsBusy())
	{
		bGreeted = true;
		HomeStartOne(Missions->Talk, TEXT("HomeHello"), HomeHelloLines, Topic++);
	}
}

void AHasanHome::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!Missions.IsValid())
	{
		Missions = AMissions::Find(GetWorld());
		if (!Missions.IsValid())
		{
			return;
		}
	}
	const AHasanCharacter* Hasan = Missions->GetHasan();
	if (!Hasan || !bReady)
	{
		return;
	}
	UpdateGuest(*Hasan);
	DrawWater(DeltaSeconds);
	if (Food->IsVisible())
	{
		// The can stands in his hand, the slice lies on it. At his mouth both of them tip over
		const FVector Palm = Hasan->Body->GetRightPalm();
		const double Up = FPersonActing::GetMouthPart(Hasan->Body->Acting->GetActTime());
		Food->SetWorldLocationAndRotation(Palm + FVector(0.0, 0.0, 3.0), FRotator(48.0 * Up, Hasan->GetActorRotation().Yaw + 41.0 * Up, 0.0));
	}
}
