// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PhoneLines.h"
#include "UObject/StrongObjectPtr.h"
#include "TsueriLive.generated.h"

class ACitizen;
class AHasanCharacter;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

struct FLiveComment
{
	FString User;
	FString Text;
};

/** One post, with the clip of somebody who stood there */
struct FLivePost
{
	FString User;
	FString Text;
	FString Place;
	FString Hour;
	/** The pictures of the clip, one after the other. Empty: only text */
	TArray<TStrongObjectPtr<UTextureRenderTarget2D>> Clip;
	TArray<FLiveComment> Comments;
	/** So many people will like it in the end */
	int32 MostLikes = 0;
	/** Seconds since it is online; below 0: still on its way */
	float Age = 0.f;

	bool IsOnline() const { return Age >= 0.f; }
	int32 GetLikes() const;
	/** They come one after the other */
	int32 GetNumComments() const;
};

/**
 * The app everybody in Tsüri looks at. When Hasan does something, a passer-by films it, and a minute later it is online, with comments.
 * If the police want him badly somebody even shows him live. Everybody can see then where he is, the police too:
 * as long as the one with the phone sees him, there is a tip every few seconds.
 */
UCLASS()
class AUTOMECHATRONIKER_API UTsueriLiveComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTsueriLiveComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** He did something at this place. */
	void Note(EDeed Deed, const FVector& Place);

	// ---- The feed, the newest one first ----
	int32 CountPosts() const;
	const FLivePost* GetPost(int32 Index) const;
	/** How many he has not seen yet */
	int32 GetNumNew() const { return NumNew; }
	void MarkSeen() { NumNew = 0; }
	/** Everything is online at once (for pictures) */
	void HurryPosts();

	// ---- The stream ----
	bool IsStreamed() const { return bStreaming; }
	int32 GetViewers() const { return FMath::RoundToInt32(Viewers); }
	const FString& GetStreamer() const { return StreamUser; }
	/** What the viewers see, or null */
	UTextureRenderTarget2D* GetStreamPicture() const { return StreamPicture.Get(); }
	const TArray<FLiveComment>& GetStreamChat() const { return Chat; }
	/** He looks at it himself: only then there have to be pictures. Say it again every frame. */
	void Watch() { WatchTime = 0.3f; }

	/** So many stars, and people begin to stream */
	static constexpr int32 StreamStars = 3;
	/** Pictures per second in a clip */
	static constexpr float ClipPace = 6.f;

private:
	/** Somebody who sees this place, near enough for a good picture. Null: nobody */
	ACitizen* FindWitness(const FVector& Place, double Nearest, double Furthest) const;
	void TakePicture(const ACitizen& Who, const FVector& Target, UTextureRenderTarget2D* Picture);
	UTextureRenderTarget2D* MakeTarget();
	void UpdateClip(float DeltaTime);
	void UpdateStream(float DeltaTime);
	void EndStream();
	FString AnyUser() const;
	AHasanCharacter* GetHasan() const;

	UPROPERTY(Transient)
	TObjectPtr<USceneCaptureComponent2D> Eye;

	TArray<FLivePost> Posts;
	int32 NumNew = 0;
	float DeedTimes[PhoneLines::NumDeeds];
	/** The last text of every kind, so that it is not the same one again */
	int32 LastText[PhoneLines::NumDeeds];

	// ---- Filming right now ----
	TWeakObjectPtr<ACitizen> Witness;
	/** Seconds since the clip for the newest post began, or below 0 */
	float ClipTime = -1.f;
	FVector ClipPlace = FVector::ZeroVector;
	float Shake = 0.f;

	// ---- Live ----
	TWeakObjectPtr<ACitizen> Streamer;
	FString StreamUser;
	bool bStreaming = false;
	float Viewers = 0.f;
	float MostViewers = 0.f;
	float LookPause = 0.f;
	float LostTime = 0.f;
	float TipPause = 0.f;
	float ChatPause = 0.f;
	float PicturePause = 0.f;
	float WatchTime = 0.f;
	int32 LastChat = -1;
	TStrongObjectPtr<UTextureRenderTarget2D> StreamPicture;
	TArray<FLiveComment> Chat;
};
