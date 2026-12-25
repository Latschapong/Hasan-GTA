// Grand Theft Automechatroniker

#include "Water.h"

namespace
{
	using FWaterFinder = TFunction<bool(const UWorld* World, const FVector& Place, double& OutSurface)>;

	FWaterFinder& WaterFinder()
	{
		static FWaterFinder Finder;
		return Finder;
	}
}

void Water::SetFinder(const TFunction<bool(const UWorld* World, const FVector& Place, double& OutSurface)>& Finder)
{
	WaterFinder() = Finder;
}

bool Water::Find(const UWorld* World, const FVector& Place, double& OutSurface)
{
	return World && WaterFinder() && WaterFinder()(World, Place, OutSurface);
}

double Water::GetDepth(const UWorld* World, const FVector& Place)
{
	double Surface = 0.0;
	return Find(World, Place, Surface) ? FMath::Max(0.0, Surface - Place.Z) : 0.0;
}
