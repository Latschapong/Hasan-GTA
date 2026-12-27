// Grand Theft Automechatroniker

#include "WaterSound.h"
#include "GunSounds.h"

void UWaterSoundComponent::MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume)
{
	static const TArray<uint8> Water = GunSounds::ReadRecording(TEXT("WaterJet"));
	static const TArray<uint8> Spray = GunSounds::ReadRecording(TEXT("Spray"));
	static const TArray<uint8> Deep = GunSounds::ReadRecording(TEXT("Underwater"));
	static const TArray<uint8> Freewheel = GunSounds::ReadRecording(TEXT("Freewheel"));
	static const TArray<uint8> Motor = GunSounds::ReadRecording(TEXT("ScooterMotor"));
	static const TArray<uint8> Wind = GunSounds::ReadRecording(TEXT("Wind"));
	const TArray<uint8>* const Recordings[] = { &Water, &Spray, &Deep, &Freewheel, &Motor, &Wind };
	const TArray<uint8>& Samples = *Recordings[static_cast<int32>(Recording)];
	Bytes.Reserve(Bytes.Num() + NumSamples * 2);
	for (int32 Index = 0; Index < NumSamples; ++Index)
	{
		const float Level = 0.9f * Volume * Loop.Next(Samples, Pace, Wanted, Dice);
		const int16 Sample = static_cast<int16>(FMath::Clamp(Level, -1.f, 1.f) * 32000.f);
		Bytes.Add(static_cast<uint8>(Sample & 0xff));
		Bytes.Add(static_cast<uint8>((Sample >> 8) & 0xff));
	}
}
