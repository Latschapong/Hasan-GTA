// Grand Theft Automechatroniker

#include "GunSounds.h"
#include "Automechatroniker.h"

#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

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
		{ 1.10f, 0.80f, 0.022f, 1.10f, 0.055f, 140.f, 55.f, 0.40f, 0.30f, 0.00f, 0.01f, 0.f, 0.45f, 0.58f, 0.f }       // tyre bang, and the air
	};
	// Everything from Punch on is a recording
	static_assert(UE_ARRAY_COUNT(Recipes) == static_cast<int32>(EGunSound::Punch));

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

	TArray<uint8> MakeSound(EGunSound Sound, int32 Version)
	{
		// A missing recording: just a rush of air
		const FSoundRecipe& Recipe = Recipes[static_cast<int32>(Sound >= EGunSound::Punch ? EGunSound::Throw : Sound)];
		FRandomStream Random(1000 + static_cast<int32>(Sound) * 10 + Version);
		TArray<float> Mix;
		Mix.Init(0.f, FMath::RoundToInt32(Recipe.Length * GunSounds::SampleRate));
		AddLayer(Mix, Recipe, 0, 1.f, Random);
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

TArray<uint8> GunSounds::ReadRecording(const TCHAR* Name)
{
	const FString Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("Art/Sounds"), FString(Name) + TEXT(".wav"));
	TArray<uint8> File;
	TArray<uint8> Samples;
	if (!FFileHelper::LoadFileToArray(File, *Path))
	{
		UE_LOG(LogAuto, Warning, TEXT("Sound not found: %s"), *Path);
		return Samples;
	}
	const auto Number = [&File](int32 At) { return static_cast<int32>(File[At] | (File[At + 1] << 8) | (File[At + 2] << 16) | (File[At + 3] << 24)); };
	// A WAV file is a row of blocks: four letters, the size, the content. The samples are in the block "data"
	int32 At = 12;
	while (At + 8 <= File.Num())
	{
		const int32 Size = Number(At + 4);
		if (Size < 0)
		{
			break;
		}
		if (File[At] == 'd' && File[At + 1] == 'a' && File[At + 2] == 't' && File[At + 3] == 'a')
		{
			const int32 NumBytes = FMath::Min(Size, File.Num() - At - 8) & ~1;
			Samples.Append(File.GetData() + At + 8, NumBytes);
			break;
		}
		At += 8 + Size + (Size & 1);
	}
	return Samples;
}

const TArray<uint8>& GunSounds::GetMuffled(EGunSound Sound, int32 Version)
{
	static TArray<uint8> Ready[static_cast<int32>(EGunSound::Num)][NumVersions];
	TArray<uint8>& Bytes = Ready[static_cast<int32>(Sound)][FMath::Abs(Version) % NumVersions];
	if (Bytes.Num() == 0)
	{
		Bytes = Get(Sound, Version);
		int16* const Samples = reinterpret_cast<int16*>(Bytes.GetData());
		const int32 Count = Bytes.Num() / 2;
		// Two times the same soft filter at about 1100 Hz, and nothing rings on in the street
		constexpr float Share = 0.145f;
		float First = 0.f;
		float Second = 0.f;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			First += (Samples[Index] - First) * Share;
			Second += (First - Second) * Share;
			const float Hiss = 0.1f * (Samples[Index] - First);
			const float Fade = FMath::Exp(-9.f * Index / SampleRate);
			Samples[Index] = static_cast<int16>(FMath::Clamp((1.5f * Second + Hiss) * Fade, -32000.f, 32000.f));
		}
	}
	return Bytes;
}

const TArray<uint8>& GunSounds::Get(EGunSound Sound, int32 Version)
{
	static TArray<uint8> Ready[static_cast<int32>(EGunSound::Num)][NumVersions];
	const int32 Index = FMath::Abs(Version) % NumVersions;
	TArray<uint8>& Bytes = Ready[static_cast<int32>(Sound)][Index];
	if (Bytes.Num() == 0)
	{
		if (Sound == EGunSound::TyreBang)
		{
			Bytes = ReadRecording(TEXT("TyreBurst"));
		}
		else if (Sound >= EGunSound::Punch)
		{
			// Three recordings of each, of the fire and the phone only one
			static const TCHAR* const Names[] = { TEXT("Punch"), TEXT("PunchHeavy"), TEXT("ToolHit"), TEXT("Swing"), TEXT("Flesh"), TEXT("Splat"), TEXT("Thud"), TEXT("Crack"), TEXT("ScreamMale"), TEXT("ScreamFemale"), TEXT("PainMale"), TEXT("EngineCough"), TEXT("Zap"), TEXT("Ignite"),
				TEXT("HitStone"), TEXT("HitWood"), TEXT("HitSoil"), TEXT("Ricochet"), TEXT("Buzz"), TEXT("Squeak"), TEXT("Snore"), TEXT("Bite"), TEXT("Sizzle"), TEXT("Shake"), TEXT("Cough"), TEXT("Cannon"), TEXT("Splash"), TEXT("Stroke"), TEXT("Gasp"), TEXT("Bell"), TEXT("VeloCrash"), TEXT("ChuteOpen") };
			static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(EGunSound::Num) - static_cast<int32>(EGunSound::Punch));
			const TCHAR* Name = Names[static_cast<int32>(Sound) - static_cast<int32>(EGunSound::Punch)];
			Bytes = ReadRecording(Sound == EGunSound::Ignite || Sound == EGunSound::Buzz ? Name : *FString::Printf(TEXT("%s%d"), Name, Index + 1));
		}
		if (Bytes.Num() == 0)
		{
			Bytes = MakeSound(Sound, Index);
		}
	}
	return Bytes;
}
