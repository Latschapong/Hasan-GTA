// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"

class UCanvas;

/**
 * Lines and shapes for the maps, in screen pixels. The HUD has no anti-aliasing, so every edge fades out over one pixel here.
 * Nothing is drawn outside of the box. Everything is collected first and drawn in one go.
 */
class FMapShapes
{
public:
	explicit FMapShapes(const FBox2D& InBox) : Box(InBox) {}

	/** A line through all points, with round ends. */
	void Line(TConstArrayView<FVector2D> Points, float Width, const FLinearColor& Color);
	/** Without dents; the corners in any direction. */
	void Polygon(TConstArrayView<FVector2D> Corners, const FLinearColor& Color);
	void Disc(const FVector2D& Middle, float Radius, const FLinearColor& Color);

	void Draw(UCanvas& Canvas);

private:
	struct FCorner
	{
		FVector2D Place;
		float Alpha;
	};

	/** Three or four corners, cut off at the border of the box. */
	void Add(TConstArrayView<FCorner> Corners, const FLinearColor& Color);

	FBox2D Box;
	TArray<FCanvasUVTri> Triangles;
};
