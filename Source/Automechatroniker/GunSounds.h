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
	/** A fist, a fist with the whole body behind it, a tool, and the arm on its way */
	Punch,
	PunchHeavy,
	ToolHit,
	Swing,
	/** A bullet in a body */
	Flesh,
	/** Something comes off */
	Splat,
	/** A body hits the ground */
	Thud,
	/** A neck */
	Crack,
	ScreamMale,
	ScreamFemale,
	PainMale,
	/** An engine that does not want to start */
	EngineCough,
	/** Two wires */
	Zap,
	/** Petrol catches fire */
	Ignite,
	/** A bullet in something that is no car and no person, and one that whistles away */
	HitStone,
	HitWood,
	HitSoil,
	Ricochet,
	/** A phone in a pocket */
	Buzz,
	/** A rubber duck under a shoe, and somebody who is asleep */
	Squeak,
	Snore,
	/** A mouth full of kebab, and meat close to the fire */
	Bite,
	Sizzle,
	/** The little ball in a spray can, and somebody who has breathed in what comes out of it */
	Shake,
	Cough,
	/** The gun of a tank */
	Cannon,
	/** Something heavy falls into the water, an arm goes through it, and somebody who has not breathed for a while */
	Splash,
	Stroke,
	Gasp,
	/** A bicycle: its bell, and when it falls over */
	Bell,
	VeloCrash,
	/** A parachute comes out of its bag */
	ChuteOpen,
	Num
};

/**
 * The sounds of the guns and other short ones, calculated from noise and falling tones when they are needed for the first time.
 * Tyres, engine, blows and voices are recordings, see Art/Sounds/README.md.
 */
namespace GunSounds
{
	inline constexpr int32 SampleRate = 44100;

	/** One sound as 16 bit mono samples. Every sound exists in a few versions, so that a burst does not sound like a machine. */
	const TArray<uint8>& Get(EGunSound Sound, int32 Version);
	/** The same shot with a silencer: the bang without its sharp half, and shorter */
	const TArray<uint8>& GetMuffled(EGunSound Sound, int32 Version);

	/** The samples of a recording in Art/Sounds (WAV, 16 bit, mono, 44.1 kHz), without its header. Empty if there is no such file. */
	TArray<uint8> ReadRecording(const TCHAR* Name);
}
