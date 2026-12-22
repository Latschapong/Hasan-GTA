// Grand Theft Automechatroniker

#include "GunSounds.h"

namespace
{
	constexpr int32 NumVersions = 3;

	/** How a sound is mixed. Times in seconds, tones in Hz. */
	struct FSoundRecipe
	{
		float Length;
		/** The sharp crack at the start */
		float Crack;
		float CrackFade;
		/** The deep push behind it: starts at one tone and falls to another */
		float Thump;
		float ThumpFade;
		float ThumpFrom;
		float ThumpTo;
		/** The echo from the houses */
		float Echo;
		float EchoFade;
		/** Ringing metal or glass */
		float Ring;
		float RingFade;
		float RingTone;
		/** 1 = bright, 0 = dull */
		float Bright;
		float Volume;
		/** The same again, this much later (magazine in, pump back and forth); 0 = only once */
		float Again;
	};

	const FSoundRecipe Recipes[] = {
		// Length Crack Fade    Thump Fade   From    To     Echo  Fade    Ring  Fade   Tone     Bright Volume Again
		{ 0.55f, 1.00f, 0.020f, 0.80f, 0.045f, 190.f, 70.f, 0.20f, 0.13f, 0.00f, 0.01f, 0.f, 0.75f, 0.62f, 0.f },      // pistol
		{ 0.34f, 0.90f, 0.014f, 0.65f, 0.035f, 230.f, 90.f, 0.14f, 0.09f, 0.05f, 0.03f, 1900.f, 0.80f, 0.50f, 0.f },   // SMG
		{ 0.95f, 1.00f, 0.045f, 1.10f, 0.090f, 130.f, 42.f, 0.32f, 0.24f, 0.00f, 0.01f, 0.f, 0.50f, 0.80f, 0.f },      // shotgun
		{ 0.70f, 1.10f, 0.018f, 0.85f, 0.055f, 170.f, 55.f, 0.28f, 0.17f, 0.04f, 0.03f, 1500.f, 0.90f, 0.66f, 0.f },   // rifle
		{ 0.16f, 0.35f, 0.006f, 0.15f, 0.012f, 420.f, 260.f, 0.0f, 0.01f, 0.30f, 0.016f, 2300.f, 0.70f, 0.30f, 0.055f }, // click
		{ 0.42f, 0.45f, 0.022f, 0.25f, 0.020f, 300.f, 170.f, 0.0f, 0.01f, 0.18f, 0.020f, 1300.f, 0.45f, 0.36f, 0.19f }, // pump
		{ 0.30f, 0.50f, 0.007f, 0.30f, 0.020f, 520.f, 330.f, 0.0f, 0.01f, 0.35f, 0.055f, 2750.f, 0.80f, 0.26f, 0.f },    // metal
		{ 0.45f, 0.55f, 0.030f, 0.00f, 0.010f, 300.f, 300.f, 0.10f, 0.09f, 0.35f, 0.075f, 4300.f, 1.00f, 0.30f, 0.045f }, // glass
		{ 2.60f, 1.00f, 0.110f, 1.30f, 0.260f, 95.f, 30.f, 0.55f, 0.65f, 0.00f, 0.01f, 0.f, 0.35f, 0.95f, 0.f },       // explosion
		{ 1.50f, 0.80f, 0.160f, 0.50f, 0.080f, 150.f, 60.f, 0.60f, 0.38f, 0.00f, 0.01f, 0.f, 0.60f, 0.70f, 0.f },      // rocket
		{ 0.25f, 0.00f, 0.010f, 0.00f, 0.010f, 100.f, 100.f, 0.35f, 0.06f, 0.00f, 0.01f, 0.f, 0.40f, 0.22f, 0.f },     // throw
		{ 0.22f, 0.40f, 0.008f, 0.40f, 0.022f, 330.f, 190.f, 0.0f, 0.01f, 0.12f, 0.030f, 1700.f, 0.60f, 0.34f, 0.f },  // bounce
		{ 0.12f, 0.00f, 0.010f, 0.00f, 0.010f, 100.f, 100.f, 0.0f, 0.01f, 0.45f, 0.040f, 2100.f, 0.50f, 0.30f, 0.f },  // beep
		{ 1.30f, 1.40f, 0.040f, 0.90f, 0.080f, 210.f, 70.f, 0.35f, 0.30f, 0.00f, 0.01f, 0.f, 1.00f, 0.90f, 0.f },      // flashbang
		{ 3.20f, 0.00f, 0.010f, 0.00f, 0.010f, 100.f, 100.f, 0.0f, 0.01f, 0.35f, 1.100f, 3900.f, 1.00f, 0.22f, 0.f },  // ringing
		{ 0.80f, 1.00f, 0.030f, 0.90f, 0.050f, 160.f, 60.f, 0.45f, 0.20f, 0.00f, 0.01f, 0.f, 0.75f, 0.60f, 0.f },      // tyre bang
		{ 0.50f, 0.00f, 0.010f, 0.00f, 0.010f, 100.f, 100.f, 0.0f, 0.01f, 0.00f, 0.010f, 0.f, 0.50f, 0.26f, 0.f }      // squeal, see AddSqueal
	};
	static_assert(UE_ARRAY_COUNT(Recipes) == static_cast<int32>(EGunSound::Num));

	void AddLayer(TArray<float>& Mix, const FSoundRecipe& Recipe, int32 FirstSample, float Loudness, FRandomStream& Random)
	{
		const float Step = 1.f / GunSounds::SampleRate;
		const float Pitch = Random.FRandRange(0.94f, 1.06f);
		float ThumpPhase = 0.f;
		float Dull = 0.f;
		float DullEcho = 0.f;
		for (int32 Index = FirstSample; Index < Mix.Num(); ++Index)
		{
			const float Time = (Index - FirstSample) * Step;
			const float Noise = Random.FRandRange(-1.f, 1.f);

			// The noise gets duller while it fades: air swallows the high tones first
			const float Opening = FMath::Lerp(0.08f, 0.85f, Recipe.Bright) * FMath::Exp(-Time * 14.f) + 0.03f;
			Dull += (Noise - Dull) * FMath::Min(1.f, Opening);
			DullEcho += (Noise - DullEcho) * 0.07f;

			const float Tone = FMath::Lerp(Recipe.ThumpTo, Recipe.ThumpFrom, FMath::Exp(-Time * 28.f)) * Pitch;
			ThumpPhase += Tone * Step * UE_TWO_PI;

			const float EchoStart = FMath::Clamp(Time * 45.f, 0.f, 1.f);
			const float Crack = Dull * Recipe.Crack * FMath::Exp(-Time / Recipe.CrackFade) * 1.6f;
			const float Thump = FMath::Sin(ThumpPhase) * Recipe.Thump * FMath::Exp(-Time / Recipe.ThumpFade);
			const float Echo = DullEcho * Recipe.Echo * 4.f * EchoStart * FMath::Exp(-Time / Recipe.EchoFade);
			const float RingWave = FMath::Sin(Time * Recipe.RingTone * Pitch * UE_TWO_PI) + 0.6f * FMath::Sin(Time * Recipe.RingTone * Pitch * 1.52f * UE_TWO_PI);
			const float Ring = RingWave * Recipe.Ring * FMath::Exp(-Time / Recipe.RingFade);
			const float Attack = FMath::Min(1.f, Time * 4000.f);
			Mix[Index] += (Crack + Thump + Echo + Ring) * Attack * Loudness;
		}
	}

	/** Rubber that sticks and slips many hundred times a second: a few harsh tones that waver together, and some hiss. */
	void AddSqueal(TArray<float>& Mix, FRandomStream& Random)
	{
		const float Step = 1.f / GunSounds::SampleRate;
		const float Length = Mix.Num() * Step;
		const float Tone = Random.FRandRange(720.f, 840.f);
		float Phase = 0.f;
		float Waver = 0.f;
		float Hiss = 0.f;
		for (int32 Index = 0; Index < Mix.Num(); ++Index)
		{
			const float Time = Index * Step;
			const float Noise = Random.FRandRange(-1.f, 1.f);
			Waver += (Noise - Waver) * 0.004f;
			Hiss += (Noise - Hiss) * 0.25f;
			Phase += Tone * (1.f + 1.1f * Waver + 0.015f * FMath::Sin(Time * 41.f)) * Step * UE_TWO_PI;
			const float Tones = FMath::Sin(Phase) + 0.55f * FMath::Sin(Phase * 1.507f) + 0.35f * FMath::Sin(Phase * 2.02f) + 0.2f * FMath::Sin(Phase * 3.31f);
			// Two pieces that overlap by half are always equally loud together
			const float Shape = FMath::Square(FMath::Sin(Time / Length * UE_PI));
			Mix[Index] += (0.42f * Tones * (0.75f + 6.f * FMath::Abs(Waver)) + 0.5f * Hiss) * Shape;
		}
	}

	TArray<uint8> MakeSound(EGunSound Sound, int32 Version)
	{
		const FSoundRecipe& Recipe = Recipes[static_cast<int32>(Sound)];
		FRandomStream Random(1000 + static_cast<int32>(Sound) * 10 + Version);
		TArray<float> Mix;
		Mix.Init(0.f, FMath::RoundToInt32(Recipe.Length * GunSounds::SampleRate));
		if (Sound == EGunSound::Squeal)
		{
			AddSqueal(Mix, Random);
		}
		else
		{
			AddLayer(Mix, Recipe, 0, 1.f, Random);
		}
		if (Recipe.Again > 0.f)
		{
			AddLayer(Mix, Recipe, FMath::RoundToInt32(Recipe.Again * GunSounds::SampleRate), 0.8f, Random);
		}

		TArray<uint8> Bytes;
		Bytes.Reserve(Mix.Num() * 2);
		for (int32 Index = 0; Index < Mix.Num(); ++Index)
		{
			// Soft limit, and a clean end
			const float FadeOut = FMath::Min(1.f, (Mix.Num() - Index) / 900.f);
			const float Level = FMath::Tanh(Mix[Index] * 1.5f) * Recipe.Volume * FadeOut;
			const int16 Sample = static_cast<int16>(FMath::Clamp(Level, -1.f, 1.f) * 32000.f);
			Bytes.Add(static_cast<uint8>(Sample & 0xff));
			Bytes.Add(static_cast<uint8>((Sample >> 8) & 0xff));
		}
		return Bytes;
	}
}

const TArray<uint8>& GunSounds::Get(EGunSound Sound, int32 Version)
{
	static TArray<uint8> Ready[static_cast<int32>(EGunSound::Num)][NumVersions];
	const int32 Index = FMath::Abs(Version) % NumVersions;
	TArray<uint8>& Bytes = Ready[static_cast<int32>(Sound)][Index];
	if (Bytes.Num() == 0)
	{
		Bytes = MakeSound(Sound, Index);
	}
	return Bytes;
}
