// Grand Theft Automechatroniker

#include "HelicopterSound.h"
#include "GunSounds.h"

void UHelicopterSoundComponent::MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume)
{
	static const TArray<uint8> Samples = GunSounds::ReadRecording(TEXT("Helicopter"));
	Bytes.Reserve(Bytes.Num() + NumSamples * 2);
	const float Near = Volume * Volume;
	const float Open = 0.08f + 0.92f * Near;
	for (int32 Index = 0; Index < NumSamples; ++Index)
	{
		PaceNow += (Pace - PaceNow) * 0.0002f;
		Dull += (Loop.Next(Samples, PaceNow, Wanted, Dice) - Dull) * Open;
		const int16 Sample = static_cast<int16>(FMath::Clamp(0.55f * Near * Dull, -1.f, 1.f) * 32000.f);
		Bytes.Add(static_cast<uint8>(Sample & 0xff));
		Bytes.Add(static_cast<uint8>((Sample >> 8) & 0xff));
	}
}
