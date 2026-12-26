// Grand Theft Automechatroniker

#include "FireSound.h"
#include "GunSounds.h"

void UFireSoundComponent::MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume)
{
	static const TArray<uint8> Samples = GunSounds::ReadRecording(TEXT("Fire"));
	Bytes.Reserve(Bytes.Num() + NumSamples * 2);
	for (int32 Index = 0; Index < NumSamples; ++Index)
	{
		const float Level = 0.6f * Loop.Next(Samples, 1.f, Wanted, Dice);
		const int16 Sample = static_cast<int16>(FMath::Clamp(Level, -1.f, 1.f) * 32000.f);
		Bytes.Add(static_cast<uint8>(Sample & 0xff));
		Bytes.Add(static_cast<uint8>((Sample >> 8) & 0xff));
	}
}
