// Grand Theft Automechatroniker

#include "TyreSound.h"
#include "GunSounds.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Sound/SoundWaveProcedural.h"

namespace
{
	constexpr float TyreLoudness = 0.42f;
	/** Around the wheel once (cm) */
	constexpr float WheelAround = 190.f;
	/** This much sound is always ready, for frames that take longer (s) */
	constexpr float TyreSoundAhead = 0.09f;
}

float FTyreMix::FLoop::Next(const TArray<uint8>& Samples, float Pace, float Wanted, FRandomStream& Random)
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
	const auto Sample = [&Samples](int32 Index) { return static_cast<int16>(Samples[Index * 2] | (Samples[Index * 2 + 1] << 8)) / 32768.f; };
	const int32 First = static_cast<int32>(At);
	const float Part = static_cast<float>(At - First);
	const float Out = FMath::Lerp(Sample(First), Sample((First + 1) % Num), Part);
	At += Pace;
	At -= At >= Num ? Num : 0;
	return Out * Loud;
}

void FTyreMix::Make(TArray<uint8>& Bytes, int32 NumSamples)
{
	static const TArray<uint8> SquealSamples = GunSounds::ReadRecording(TEXT("TyreSqueal"));
	static const TArray<uint8> SkidSamples = GunSounds::ReadRecording(TEXT("TyreSkid"));

	Bytes.Reserve(Bytes.Num() + NumSamples * 2);
	for (int32 Index = 0; Index < NumSamples; ++Index)
	{
		const auto Follow = [](float& Now, float Wanted) { Now += (Wanted - Now) * (Wanted > Now ? 0.0008f : 0.0003f); };
		Follow(NowSlide, Slide);
		Follow(NowSpin, Spin);
		Follow(NowFlat, Flat);
		Follow(NowVolume, Volume);

		// In an easy curve there is nothing to hear yet
		const float Squealing = FMath::Clamp((NowSlide - 0.28f) / 0.6f, 0.f, 1.f) * (1.f - 0.6f * NowSpin);
		const float Skidding = FMath::Max(0.8f * NowSpin, 0.45f * FMath::Clamp((NowSlide - 0.7f) / 0.3f, 0.f, 1.f));
		float Sound = Squeal.Next(SquealSamples, FMath::Lerp(0.9f, 1.06f, NowSlide), Squealing, Dice);
		Sound += 0.75f * Skid.Next(SkidSamples, FMath::Lerp(0.98f, 0.84f, NowSpin), Skidding, Dice);

		// ---- A flat tyre slaps onto the road once per turn ----
		const float Raw = Dice.FRandRange(-1.f, 1.f);
		Low += (Raw - Low) * 0.016f;
		Turn += FMath::Abs(Speed) / WheelAround / GunSounds::SampleRate;
		if (Turn >= 1.f)
		{
			Turn -= FMath::FloorToFloat(Turn);
			Flap = 1.f;
		}
		Flap *= 0.99925f;
		Sound += Flap * (Low * 5.f + 0.3f * Raw * Flap) * NowFlat * FMath::Clamp(FMath::Abs(Speed) / 500.f, 0.f, 1.f);

		const float Level = FMath::Tanh(Sound * 1.2f) * TyreLoudness * NowVolume;
		const int16 Sample = static_cast<int16>(FMath::Clamp(Level, -1.f, 1.f) * 32000.f);
		Bytes.Add(static_cast<uint8>(Sample & 0xff));
		Bytes.Add(static_cast<uint8>((Sample >> 8) & 0xff));
	}
}

UTyreSoundComponent::UTyreSoundComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UTyreSoundComponent::SetSlip(float Slide, float Spin, float Flat, float Speed)
{
	Mix.Slide = FMath::Clamp(Slide, 0.f, 1.f);
	Mix.Spin = FMath::Clamp(Spin, 0.f, 1.f);
	Mix.Flat = FMath::Clamp(Flat, 0.f, 1.f);
	Mix.Speed = Speed;
}

void UTyreSoundComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const bool bWanted = Mix.Slide > 0.02f || Mix.Spin > 0.02f || (Mix.Flat > 0.02f && FMath::Abs(Mix.Speed) > 60.f);
	if (!bWanted && Mix.IsQuiet())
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
	Mix.Volume = static_cast<float>(FMath::Clamp(1.1 - Far / 6000.0, 0.0, 1.0));

	const int32 Ahead = FMath::RoundToInt32(FMath::Max(TyreSoundAhead, 2.f * DeltaTime) * GunSounds::SampleRate);
	const int32 Missing = FMath::Min(Ahead, GunSounds::SampleRate / 4) - Wave->GetAvailableAudioByteCount() / 2;
	if (Missing > 0)
	{
		TArray<uint8> Bytes;
		Mix.Make(Bytes, Missing);
		Wave->QueueAudio(Bytes.GetData(), Bytes.Num());
	}
}
