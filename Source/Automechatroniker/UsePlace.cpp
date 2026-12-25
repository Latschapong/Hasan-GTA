// Grand Theft Automechatroniker

#include "UsePlace.h"
#include "HasanVelo.h"
#include "HasanChute.h"
#include "HasanCharacter.h"

#include "Engine/World.h"
#include "GameFramework/Controller.h"

namespace
{
	TArray<FUsePlace>& KnownUsePlaces()
	{
		static TArray<FUsePlace> Places;
		return Places;
	}

	bool IsUseful(const FUsePlace& Place, const AHasanCharacter& Hasan)
	{
		return Place.Owner.IsValid() && Place.Owner->GetWorld() == Hasan.GetWorld();
	}
}

void UsePlaces::Add(const FUsePlace& Place)
{
	TArray<FUsePlace>& Places = KnownUsePlaces();
	Places.RemoveAll([](const FUsePlace& Each) { return !Each.Owner.IsValid(); });
	Places.Add(Place);
}

FString UsePlaces::FindHint(const AHasanCharacter& Hasan, float& OutPart)
{
	OutPart = -1.f;
	if (!Hasan.GetController() || Hasan.IsFrozen() || Hasan.Velo->IsRiding() || Hasan.Chute->IsFlying())
	{
		return FString(); // sits in a car or on a bicycle, or only watches
	}
	for (const FUsePlace& Place : KnownUsePlaces())
	{
		if (!IsUseful(Place, Hasan))
		{
			continue;
		}
		const FString Hint = Place.GetHint(Hasan);
		if (!Hint.IsEmpty())
		{
			OutPart = Place.GetPart ? Place.GetPart() : -1.f;
			return Hint;
		}
	}
	return FString();
}

bool UsePlaces::Use(AHasanCharacter& Hasan)
{
	if (Hasan.Velo->IsRiding() || Hasan.Chute->IsFlying())
	{
		return false; // first he has to get off
	}
	// A place may add another one while it is used: go through a copy
	const TArray<FUsePlace> Places = KnownUsePlaces();
	for (const FUsePlace& Place : Places)
	{
		if (IsUseful(Place, Hasan) && Place.Use(Hasan))
		{
			return true;
		}
	}
	return false;
}
