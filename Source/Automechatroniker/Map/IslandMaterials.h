// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "IslandMesher.h"

class UMaterialInterface;

/** Materials of the island, built in code like the ones in AutoMaterials (only works in the editor for now). */
namespace IslandMaterials
{
	/** Null if missing; then Unreal shows its grey default. */
	UMaterialInterface* Get(EIslandLayer Layer, UObject* Owner);

	/** The leaves once more, for tufts of grass that move in the wind. */
	UMaterialInterface* GetGrass(UObject* Owner);
}
