// Grand Theft Automechatroniker

#include "CarRadio.h"
#include "Automechatroniker.h"

#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "MediaPlayer.h"
#include "MediaSoundComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace
{
	const TCHAR* const RadioFileTypes[] = { TEXT("mp3"), TEXT("wav"), TEXT("m4a"), TEXT("wma") };
	constexpr float RadioLoudness = 0.75f;
	/** Finding the place in a running song takes a moment. After this long you hear it in any case (s) */
	constexpr float RadioSeekTime = 1.f;
	constexpr float RadioShowTime = 3.5f;
}

UCarRadioComponent::UCarRadioComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

FString UCarRadioComponent::GetFolder()
{
	// For tests: Automechatroniker.uproject -game -RadioFolder="D:/Some/Folder"
	FString Folder;
	if (FParse::Value(FCommandLine::Get(), TEXT("RadioFolder="), Folder))
	{
		return Folder;
	}
	return FPaths::Combine(FPlatformProcess::UserHomeDir(), TEXT("Music"), TEXT("Hasan GTA"));
}

void UCarRadioComponent::FindStations()
{
	const FString Folder = GetFolder();
	IFileManager& Files = IFileManager::Get();
	TArray<FString> Names;
	Files.FindFiles(Names, *FPaths::Combine(Folder, TEXT("*")), /*Files*/ false, /*Directories*/ true);
	Names.Sort();
	Names.Add(FString()); // songs that lie around outside of the station folders

	const FString Before = Stations.IsValidIndex(Station) ? Stations[Station].Name : FString();
	const bool bWasOff = Station < 0;
	TArray<FStation> Found;
	int32 NumSongs = 0;
	for (const FString& Name : Names)
	{
		TArray<FString> Songs;
		for (const TCHAR* Type : RadioFileTypes)
		{
			const FString Wanted = FString(TEXT("*.")) + Type;
			TArray<FString> OfType;
			if (Name.IsEmpty())
			{
				Files.FindFiles(OfType, *FPaths::Combine(Folder, Wanted), /*Files*/ true, /*Directories*/ false);
				for (FString& File : OfType)
				{
					File = FPaths::Combine(Folder, File);
				}
			}
			else
			{
				// Albums and other folders inside a station belong to it too, however deep they are
				Files.FindFilesRecursive(OfType, *FPaths::Combine(Folder, Name), *Wanted, /*Files*/ true, /*Directories*/ false);
			}
			Songs.Append(OfType);
		}
		if (Songs.Num() == 0)
		{
			continue;
		}

		NumSongs += Songs.Num();
		const FString Shown = Name.IsEmpty() ? FString(TEXT("Radio Hasan")) : Name;
		const FStation* Old = Stations.FindByPredicate([&Shown](const FStation& Known) { return Known.Name == Shown; });
		FStation New;
		if (Old)
		{
			// The songs it already had stay in their order, new ones come right after the current one, deleted ones go
			New = *Old;
			const FString Playing = New.Songs.IsValidIndex(New.Current) ? New.Songs[New.Current] : FString();
			New.Songs.RemoveAll([&Songs](const FString& File) { return !Songs.Contains(File); });
			New.Current = FMath::Max(0, New.Songs.IndexOfByKey(Playing));
			for (const FString& File : Songs)
			{
				if (!New.Songs.Contains(File))
				{
					New.Songs.Insert(File, FMath::Min(New.Current + 1, New.Songs.Num()));
				}
			}
		}
		else
		{
			New.Name = Shown;
			New.Songs = Songs;
			Shuffle(New);
			// It has been on air for a while already
			New.LeftAt = GetWorld()->GetTimeSeconds() - FMath::FRandRange(0.0, 90.0);
		}
		Found.Add(MoveTemp(New));
	}
	Stations = MoveTemp(Found);

	const int32 Same = Stations.IndexOfByPredicate([&Before](const FStation& Known) { return Known.Name == Before; });
	Station = Stations.Num() == 0 ? 0 : bWasOff ? -1 : FMath::Max(0, Same);
	UE_LOG(LogAuto, Log, TEXT("Radio: %d stations with %d songs in %s"), Stations.Num(), NumSongs, *Folder);
}

void UCarRadioComponent::Shuffle(FStation& Which) const
{
	for (int32 Index = Which.Songs.Num() - 1; Index > 0; --Index)
	{
		Which.Songs.Swap(Index, FMath::RandRange(0, Index));
	}
}

// ---------------------------------------------------------------------------------------------
// The buttons
// ---------------------------------------------------------------------------------------------

void UCarRadioComponent::SetPower(bool bNewPower)
{
	if (bPower == bNewPower)
	{
		return;
	}
	bPower = bNewPower;
	if (!bPower)
	{
		Leave();
		ShowTime = 0.f;
		SetVolume(0.f);
		if (Player)
		{
			Player->Close();
		}
		return;
	}

	if (!Player)
	{
		Player = NewObject<UMediaPlayer>(this);
		// Unreal does not know that the player of Windows can do MP3, so it has to be told
		Player->SetDesiredPlayerName(FName(TEXT("WmfMedia")));
		Player->PlayOnOpen = true;
		Player->SetLooping(false);
		Player->OnMediaOpened.AddDynamic(this, &UCarRadioComponent::HandleOpened);
		Player->OnMediaOpenFailed.AddDynamic(this, &UCarRadioComponent::HandleOpenFailed);
		Player->OnEndReached.AddDynamic(this, &UCarRadioComponent::HandleEnd);

		Sound = NewObject<UMediaSoundComponent>(GetOwner());
		Sound->bIsUISound = true; // the same volume everywhere, also in slow motion
		Sound->bAllowSpatialization = false;
		Sound->RegisterComponent();
		Sound->SetMediaPlayer(Player);
	}
	FindStations();
	Failures = 0;
	if (Stations.IsValidIndex(Station))
	{
		PlayCurrent(Stations[Station].Position + GetWorld()->GetTimeSeconds() - Stations[Station].LeftAt);
	}
	Show();
}

void UCarRadioComponent::ChangeStation(int32 Step)
{
	if (!bPower)
	{
		return;
	}
	Leave();
	// One more place than stations: off
	const int32 Places = Stations.Num() + 1;
	const int32 Now = Station < 0 ? Stations.Num() : Station;
	const int32 New = (Now + Step + Places) % Places;
	Station = New == Stations.Num() ? -1 : New;
	Failures = 0;
	if (Station >= 0)
	{
		PlayCurrent(Stations[Station].Position + GetWorld()->GetTimeSeconds() - Stations[Station].LeftAt);
	}
	else
	{
		Player->Close();
	}
	Show();
}

void UCarRadioComponent::SkipSong()
{
	if (bPower && Stations.IsValidIndex(Station))
	{
		Failures = 0;
		NextSong();
		Show();
	}
}

void UCarRadioComponent::Show()
{
	if (Stations.IsValidIndex(Station))
	{
		const FStation& Now = Stations[Station];
		Title = Now.Name;
		Song = FPaths::GetBaseFilename(Now.Songs[Now.Current]);
	}
	else
	{
		Title = Stations.Num() == 0 ? FString(TEXT("No radio reception")) : FString(TEXT("Radio off"));
		Song = Stations.Num() == 0 ? FString(TEXT("Put songs into Music / Hasan GTA / name of the station")) : FString();
	}
	ShowTime = RadioShowTime;
}

// ---------------------------------------------------------------------------------------------
// Playing
// ---------------------------------------------------------------------------------------------

void UCarRadioComponent::PlayCurrent(double StartAt)
{
	const FStation& Now = Stations[Station];
	WantedStart = FMath::Max(0.0, StartAt);
	Seeking = WantedStart > 1.0 ? RadioSeekTime : 0.f; // not a bit of its beginning first
	// Then nobody calls HandleOpenFailed
	bCannotOpen = !Player->OpenFile(Now.Songs[Now.Current]);
}

void UCarRadioComponent::Leave()
{
	if (Player && Player->IsReady() && Stations.IsValidIndex(Station))
	{
		Stations[Station].Position = Player->GetTime().GetTotalSeconds();
		Stations[Station].LeftAt = GetWorld()->GetTimeSeconds();
	}
}

void UCarRadioComponent::NextSong()
{
	FStation& Now = Stations[Station];
	if (++Now.Current >= Now.Songs.Num())
	{
		// All played: a new order, but not the same song twice in a row
		const FString Last = Now.Songs.Last();
		Shuffle(Now);
		if (Now.Songs.Num() > 1 && Now.Songs[0] == Last)
		{
			Now.Songs.Swap(0, Now.Songs.Num() - 1);
		}
		Now.Current = 0;
	}
	PlayCurrent(0.0);
}

void UCarRadioComponent::HandleOpened(FString OpenedUrl)
{
	Failures = 0;
	if (!bPower || WantedStart <= 1.0)
	{
		return;
	}
	const double Length = Player->GetDuration().GetTotalSeconds();
	if (WantedStart < Length - 5.0)
	{
		Player->Seek(FTimespan::FromSeconds(WantedStart));
	}
	else if (Length > 0.0 && Stations.IsValidIndex(Station))
	{
		// That song is over by now
		NextSong();
		Show();
	}
}

void UCarRadioComponent::HandleOpenFailed(FString FailedUrl)
{
	const FString File = Stations.IsValidIndex(Station) ? Stations[Station].Songs[Stations[Station].Current] : FailedUrl;
	UE_LOG(LogAuto, Warning, TEXT("Radio: cannot play %s"), *File);
	if (bPower && Stations.IsValidIndex(Station) && ++Failures < FMath::Min(5, Stations[Station].Songs.Num()))
	{
		NextSong();
		Show();
	}
	else if (bPower && Stations.IsValidIndex(Station))
	{
		// Not one of them works
		Song = TEXT("These songs cannot be played");
		ShowTime = RadioShowTime;
	}
}

void UCarRadioComponent::HandleEnd()
{
	if (bPower && Stations.IsValidIndex(Station))
	{
		NextSong();
		Show();
	}
}

void UCarRadioComponent::SetVolume(float NewVolume)
{
	if (Sound && Volume != NewVolume)
	{
		Volume = NewVolume;
		Sound->SetVolumeMultiplier(Volume);
	}
}

void UCarRadioComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ShowTime = FMath::Max(0.f, ShowTime - DeltaTime);
	if (!Sound || !Player)
	{
		return;
	}
	if (bCannotOpen)
	{
		bCannotOpen = false;
		HandleOpenFailed(FString());
	}
	if (Seeking > 0.f)
	{
		const bool bThere = Player->IsReady() && Player->GetTime().GetTotalSeconds() > WantedStart - 1.0;
		Seeking = bThere ? 0.f : Seeking - DeltaTime;
	}
	SetVolume(bPower && Station >= 0 && Seeking <= 0.f ? RadioLoudness : 0.f);
}

void UCarRadioComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Player)
	{
		Player->Close();
	}
	Super::EndPlay(EndPlayReason);
}
