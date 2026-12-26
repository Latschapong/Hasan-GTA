// Grand Theft Automechatroniker

#include "BodyWounds.h"

void FBodyWounds::Add(const FVector& Place, float Size, bool bStain)
{
	if (Wounds.Num() >= MostWounds)
	{
		if (bStain)
		{
			return;
		}
		Wounds.RemoveAt(0);
	}
	FWound Wound;
	Wound.Place = Place;
	// Cloth soaks up more than the hole itself: from across the street it has to be seen
	Wound.Size = bStain ? Size : Size * 1.5f + 1.5f;
	Wound.Run = 0.f;
	Wound.MostRun = bStain ? 0.f : Size * FMath::FRandRange(5.f, 11.f);
	Wound.bStain = bStain;
	Wounds.Add(Wound);
}

void FBodyWounds::Clear()
{
	Wounds.Reset();
}

bool FBodyWounds::Update(float DeltaTime)
{
	bool bMoved = false;
	for (FWound& Wound : Wounds)
	{
		if (Wound.Run < Wound.MostRun)
		{
			Wound.Run = FMath::Min(Wound.MostRun, Wound.Run + DeltaTime * 7.f * (1.05f - Wound.Run / Wound.MostRun));
			bMoved = true;
		}
	}
	return bMoved;
}

float FBodyWounds::GetBlood(const FVector& Place, int32 Vertex) const
{
	const float Rough = GetRoughness(Vertex);
	float Blood = 0.f;
	for (const FWound& Wound : Wounds)
	{
		const FVector Way = Place - Wound.Place;
		// Runs down in a tongue that gets narrower
		const double Below = FMath::Clamp(-Way.Z, 0.0, static_cast<double>(Wound.Run));
		const double Wide = Wound.Size * (1.0 - 0.55 * Below / FMath::Max(1.f, Wound.MostRun));
		const double Far = FVector(Way.X, Way.Y, Way.Z + Below).Size() / Wide;
		Blood = FMath::Max(Blood, FMath::Clamp(static_cast<float>(1.75 - Far) * Rough, 0.f, 1.f) * (Wound.bStain ? 0.72f : 1.f));
	}
	return Blood;
}
