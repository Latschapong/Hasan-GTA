// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "IslandMesher.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;

/** Materials of the island, built in code like the ones in AutoMaterials (only works in the editor for now). */
namespace IslandMaterials
{
	/** Null if missing; then Unreal shows its grey default. */
	UMaterialInterface* Get(EIslandLayer Layer, UObject* Owner);

	/** The leaves once more, for tufts of grass that move in the wind. */
	UMaterialInterface* GetGrass(UObject* Owner);

	/** Dots that shine in the colours of their corners. The parameter Shine says how much. */
	UMaterialInterface* GetStars(UObject* Owner);

	constexpr double RainBox = 1800.0;   // cm, how wide and long; the material has the same number

	/** Falling drops, see AWeather::MakeRain. Parameters: Eye, Rain, Roofs. */
	UMaterialInterface* GetRain(UObject* Owner);

	/** Lets the windows of a layer (or the lamps in the plain one) shine. See AIslandMap::ShowNight. */
	void ShowNight(UMaterialInstanceDynamic& Material, EIslandLayer Layer, float Darkness, float LitWindows, float LitShops, float Sun);
}
