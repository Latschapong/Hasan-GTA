// Grand Theft Automechatroniker

#include "TsueriLive.h"
#include "Automechatroniker.h"
#include "Citizen.h"
#include "HasanCharacter.h"
#include "HasanPhone.h"
#include "Police.h"
#include "StreetPeople.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"

namespace
{
	constexpr int32 LivePictureWide = 384;
	constexpr int32 LivePictureHigh = 288;
	/** Pictures in one clip, and how many posts are kept */
	constexpr int32 ClipPictures = 8;
	constexpr int32 MostPosts = 8;
	/** The same kind again only after so many seconds */
	constexpr float DeedPause = 75.f;
	constexpr float StreamPicturePause = 0.16f;
	constexpr int32 ChatLines = 6;
	/** A stream without Hasan in it is boring after so many seconds */
	constexpr float LiveLostLength = 7.f;

	int32 AnyNumber(int32 Num)
	{
		return FMath::RandRange(0, Num - 1);
	}
}

int32 FLivePost::GetLikes() const
{
	return FMath::RoundToInt32(MostLikes * (1.f - FMath::Exp(-FMath::Max(0.f, Age) / 70.f)));
}

int32 FLivePost::GetNumComments() const
{
	return FMath::Clamp(FMath::FloorToInt32(1.f + Age / 9.f), 0, Comments.Num());
}

UTsueriLiveComponent::UTsueriLiveComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	for (int32 Deed = 0; Deed < PhoneLines::NumDeeds; ++Deed)
	{
		DeedTimes[Deed] = -1000.f;
		LastText[Deed] = -1;
	}
}

void UTsueriLiveComponent::BeginPlay()
{
	Super::BeginPlay();

	Eye = NewObject<USceneCaptureComponent2D>(GetOwner());
	Eye->bCaptureEveryFrame = false;
	Eye->bCaptureOnMovement = false;
	Eye->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Eye->PostProcessSettings.bOverride_MotionBlurAmount = true;
	Eye->PostProcessSettings.MotionBlurAmount = 0.f;
	Eye->RegisterComponent();

	// What people write about when nobody shoots
	Note(EDeed::Nothing, FVector::ZeroVector);
	Note(EDeed::Nothing, FVector::ZeroVector);
	for (int32 Index = 0; Index < Posts.Num(); ++Index)
	{
		Posts[Index].Age = 400.f + 500.f * Index;
	}
	NumNew = 0;
}

AHasanCharacter* UTsueriLiveComponent::GetHasan() const
{
	return Cast<AHasanCharacter>(GetOwner());
}

FString UTsueriLiveComponent::AnyUser() const
{
	const TArrayView<const TCHAR* const> Users = PhoneLines::GetUsers();
	return Users[AnyNumber(Users.Num())];
}

// ---------------------------------------------------------------------------------------------
// Posts
// ---------------------------------------------------------------------------------------------

void UTsueriLiveComponent::Note(EDeed Deed, const FVector& Place)
{
	const int32 Kind = static_cast<int32>(Deed);
	const float Now = GetWorld()->GetTimeSeconds();
	if (ClipTime >= 0.f || (Deed != EDeed::Nothing && Now - DeedTimes[Kind] < DeedPause))
	{
		return; // everybody is still busy with the last one
	}
	ACitizen* Who = Deed == EDeed::Nothing ? nullptr : FindWitness(Place, 220.0, 4500.0);
	if (Deed != EDeed::Nothing && Deed != EDeed::Blast && !Who)
	{
		return; // nobody was there, nothing happened
	}
	DeedTimes[Kind] = Now;

	TArray<const TCHAR*> Texts;
	for (const FLiveLine& Line : PhoneLines::GetPosts())
	{
		if (Line.About == Deed)
		{
			Texts.Add(Line.Text);
		}
	}
	if (Texts.Num() == 0)
	{
		return;
	}
	LastText[Kind] = LastText[Kind] < 0 ? AnyNumber(Texts.Num()) : (LastText[Kind] + 1) % Texts.Num();

	FLivePost Post;
	Post.User = AnyUser();
	Post.Place = UHasanPhoneComponent::FindPlaceName(GetWorld(), Place);
	Post.Text = FString(Texts[LastText[Kind]]).Replace(TEXT("%s"), *Post.Place);
	Post.Hour = UHasanPhoneComponent::GetHourText(GetWorld());
	Post.MostLikes = Deed == EDeed::Nothing ? FMath::RandRange(3, 60) : FMath::RandRange(120, 900) * (Deed >= EDeed::RunOver ? 6 : 1);
	Post.Age = -FMath::FRandRange(12.f, 25.f); // it has to be uploaded first

	// ---- What the others have to say about it: first what fits, then what always fits ----
	TArray<const TCHAR*> Fitting;
	TArray<const TCHAR*> Always;
	for (const FLiveLine& Line : PhoneLines::GetComments())
	{
		if (Line.About == EDeed::Nothing)
		{
			Always.Add(Line.Text);
		}
		else if (Line.About == Deed)
		{
			Fitting.Add(Line.Text);
		}
	}
	const int32 Num = Deed == EDeed::Nothing ? 2 : 5;
	while (Post.Comments.Num() < Num && Fitting.Num() + Always.Num() > 0)
	{
		TArray<const TCHAR*>& From = Fitting.Num() > 0 && Post.Comments.Num() % 2 == 0 ? Fitting : Always;
		const int32 Index = AnyNumber(From.Num());
		Post.Comments.Add({ AnyUser(), From[Index] });
		From.RemoveAt(Index);
	}

	Posts.Insert(MoveTemp(Post), 0);
	if (Posts.Num() > MostPosts)
	{
		Posts.SetNum(MostPosts);
	}
	if (Who)
	{
		Witness = Who;
		ClipTime = 0.f;
		ClipPlace = Place;
		PicturePause = 0.f;
		Shake = FMath::FRandRange(0.f, 100.f);
		Who->Film(3.f);
	}
}

void UTsueriLiveComponent::HurryPosts()
{
	for (FLivePost& Post : Posts)
	{
		Post.Age = FMath::Max(Post.Age, 40.f);
	}
}

int32 UTsueriLiveComponent::CountPosts() const
{
	int32 Num = 0;
	for (const FLivePost& Post : Posts)
	{
		Num += Post.IsOnline() ? 1 : 0;
	}
	return Num;
}

const FLivePost* UTsueriLiveComponent::GetPost(int32 Index) const
{
	for (const FLivePost& Post : Posts)
	{
		if (Post.IsOnline() && Index-- == 0)
		{
			return &Post;
		}
	}
	return nullptr;
}

// ---------------------------------------------------------------------------------------------
// Pictures
// ---------------------------------------------------------------------------------------------

ACitizen* UTsueriLiveComponent::FindWitness(const FVector& Place, double Nearest, double Furthest) const
{
	const AStreetPeople* People = AStreetPeople::Find(GetWorld());
	if (!People)
	{
		return nullptr;
	}
	ACitizen* Best = nullptr;
	double BestValue = 0.0;
	for (const TObjectPtr<ACitizen>& Somebody : People->GetPeople())
	{
		if (!IsValid(Somebody.Get()) || Somebody->IsOfficer() || Somebody->IsFriend() || !Somebody->IsUpright() || Somebody->IsFighting() || Somebody->GetState() == ECitizenState::Held)
		{
			continue;
		}
		const double Far = (Somebody->GetActorLocation() - Place).Size();
		// Who is curious films, even if somebody else stands closer
		const double Value = (Somebody->GetTemper() == ETemper::Nosy ? 1.6 : 1.0) * (Somebody->IsCalm() ? 1.5 : 1.0) / FMath::Max(400.0, Far);
		if (Far > Nearest && Far < Furthest && Value > BestValue && Somebody->Sees(Place))
		{
			Best = Somebody.Get();
			BestValue = Value;
		}
	}
	return Best;
}

UTextureRenderTarget2D* UTsueriLiveComponent::MakeTarget()
{
	UTextureRenderTarget2D* Picture = NewObject<UTextureRenderTarget2D>(this);
	Picture->ClearColor = FLinearColor::Black;
	Picture->InitCustomFormat(LivePictureWide, LivePictureHigh, PF_B8G8R8A8, /*bInForceLinearGamma*/ false);
	Picture->UpdateResourceImmediate(true);
	return Picture;
}

void UTsueriLiveComponent::TakePicture(const ACitizen& Who, const FVector& Target, UTextureRenderTarget2D* Picture)
{
	// The phone in front of the face of whoever films, held by somebody whose heart beats fast
	const FVector Head = Who.GetActorLocation() + FVector(0.0, 0.0, 66.0);
	const FVector Way = (Target - Head).GetSafeNormal();
	const float Time = Shake + GetWorld()->GetTimeSeconds();
	const FRotator Trembling(1.3 * FMath::Sin(Time * 9.1f) + 0.7 * FMath::Sin(Time * 17.f), 1.5 * FMath::Sin(Time * 7.3f + 1.f), 5.0 + 2.0 * FMath::Sin(Time * 3.f));
	Eye->SetWorldLocationAndRotation(Head + Way * 45.0, Way.Rotation() + Trembling);
	// Everybody zooms too much
	Eye->FOVAngle = static_cast<float>(FMath::Clamp(FMath::RadiansToDegrees(2.0 * FMath::Atan2(260.0, FMath::Max(150.0, (Target - Head).Size()))), 14.0, 75.0));
	Eye->HiddenActors.Reset();
	Eye->HiddenActors.Add(const_cast<ACitizen*>(&Who));
	Eye->TextureTarget = Picture;
	Eye->CaptureScene();
	Eye->TextureTarget = nullptr;
}

void UTsueriLiveComponent::UpdateClip(float DeltaTime)
{
	if (ClipTime < 0.f)
	{
		return;
	}
	const AHasanCharacter* Hasan = GetHasan();
	const ACitizen* Who = Witness.Get();
	// Fallen, dead or gone: then the clip ends here
	if (Posts.Num() == 0 || !Who || !Who->IsUpright() || Posts[0].Clip.Num() >= ClipPictures || !Hasan)
	{
		ClipTime = -1.f;
		return;
	}
	ClipTime += DeltaTime;
	PicturePause -= DeltaTime;
	if (PicturePause > 0.f)
	{
		return;
	}
	PicturePause += 1.f / ClipPace;
	// Him and what he has done, if both fit into the picture
	const AStreetPeople* People = AStreetPeople::Find(GetWorld());
	const FVector Him = People ? People->GetHasanPlace() : Hasan->GetActorLocation();
	const FVector Middle = (Him - ClipPlace).Size() < 700.0 ? 0.5 * (Him + ClipPlace) : ClipPlace;
	UTextureRenderTarget2D* Picture = MakeTarget();
	TakePicture(*Who, Middle, Picture);
	Posts[0].Clip.Add(TStrongObjectPtr<UTextureRenderTarget2D>(Picture));
}

// ---------------------------------------------------------------------------------------------
// Live
// ---------------------------------------------------------------------------------------------

void UTsueriLiveComponent::UpdateStream(float DeltaTime)
{
	const AHasanCharacter* Hasan = GetHasan();
	APolice* Police = APolice::Find(GetWorld());
	const AStreetPeople* People = AStreetPeople::Find(GetWorld());
	WatchTime -= DeltaTime;
	if (!Hasan || !Police || !People || Police->GetStars() < StreamStars || Hasan->GetDownTime() >= 0.f)
	{
		if (bStreaming)
		{
			EndStream();
		}
		Viewers = 0.f;
		MostViewers = 0.f;
		LookPause = 6.f;
		return;
	}
	const FVector Him = People->GetHasanPlace();
	ACitizen* Who = Streamer.Get();
	const bool bFilming = Who && Who->IsFilming();
	const bool bSees = bFilming && (Who->GetActorLocation() - Him).Size() < 7000.0 && Who->Sees(Him);
	LostTime = bSees ? 0.f : LostTime + DeltaTime;

	// ---- The next one with a phone ----
	LookPause -= DeltaTime;
	if (!bSees && LookPause <= 0.f)
	{
		LookPause = 1.2f;
		ACitizen* Next = FindWitness(Him, 350.0, 5000.0);
		if (Next && Next->Film(40.f))
		{
			Streamer = Next;
			StreamUser = AnyUser();
			LostTime = 0.f;
			TipPause = FMath::FRandRange(3.f, 5.f);
			if (!bStreaming)
			{
				bStreaming = true;
				Viewers = 14.f;
				Chat.Reset();
				if (Hasan->Phone)
				{
					Hasan->Phone->Hear(EDeed::Stream);
				}
				UE_LOG(LogAuto, Log, TEXT("Tsüri Live: somebody streams him"));
			}
			return;
		}
	}
	if (!bStreaming)
	{
		return;
	}
	if (LostTime > LiveLostLength)
	{
		EndStream();
		return;
	}

	// ---- More and more people look, and one of them always phones ----
	const float Wanted = 900.f * FMath::Square(static_cast<float>(Police->GetStars() - 1));
	Viewers += (bSees ? 0.045f * (Wanted - Viewers) : -0.12f * Viewers) * DeltaTime;
	MostViewers = FMath::Max(MostViewers, Viewers);
	TipPause -= DeltaTime * (bSees ? 1.f : 0.f);
	if (TipPause <= 0.f)
	{
		TipPause = FMath::FRandRange(4.5f, 8.f);
		Police->TakeTip(Him);
	}
	ChatPause -= DeltaTime;
	if (ChatPause <= 0.f)
	{
		ChatPause = FMath::FRandRange(0.9f, 2.4f);
		const TArrayView<const TCHAR* const> Lines = PhoneLines::GetStreamChat();
		int32 Index = AnyNumber(Lines.Num());
		Index = Index == LastChat ? (Index + 1) % Lines.Num() : Index;
		LastChat = Index;
		Chat.Add({ AnyUser(), Lines[Index] });
		if (Chat.Num() > ChatLines)
		{
			Chat.RemoveAt(0);
		}
	}
	PicturePause -= DeltaTime;
	if (WatchTime > 0.f && bFilming && ClipTime < 0.f && PicturePause <= 0.f)
	{
		PicturePause = StreamPicturePause;
		if (!StreamPicture.IsValid())
		{
			StreamPicture = TStrongObjectPtr<UTextureRenderTarget2D>(MakeTarget());
		}
		TakePicture(*Who, Him, StreamPicture.Get());
	}
}

void UTsueriLiveComponent::EndStream()
{
	bStreaming = false;
	Streamer = nullptr;
	StreamPicture.Reset();
	UE_LOG(LogAuto, Log, TEXT("Tsüri Live: the stream is over, %d people watched"), FMath::RoundToInt32(MostViewers));
}

void UTsueriLiveComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	for (FLivePost& Post : Posts)
	{
		const bool bBefore = Post.IsOnline();
		Post.Age += DeltaTime;
		NumNew += !bBefore && Post.IsOnline() ? 1 : 0;
	}
	UpdateClip(DeltaTime);
	UpdateStream(DeltaTime);
}
