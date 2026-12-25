// Grand Theft Automechatroniker

#include "HasanEars.h"
#include "GunSounds.h"

#include "AudioDevice.h"
#include "Engine/World.h"

namespace
{
	/** The whistle: two tones close to each other beat a little */
	constexpr double WhistleTone = 3850.0;
	constexpr double SecondTone = 3863.0;
	/** Seconds until only a third of it is left */
	constexpr float WhistleFade = 2.6f;
	/** What is left of all other sounds right after the bang */
	constexpr float QuietWorld = 0.25f;
}

void UHasanEarsComponent::Stun(float Strength)
{
	Ringing = FMath::Clamp(FMath::Max(Ringing, Strength), 0.f, 1.f);
}

void UHasanEarsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Ringing = Ringing < 0.012f ? 0.f : Ringing * FMath::Exp(-DeltaTime / WhistleFade);
	SetWorldVolume(FMath::Lerp(1.f, QuietWorld, FMath::Sqrt(Ringing)) * FMath::Lerp(1.f, 0.55f, Muffled));
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

void UHasanEarsComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetWorldVolume(1.f);
	Super::EndPlay(EndPlayReason);
}

void UHasanEarsComponent::SetWorldVolume(float NewVolume)
{
	if (FMath::Abs(NewVolume - WorldVolume) < 0.004f && NewVolume < 1.f)
	{
		return;
	}
	if (NewVolume != WorldVolume && GetWorld())
	{
		if (FAudioDeviceHandle Device = GetWorld()->GetAudioDevice())
		{
			Device->SetTransientPrimaryVolume(NewVolume);
		}
	}
	WorldVolume = NewVolume;
}

void UHasanEarsComponent::MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume)
{
	Bytes.Reserve(Bytes.Num() + NumSamples * 2);
	for (int32 Index = 0; Index < NumSamples; ++Index)
	{
		Loud += (Ringing - Loud) * 0.0008f;
		Tone += 1.0 / GunSounds::SampleRate;
		// It must not get quieter together with the rest of the world
		const float Level = Loud * Volume * 0.055f / FMath::Max(0.1f, WorldVolume)
			* static_cast<float>(FMath::Sin(UE_TWO_PI * FMath::Fmod(Tone * WhistleTone, 1.0)) + 0.7 * FMath::Sin(UE_TWO_PI * FMath::Fmod(Tone * SecondTone, 1.0)));
		const int16 Sample = static_cast<int16>(FMath::Clamp(Level, -1.f, 1.f) * 32000.f);
		Bytes.Add(static_cast<uint8>(Sample & 0xff));
		Bytes.Add(static_cast<uint8>((Sample >> 8) & 0xff));
	}
}
