// Grand Theft Automechatroniker

#include "TyreSound.h"
#include "GunSounds.h"

namespace
{
	constexpr float TyreLoudness = 0.42f;
	/** Around the wheel once (cm) */
	constexpr float WheelAround = 190.f;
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

void UTyreSoundComponent::SetSlip(float Slide, float Spin, float Flat, float Speed)
{
	Mix.Slide = FMath::Clamp(Slide, 0.f, 1.f);
	Mix.Spin = FMath::Clamp(Spin, 0.f, 1.f);
	Mix.Flat = FMath::Clamp(Flat, 0.f, 1.f);
	Mix.Speed = Speed;
}

bool UTyreSoundComponent::HasSound() const
{
	return Mix.Slide > 0.02f || Mix.Spin > 0.02f || (Mix.Flat > 0.02f && FMath::Abs(Mix.Speed) > 60.f) || !Mix.IsQuiet();
}

void UTyreSoundComponent::MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume)
{
	Mix.Volume = Volume;
	Mix.Make(Bytes, NumSamples);
}
