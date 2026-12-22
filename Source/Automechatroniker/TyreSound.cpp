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
	constexpr float TyreSampleStep = 1.f / GunSounds::SampleRate;
	/** The deepest and the highest tone of the squeal (Hz) */
	constexpr float SquealFrom = 540.f;
	constexpr float SquealTo = 790.f;
	constexpr float TyreLoudness = 0.34f;
	/** Around the wheel once (cm) */
	constexpr float WheelAround = 190.f;
	/** This much sound is always ready, for frames that take longer (s) */
	constexpr float TyreSoundAhead = 0.09f;
}

float FTyreNoise::FBand::Run(float In, float Tone, float Narrow)
{
	const float Angle = UE_TWO_PI * Tone * TyreSampleStep;
	const float Width = FMath::Sin(Angle) / (2.f * Narrow);
	const float Out = (Width * (In - In2) + 2.f * FMath::Cos(Angle) * Out1 - (1.f - Width) * Out2) / (1.f + Width);
	In2 = In1;
	In1 = In;
	Out2 = Out1;
	Out1 = Out;
	return Out;
}

void FTyreNoise::Make(TArray<uint8>& Bytes, int32 NumSamples)
{
	Bytes.Reserve(Bytes.Num() + NumSamples * 2);
	for (int32 Index = 0; Index < NumSamples; ++Index)
	{
		// Quickly there, slowly gone, and never with a click
		const auto Follow = [](float& Now, float Wanted) { Now += (Wanted - Now) * (Wanted > Now ? 0.0008f : 0.0003f); };
		Follow(NowSlide, Slide);
		Follow(NowSpin, Spin);
		Follow(NowFlat, Flat);
		Follow(NowVolume, Volume);

		// ---- The road is never the same: tone and grip of each tyre wander ----
		if (--UntilNext <= 0)
		{
			UntilNext = Dice.RandRange(1800, 5200);
			for (FTyre& Tyre : Tyres)
			{
				Tyre.WanderTo = Random();
				Tyre.HoldTo = 0.5f + 0.5f * Random();
			}
		}

		const float Raw = Random();
		const float Sliding = FMath::Max(NowSlide, 0.7f * NowSpin);

		// ---- Squeal: the rubber sticks and slips, no two times the same ----
		float Rubber = 0.f;
		const float Tone = FMath::Lerp(SquealFrom, SquealTo, NowSlide) * (1.f - 0.16f * NowSpin);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			FTyre& Tyre = Tyres[Side];
			Tyre.Wander += (Tyre.WanderTo - Tyre.Wander) * 0.00025f;
			Tyre.Hold += (Tyre.HoldTo - Tyre.Hold) * 0.0003f;
			Tyre.Phase += Tone * (Side == 0 ? 1.f : 1.085f) * (1.f + 0.07f * Tyre.Wander + Tyre.Jump) * TyreSampleStep;
			if (Tyre.Phase >= 1.f)
			{
				Tyre.Phase -= 1.f;
				Tyre.Jump = 0.045f * Random();
				Tyre.Loud = 0.75f + 0.25f * Random();
			}
			const float Angle = UE_TWO_PI * Tyre.Phase;
			Rubber += FMath::Sin(Angle + 1.2f * FMath::Sin(Angle)) * Tyre.Loud * (0.25f + 0.75f * Tyre.Hold);
		}
		const float Squealing = FMath::Clamp((Sliding - 0.25f) / 0.65f, 0.f, 1.f);
		const float Push = (1.15f * Rubber + 0.4f * Raw) * Squealing * Squealing;
		const float Squeal = 0.2f * Push + 0.55f * Throat[0].Run(Push, 860.f, 2.6f) + 0.4f * Throat[1].Run(Push, 1650.f, 3.2f) + 0.22f * Throat[2].Run(Push, 2700.f, 3.5f);

		// ---- Tread that scrubs over the road, and the weight of the car behind it ----
		const float Scrubbing = Scrub.Run(Raw, FMath::Lerp(520.f, 760.f, Sliding), 0.7f) * 1.1f * NowSlide;
		Low += (Raw - Low) * 0.016f;
		const float Weight = Low * 2.6f * FMath::Max(NowSlide, NowSpin);

		// ---- A wheel that spins roars, and hops a little ----
		Turn += (NowFlat > 0.01f ? FMath::Abs(Speed) / WheelAround : 13.f) * TyreSampleStep;
		if (Turn >= 1.f)
		{
			Turn -= FMath::FloorToFloat(Turn);
			Flap = 1.f;
		}
		const float Hop = 0.8f + 0.2f * FMath::Sin(UE_TWO_PI * Turn);
		const float Spinning = Roar.Run(Raw, 380.f, 0.9f) * 1.5f * NowSpin * Hop;

		// ---- A flat tyre slaps onto the road once per turn ----
		Flap *= 0.99925f;
		const float Slap = Flap * (Low * 5.f + 0.35f * Raw * Flap) * NowFlat * FMath::Clamp(FMath::Abs(Speed) / 500.f, 0.f, 1.f);

		// Rubber is soft: the highest tones are missing
		Soft += (0.75f * Squeal + 0.42f * Scrubbing + 0.55f * Weight + 0.6f * Spinning + Slap - Soft) * 0.42f;
		const float Level = FMath::Tanh(Soft * 1.3f) * TyreLoudness * NowVolume;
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
	Noise.Slide = FMath::Clamp(Slide, 0.f, 1.f);
	Noise.Spin = FMath::Clamp(Spin, 0.f, 1.f);
	Noise.Flat = FMath::Clamp(Flat, 0.f, 1.f);
	Noise.Speed = Speed;
}

void UTyreSoundComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const bool bWanted = Noise.Slide > 0.02f || Noise.Spin > 0.02f || (Noise.Flat > 0.02f && FMath::Abs(Noise.Speed) > 60.f);
	if (!bWanted && Noise.IsQuiet())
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
	Noise.Volume = static_cast<float>(FMath::Clamp(1.1 - Far / 6000.0, 0.0, 1.0));

	const int32 Ahead = FMath::RoundToInt32(FMath::Max(TyreSoundAhead, 2.f * DeltaTime) * GunSounds::SampleRate);
	const int32 Missing = FMath::Min(Ahead, GunSounds::SampleRate / 4) - Wave->GetAvailableAudioByteCount() / 2;
	if (Missing > 0)
	{
		TArray<uint8> Bytes;
		Noise.Make(Bytes, Missing);
		Wave->QueueAudio(Bytes.GetData(), Bytes.Num());
	}
}
