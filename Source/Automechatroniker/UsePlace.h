// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

class AActor;
class AHasanCharacter;

/** One thing in the world where Hasan can press E / D-pad right */
struct FUsePlace
{
	/** The place is gone when its owner is */
	TWeakObjectPtr<const AActor> Owner;
	/** What he can do right where he stands, or empty */
	TFunction<FString(const AHasanCharacter& Hasan)> GetHint;
	/** He presses the button. False: nothing here to do for him */
	TFunction<bool(AHasanCharacter& Hasan)> Use;
	/** 0..1: how far he is with it, or below 0. May be left out */
	TFunction<float()> GetPart;
};

/** Locks, fridges, fuse boxes: whatever has a button tells it here once, and the screen and the button find it. */
namespace UsePlaces
{
	void Add(const FUsePlace& Place);

	/** The hint of the first place that has one, or empty. OutPart: see FUsePlace::GetPart */
	FString FindHint(const AHasanCharacter& Hasan, float& OutPart);

	bool Use(AHasanCharacter& Hasan);
}
