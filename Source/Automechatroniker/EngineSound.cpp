// Grand Theft Automechatroniker

#include "EngineSound.h"
#include "GunSounds.h"

namespace
{
	/** Printed by Tools/Sounds/cut_engine.py: the file, its ignitions per second, and how many engine cycles are in it */
	struct FEngineLoop
	{
		const TCHAR* Name;
		float Rate;
		int32 NumCycles;
	};
	constexpr int32 NumEngineLoops = 8;
	constexpr FEngineLoop EngineLoops[NumEngineLoops] = {
		{ TEXT("EngineIdle"), 26.f, 31 },
		{ TEXT("EngineLow"), 48.f, 9 },
		{ TEXT("EngineFull1"), 76.f, 34 },
		{ TEXT("EngineFull2"), 100.f, 41 },
		{ TEXT("EngineFull3"), 130.f, 72 },
		{ TEXT("EngineFull4"), 165.f, 82 },
		{ TEXT("EngineFull5"), 205.f, 116 },
		{ TEXT("EngineFull6"), 240.f, 145 },
	};

	/** Quieter than the radio and about as loud as the tyres */
	constexpr float EngineLoudness = 0.34f;
	constexpr float StarterLoudness = 1.3f;
	/** The starter turns this long before the engine catches (s) */
	constexpr float EngineCatches = 0.55f;
	/** Ignitions in one engine cycle: four cylinders */
	constexpr float IgnitionsPerCycle = 4.f;

	/** A step towards a value, as a share of what is left, for one sample. Seconds: how long most of the way takes */
	constexpr float StepIn(float Seconds)
	{
		return 1.f / (Seconds * GunSounds::SampleRate);
	}
}

void FEngineMix::Make(TArray<uint8>& Bytes, int32 NumSamples)
{
	static const TArray<uint8> Starter = GunSounds::ReadRecording(TEXT("EngineStart"));
	static const TArray<TArray<uint8>> Loops = []
	{
		TArray<TArray<uint8>> Read;
		for (const FEngineLoop& Loop : EngineLoops)
		{
			Read.Add(GunSounds::ReadRecording(Loop.Name));
		}
		return Read;
	}();

	if (bOn && !bWasOn)
	{
		StartAt = Running > 0.3f ? -1 : 0; // still turning: it goes on without the starter
	}
	bWasOn = bOn;

	Bytes.Reserve(Bytes.Num() + NumSamples * 2);
	for (int32 Index = 0; Index < NumSamples; ++Index)
	{
		// ---- The starter, until the engine runs by itself ----
		float Sound = 0.f;
		bool bCaught = bOn;
		if (StartAt >= 0)
		{
			if (StartAt < Starter.Num() / 2)
			{
				Sound += StarterLoudness * FSoundLoop::Read(Starter, StartAt) * (1.f - 0.7f * NowGas);
			}
			bCaught &= StartAt > EngineCatches * GunSounds::SampleRate;
			++StartAt;
			if (!bOn || StartAt >= Starter.Num() / 2)
			{
				StartAt = bCaught || !bOn ? -1 : StartAt;
			}
		}
		Running += ((bCaught ? 1.f : 0.f) - Running) * StepIn(bCaught ? 0.12f : 0.16f);

		// ---- It has weight: the revs climb quickly and fall slower ----
		const float WantedRate = bOn ? FMath::Clamp(Rate, Idling, RedLine * 1.04f) : 9.f;
		NowRate += (WantedRate - NowRate) * StepIn(WantedRate > NowRate ? 0.07f : 0.11f);
		const float WantedGas = bOn ? Gas : 0.f;
		NowGas += (WantedGas - NowGas) * StepIn(WantedGas > NowGas ? 0.03f : 0.06f);
		NowVolume += (Volume - NowVolume) * StepIn(0.05f);
		Cycles += NowRate / IgnitionsPerCycle / GunSounds::SampleRate;

		// ---- The two recordings around these revs, in step with each other ----
		int32 Lower = 0;
		while (Lower < NumEngineLoops - 2 && NowRate > EngineLoops[Lower + 1].Rate)
		{
			++Lower;
		}
		const float Between = FMath::Clamp((NowRate - EngineLoops[Lower].Rate) / (EngineLoops[Lower + 1].Rate - EngineLoops[Lower].Rate), 0.f, 1.f);
		const float Upper = FMath::Clamp((Between - 0.15f) / 0.7f, 0.f, 1.f);
		const auto Play = [this](int32 Loop)
		{
			const double Round = Cycles / EngineLoops[Loop].NumCycles;
			return FSoundLoop::Read(Loops[Loop], (Round - FMath::FloorToDouble(Round)) * (Loops[Loop].Num() / 2));
		};
		float Engine = 0.f;
		if (Upper < 1.f)
		{
			Engine += FMath::Sqrt(1.f - Upper) * Play(Lower);
		}
		if (Upper > 0.f)
		{
			Engine += FMath::Sqrt(Upper) * Play(Lower + 1);
		}

		// ---- Off the gas it only hums, dull and quiet ----
		const float Revs = FMath::Clamp((NowRate - Idling) / (RedLine - Idling), 0.f, 1.f);
		const float Open = FMath::Max(NowGas, 1.f - 6.f * Revs);
		Dull += (Engine - Dull) * FMath::Lerp(0.13f, 0.8f, Open);
		Sound += Dull * Running * (0.42f + 0.58f * FMath::Sqrt(Revs)) * FMath::Lerp(0.55f, 1.f, Open);

		const float Level = FMath::Tanh(Sound * 1.3f) * EngineLoudness * NowVolume;
		const int16 Sample = static_cast<int16>(FMath::Clamp(Level, -1.f, 1.f) * 32000.f);
		Bytes.Add(static_cast<uint8>(Sample & 0xff));
		Bytes.Add(static_cast<uint8>((Sample >> 8) & 0xff));
	}
}

void UEngineSoundComponent::SetEngine(bool bOn, float Revs, float Gas)
{
	Mix.bOn = bOn;
	Mix.Rate = FMath::Lerp(FEngineMix::Idling, FEngineMix::RedLine, FMath::Clamp(Revs, 0.f, 1.f));
	Mix.Gas = FMath::Clamp(Gas, 0.f, 1.f);
}

void UEngineSoundComponent::MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume)
{
	Mix.Volume = Volume;
	Mix.Make(Bytes, NumSamples);
}
