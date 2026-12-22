// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

class UProceduralMeshComponent;

/** One colour of a model. */
struct FAutoModelSection
{
	uint32 Color; // 0xRRGGBB
	int32 FirstVertex;
	int32 NumVertices;
	int32 FirstIndex;
	int32 NumIndices;
};

/**
 * A low-poly model stored in the code itself (see the ModelData folder, made by Tools/Blender).
 * No Nanite, no textures, nothing to import in the editor.
 */
struct FAutoModel
{
	const int32* Positions; // x, y, z per vertex; multiply by Scale to get cm
	const int8* Normals;    // x, y, z per vertex; -127..127
	const uint8* Skin;      // bone A, bone B, weight of B (0..255) per vertex; null if it has no bones
	const int32* Indices;
	const FAutoModelSection* Sections;
	int32 NumSections;
	float Scale;
	int32 PaintSection;     // the car paint, or -1
};

struct FAutoBox
{
	float Center[3];
	float Size[3];
	float Yaw;
	float Pitch;
};

struct FAutoParkedCar
{
	float Location[3];
	float Yaw;
	uint32 Color;
};

namespace AutoModels
{
	const FAutoModel& CarBody();
	const FAutoModel& CarDoor();
	const FAutoModel& CarWheel();

	/** Reads one section as arrays the procedural mesh component understands. */
	void ReadSection(const FAutoModel& Model, int32 SectionIndex, TArray<FVector>& OutPositions, TArray<FVector>& OutNormals);

	/** Fills a mesh component with a model, one flat colour per section. No collision. */
	void Build(UProceduralMeshComponent* Target, const FAutoModel& Model);

	/** Gives one section a new colour (0xRRGGBB or linear). */
	void Paint(UProceduralMeshComponent* Target, int32 SectionIndex, const FLinearColor& Color);

	FLinearColor ToLinear(uint32 HexColor);
}
