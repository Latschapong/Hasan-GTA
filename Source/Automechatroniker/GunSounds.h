// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

enum class EGunSound : uint8
{
	Pistol,
	Smg,
	Shotgun,
	Rifle,
	/** Magazine in and out, empty gun, slide */
	Click,
	Pump,
	HitMetal,
	HitGlass,
	Num
};

/**
 * The sounds of the guns, calculated from noise and falling tones when they are needed for the first time.
 * No recordings, nothing to import.
 */
namespace GunSounds
{
	inline constexpr int32 SampleRate = 44100;

	/** One sound as 16 bit mono samples. Every sound exists in a few versions, so that a burst does not sound like a machine. */
	const TArray<uint8>& Get(EGunSound Sound, int32 Version);
}
