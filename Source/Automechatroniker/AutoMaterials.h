// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UTexture2D;

/**
 * Materials and textures that need no .uasset files: pictures are read from the Art/Textures folder,
 * and the material graphs are built in code the first time they are needed.
 * Building graphs only works in the editor. Before we make a standalone game, they get saved as real assets.
 */
namespace AutoMaterials
{
	/** Loads a picture from Art/Textures, with smaller versions for the distance. Null if the file is missing. */
	UTexture2D* LoadTexture(const TCHAR* FileName);

	/** The same out of pixels, for the screen. Size x Size, a power of two. */
	UTexture2D* MakePicture(TArray<FColor> Pixels, int32 Size);

	/** A matt, lit material showing one texture. Null if something is missing (then use a flat colour). */
	UMaterialInterface* Textured(UObject* Owner, const TCHAR* FileName);

	/** Car paint that can be scratched down to the metal: the red part of the vertex colours is what is left of it. Null if missing. */
	UMaterialInterface* CarPaint(UObject* Owner, const FLinearColor& Color);

	/** Tinted car windows: see-through from the front, mirroring from the side. Null if missing. */
	UMaterialInterface* Glass();

	/** The same with a picture of cracks on it. */
	UMaterialInterface* CrackedGlass(UObject* Owner, const TCHAR* FileName);

	/** Glows by itself, see-through at the edges: smoke puffs. The parameter "Color" holds colour and strength. Null if missing. */
	UMaterialInterface* SoftPuff();

	/** Sprayed paint: lit, a soft round spot on every quad (UV 0..1). The vertex colours hold colour and strength. Null if missing. */
	UMaterialInterface* Paint();

	/**
	 * People: a painted texture that can get bloody and burnt. Vertex colours: the red part goes down = blood, the green part goes down = soot.
	 * White = as painted.
	 */
	UMaterialInterface* Person(UObject* Owner, const TCHAR* FileName);

	/**
	 * The same for somebody who can change single clothes: every part of the body comes from its own picture.
	 * PartsFile: says for every pixel which part it belongs to (30 x its number). Only for one person at a time.
	 */
	UMaterialInterface* PersonMix(UObject* Owner, const TCHAR* PartsFile, const TArray<const TCHAR*>& Files);

	/**
	 * Blood on the ground and on walls, cut out of T_Blood.jpg. Vertex colours: red = how far the spot has grown (0..1),
	 * green = how fresh it is (1 = wet), blue = flesh instead of blood. Null if missing.
	 */
	UMaterialInterface* Blood();
}
