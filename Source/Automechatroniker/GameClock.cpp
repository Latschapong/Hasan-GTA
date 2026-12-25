// Grand Theft Automechatroniker

#include "GameClock.h"

#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace
{
	TFunction<double(const UWorld* World)>& HourFinder()
	{
		static TFunction<double(const UWorld* World)> Finder;
		return Finder;
	}

	TAutoConsoleVariable<float> OfficeHourSetting(TEXT("auto.OfficeHour"), -1.f, TEXT("What time the offices believe it is, 0 to 24. Below 0: the clock of the game."));
}

void GameClock::SetFinder(const TFunction<double(const UWorld* World)>& Finder)
{
	HourFinder() = Finder;
}

double GameClock::GetHour(const UWorld* World)
{
	if (OfficeHourSetting.GetValueOnGameThread() >= 0.f)
	{
		return OfficeHourSetting.GetValueOnGameThread();
	}
	const double Hour = HourFinder() && World ? HourFinder()(World) : -1.0;
	return Hour >= 0.0 ? Hour : 14.0;
}

bool GameClock::IsNight(const UWorld* World)
{
	const double Hour = GetHour(World);
	return Hour < 6.5 || Hour >= 19.0;
}
