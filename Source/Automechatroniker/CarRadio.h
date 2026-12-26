// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CarRadio.generated.h"

class UMediaPlayer;
class UMediaSoundComponent;

/**
 * The radio in the car. Every folder in "Music/Hasan GTA" of the PC is a station with that name, and the songs in it (MP3, WAV, M4A, WMA) are what it plays,
 * also those in folders inside that folder.
 * New songs and stations are found every time he gets into a car. The songs are never part of the project.
 * It sits on Hasan, not on a car: that way the station stays the same in the next car, and a song goes on where it would be by now.
 */
UCLASS()
class AUTOMECHATRONIKER_API UCarRadioComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCarRadioComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** He sits in a car with the engine on, or not any more. */
	void SetPower(bool bNewPower);
	/** The next or the last station. After the last one the radio is off. */
	void ChangeStation(int32 Step);
	/** Another song on the same station */
	void SkipSong();

	/** For the screen: station and song, and for how many seconds they are still shown */
	const FString& GetTitle() const { return Title; }
	const FString& GetSong() const { return Song; }
	float GetShowTime() const { return ShowTime; }

private:
	struct FStation
	{
		FString Name;
		/** Whole paths, in the order in which they are played */
		TArray<FString> Songs;
		int32 Current = 0;
		/** Where the song was when he switched away, and when that was (s) */
		double Position = 0.0;
		double LeftAt = 0.0;
	};

	static FString GetFolder();
	void FindStations();
	void Shuffle(FStation& Station) const;
	void PlayCurrent(double StartAt);
	/** Remembers where the song is right now. */
	void Leave();
	void NextSong();
	void Show();

	UFUNCTION()
	void HandleOpened(FString OpenedUrl);

	UFUNCTION()
	void HandleOpenFailed(FString FailedUrl);

	UFUNCTION()
	void HandleEnd();

	UPROPERTY(Transient)
	TObjectPtr<UMediaPlayer> Player;

	UPROPERTY(Transient)
	TObjectPtr<UMediaSoundComponent> Sound;

	TArray<FStation> Stations;
	/** -1 = off */
	int32 Station = 0;
	bool bPower = false;
	/** Seconds that it may stay silent while it looks for the place in the song. Otherwise it is at full volume at once, or off at once */
	float Seeking = 0.f;
	float Volume = -1.f;
	/** At once, without fading */
	void SetVolume(float NewVolume);
	/** Where to start as soon as the file is open (s) */
	double WantedStart = 0.0;
	/** Files in a row that did not work: after a few it gives up */
	int32 Failures = 0;
	/** No player wanted the file: the next song comes with the next frame */
	bool bCannotOpen = false;
	FString Title;
	FString Song;
	float ShowTime = 0.f;
};
