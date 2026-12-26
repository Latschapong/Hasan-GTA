// Grand Theft Automechatroniker

#include "TankSound.h"
#include "GunSounds.h"

void UTankSoundComponent::MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume)
{
	static const TArray<uint8> EngineSamples = GunSounds::ReadRecording(TEXT("TankEngine"));
	static const TArray<uint8> TrackSamples = GunSounds::ReadRecording(TEXT("TankTracks"));
	Bytes.Reserve(Bytes.Num() + NumSamples * 2);
	const float Near = Volume * Volume;
	const float Open = 0.05f + 0.95f * Near; // far away only the rumble arrives
	for (int32 Index = 0; Index < NumSamples; ++Index)
	{
		PaceNow += (Pace - PaceNow) * 0.00004f;
		const float Rumble = Engine.Next(EngineSamples, 0.72f + 0.4f * PaceNow, bRuns ? 0.7f + 0.3f * PaceNow : 0.f, Dice);
		const float Squeal = Tracks.Next(TrackSamples, 0.55f + 0.55f * PaceNow, FMath::Min(1.f, PaceNow * 2.5f), Dice);
		Dull += (Rumble + 0.75f * Squeal - Dull) * Open;
		const int16 Sample = static_cast<int16>(FMath::Clamp(0.6f * Near * Dull, -1.f, 1.f) * 32000.f);
		Bytes.Add(static_cast<uint8>(Sample & 0xff));
		Bytes.Add(static_cast<uint8>((Sample >> 8) & 0xff));
	}
}
