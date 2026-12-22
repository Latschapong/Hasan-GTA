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
 * No Nanite, nothing to import in the editor. A model has flat colours, or one painted texture.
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
	const uint16* UVs;      // u, v per vertex, 65535 = 1; null if it has no texture
	const TCHAR* Texture;   // file in Art/Textures, or null: every section has its flat colour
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
	/** Side: 0 = driver's door (left), 1 = passenger door */
	const FAutoModel& CarDoor(int32 Side);
	const FAutoModel& CarWheel();

	/** Reads one section as arrays the procedural mesh component understands. */
	void ReadSection(const FAutoModel& Model, int32 SectionIndex, TArray<FVector>& OutPositions, TArray<FVector>& OutNormals);

	/** The windows of the car are see-through; each has its own colour in the model (front, rear, left, right). */
	inline constexpr uint32 FirstWindowColor = 0x1c2a33;
	inline constexpr int32 NumWindows = 4;

	/** Fills a mesh component with a model: painted with its texture, or one flat colour per section. No collision. */
	void Build(UProceduralMeshComponent* Target, const FAutoModel& Model);

	/** Gives one section a new colour (0xRRGGBB or linear). */
	void Paint(UProceduralMeshComponent* Target, int32 SectionIndex, const FLinearColor& Color);

	FLinearColor ToLinear(uint32 HexColor);
}
