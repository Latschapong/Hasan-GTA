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
	Explosion,
	/** A rocket leaves the tube */
	Rocket,
	/** A grenade flies out of the hand */
	Throw,
	/** A grenade hits the ground */
	Bounce,
	/** Sticky bombs: ready, and about to go off */
	Beep,
	Flashbang,
	/** What is left in the ears after a flashbang */
	Ringing,
	/** A tyre is shot */
	TyreBang,
	/** Half a second of squealing rubber, soft at both ends */
	Squeal,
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
