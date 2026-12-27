// Grand Theft Automechatroniker

#include "MissionTalk.h"
#include "GunSounds.h"
#include "HasanCharacter.h"
#include "MissionCast.h"

#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/Paths.h"
#include "Sound/SoundWaveProcedural.h"

namespace
{
	/** Between two sentences (s) */
	constexpr float TalkBreath = 0.22f;
	/** Not more often than this does anybody complain (s) */
	constexpr float ComplainEvery = 7.f;

	float FindReadTime(const FString& Text)
	{
		return FMath::Clamp(0.9f + 0.055f * Text.Len(), 1.5f, 9.f);
	}
}

void FMissionTalk::SetActor(ESpeaker Who, AMate* Actor)
{
	Actors[static_cast<int32>(Who)] = Actor;
}

const TCHAR* FMissionTalk::GetName(ESpeaker Who)
{
	static const TCHAR* const Names[] = { TEXT("Hasan"), TEXT("Kevin"), TEXT("Herr Bünzli"), TEXT("Edi"), TEXT("Frau Hufschmid"), TEXT("Wachtmeister Brändli"), TEXT("Police, on the phone"), TEXT("Radio"), TEXT("Customer"), TEXT("Taxi driver"), TEXT("Somebody") };
	static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(ESpeaker::Num));
	return Names[static_cast<int32>(Who)];
}

FLinearColor FMissionTalk::GetColor(ESpeaker Who)
{
	switch (Who)
	{
	case ESpeaker::Hasan: return FLinearColor(1.f, 0.62f, 0.12f);
	case ESpeaker::Kevin: return FLinearColor(0.25f, 0.85f, 0.35f);
	case ESpeaker::Buenzli: return FLinearColor(0.85f, 0.2f, 0.16f);
	case ESpeaker::Edi: return FLinearColor(0.3f, 0.62f, 1.f);
	case ESpeaker::Hufschmid: return FLinearColor(1.f, 0.4f, 0.66f);
	case ESpeaker::Braendli:
	case ESpeaker::Dispatcher: return FLinearColor(0.2f, 0.4f, 1.f);
	default: return FLinearColor(0.7f, 0.7f, 0.7f);
	}
}

void FMissionTalk::Start(const TCHAR* Name, TArrayView<const FTalkLine> NewLines)
{
	Stop();
	Add(Name, NewLines);
}

void FMissionTalk::Add(const TCHAR* Name, TArrayView<const FTalkLine> NewLines)
{
	int32 Number = 0;
	for (const FTalkLine& Line : NewLines)
	{
		FQueued& New = Lines.AddDefaulted_GetRef();
		New.Line = Line;
		New.Voice = FString::Printf(TEXT("%s_%02d"), Name, ++Number);
	}
}

bool FMissionTalk::Interrupt(ESpeaker Who, const TCHAR* Text)
{
	if (Lines.Num() == 0 || Time < 0.35f || ComplainPause > 0.f)
	{
		return false;
	}
	Hush();
	ComplainPause = ComplainEvery;
	FQueued Complaint;
	Complaint.Line = { Who, Text, 0.f };
	Lines.Insert(Complaint, 0); // the sentence itself stays in the row and begins again after it
	Time = 0.f;
	bBegun = false;
	return true;
}

void FMissionTalk::Stop()
{
	Hush();
	Lines.Reset();
	Time = -0.1f;
	bBegun = false;
}

void FMissionTalk::Hush()
{
	if (UAudioComponent* Voice = Mouth.Get())
	{
		Voice->Stop();
	}
	if (USoundWaveProcedural* Sound = Wave.Get())
	{
		Sound->ResetAudio();
	}
}

void FMissionTalk::Begin(AActor& Owner)
{
	bBegun = true;
	const FQueued& Now = Lines[0];
	const FString Text(Now.Line.Text);
	Length = Now.Line.Seconds > 0.f ? Now.Line.Seconds : FindReadTime(Text);

	// ---- A recording, if somebody has spoken it already ----
	const FString Voice = FString(TEXT("Voices/")) + Now.Voice;
	if (!Now.Voice.IsEmpty() && FPaths::FileExists(FPaths::Combine(FPaths::ProjectDir(), TEXT("Art/Sounds"), Voice + TEXT(".wav"))))
	{
		const TArray<uint8> Samples = GunSounds::ReadRecording(*Voice);
		if (Samples.Num() > 0)
		{
			if (!Mouth.IsValid())
			{
				USoundWaveProcedural* Sound = NewObject<USoundWaveProcedural>(&Owner);
				Sound->SetSampleRate(GunSounds::SampleRate);
				Sound->NumChannels = 1;
				Sound->Duration = INDEFINITELY_LOOPING_DURATION;
				Sound->SoundGroup = SOUNDGROUP_Voice;
				Sound->bLooping = false;
				UAudioComponent* Speaker = NewObject<UAudioComponent>(&Owner);
				Speaker->SetupAttachment(Owner.GetRootComponent());
				Speaker->bAutoActivate = false;
				Speaker->bAllowSpatialization = false;
				Speaker->SetSound(Sound);
				Speaker->RegisterComponent();
				Wave = Sound;
				Mouth = Speaker;
			}
			Wave->QueueAudio(Samples.GetData(), Samples.Num());
			Mouth->Play();
			Length = static_cast<float>(Samples.Num() / 2) / GunSounds::SampleRate + 0.15f;
		}
	}

	// ---- Whoever speaks moves, and the others look there ----
	AMate* Speaking = Actors[static_cast<int32>(Now.Line.Who)].Get();
	FVector Head = FVector::ZeroVector;
	if (Speaking)
	{
		Speaking->Talk(Length, Text.Contains(TEXT("!")));
		Head = Speaking->Body->GetHeadPlace();
	}
	else if (Now.Line.Who == ESpeaker::Hasan)
	{
		for (TActorIterator<AHasanCharacter> It(Owner.GetWorld()); It; ++It)
		{
			Head = It->GetActorLocation() + FVector(0.0, 0.0, 65.0);
		}
	}
	for (const TWeakObjectPtr<AMate>& Somebody : Actors)
	{
		if (AMate* Listener = Somebody.Get())
		{
			if (Listener != Speaking && !Head.IsZero())
			{
				Listener->LookTo(Head, Length);
			}
		}
	}
}

void FMissionTalk::Update(AActor& Owner, float DeltaSeconds)
{
	ComplainPause -= DeltaSeconds;
	if (Lines.Num() == 0)
	{
		return;
	}
	Time += DeltaSeconds;
	if (Time >= 0.f && !bBegun)
	{
		Begin(Owner);
	}
	if (bBegun && Time >= Length)
	{
		Lines.RemoveAt(0);
		Time = -TalkBreath;
		bBegun = false;
	}
}
