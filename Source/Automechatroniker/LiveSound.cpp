// Grand Theft Automechatroniker

#include "LiveSound.h"
#include "GunSounds.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Sound/SoundWaveProcedural.h"

namespace
{
	/** This much sound is always ready, for frames that take longer (s) */
	constexpr float LiveSoundAhead = 0.09f;
}

float FSoundLoop::Read(const TArray<uint8>& Samples, double Position)
{
	const int32 Num = Samples.Num() / 2;
	if (Num < 2)
	{
		return 0.f;
	}
	const auto Sample = [&Samples](int32 Index) { return static_cast<int16>(Samples[Index * 2] | (Samples[Index * 2 + 1] << 8)) / 32768.f; };
	const int32 First = FMath::Clamp(static_cast<int32>(Position), 0, Num - 1);
	return FMath::Lerp(Sample(First), Sample((First + 1) % Num), static_cast<float>(Position - First));
}

float FSoundLoop::Next(const TArray<uint8>& Samples, float Pace, float Wanted, FRandomStream& Random)
{
	const int32 Num = Samples.Num() / 2;
	if (Num < 2)
	{
		return 0.f;
	}
	if (Loud < 0.002f && Wanted >= 0.002f)
	{
		At = Random.FRandRange(0.f, static_cast<float>(Num - 1)); // every slide starts somewhere else
	}
	Loud += (Wanted - Loud) * (Wanted > Loud ? 0.0012f : 0.0004f); // quickly there, softly gone, no clicks
	if (Loud < 0.0005f)
	{
		return 0.f;
	}
	const float Out = Read(Samples, At);
	At += Pace;
	At -= At >= Num ? Num : 0;
	return Out * Loud;
}

ULiveSoundComponent::ULiveSoundComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void ULiveSoundComponent::BeginPlay()
{
	Super::BeginPlay();

	// Reads the recordings now, so that nothing jerks when they are needed
	TArray<uint8> Nothing;
	MakeSound(Nothing, 0, 1.f);
}

void ULiveSoundComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!HasSound())
	{
		return;
	}
	if (!Voice)
	{
		Wave = NewObject<USoundWaveProcedural>(this);
		Wave->SetSampleRate(GunSounds::SampleRate);
		Wave->NumChannels = 1;
		Wave->Duration = INDEFINITELY_LOOPING_DURATION;
		Wave->SoundGroup = SOUNDGROUP_Effects;
		Wave->bLooping = false;
		Wave->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;

		Voice = NewObject<UAudioComponent>(GetOwner());
		Voice->SetupAttachment(GetOwner()->GetRootComponent());
		Voice->bAutoActivate = false;
		Voice->bAllowSpatialization = false;
		Voice->SetSound(Wave);
		Voice->RegisterComponent();
	}
	if (!Voice->IsPlaying())
	{
		Voice->Play();
	}

	// Another car, further away: quieter
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const APawn* Listener = Player ? Player->GetPawn() : nullptr;
	const double Far = Listener ? (Listener->GetActorLocation() - GetOwner()->GetActorLocation()).Size() : 0.0;
	const float Volume = static_cast<float>(FMath::Clamp(1.1 * (1.0 - Far / GetReach()), 0.0, 1.0));

	const int32 Ahead = FMath::RoundToInt32(FMath::Max(LiveSoundAhead, 2.f * DeltaTime) * GunSounds::SampleRate);
	const int32 Missing = FMath::Min(Ahead, GunSounds::SampleRate / 4) - Wave->GetAvailableAudioByteCount() / 2;
	if (Missing > 0)
	{
		TArray<uint8> Bytes;
		MakeSound(Bytes, Missing, Volume);
		Wave->QueueAudio(Bytes.GetData(), Bytes.Num());
	}
}
