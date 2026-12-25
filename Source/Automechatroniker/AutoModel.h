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

/** Where a line meets a model. All in the world. */
struct FModelHit
{
	FVector Point = FVector::ZeroVector;
	/** Points towards the start of the line */
	FVector Normal = FVector::ZeroVector;
	double Distance = 0.0;
	int32 Section = -1;
};

namespace AutoModels
{
	const FAutoModel& CarBody();
	/** Side: 0 = driver's door (left), 1 = passenger door */
	const FAutoModel& CarDoor(int32 Side);
	const FAutoModel& CarBonnet();
	/** The rear window in its frame with the spoiler; opens the trunk */
	const FAutoModel& CarHatch();
	/** End: 0 = front, 1 = back */
	const FAutoModel& CarBumper(int32 End);
	const FAutoModel& CarWheel();
	/** Kind: 0 pistol, 1 SMG, 2 shotgun, 3 assault rifle, 4 grenade, 5 flashbang, 6 sticky bomb, 7 rocket launcher, 8 pipe wrench, 9 wheel brace, 10 a rocket in flight */
	const FAutoModel& Weapon(int32 Kind);
	/** Kind: 0 bottle, 1 brick, 2 traffic cone */
	const FAutoModel& Throwable(int32 Kind);
	/** The police helicopter. Part: 0 body, 1 main rotor, 2 tail rotor, 3 searchlight */
	const FAutoModel& Helicopter(int32 Part);

	/** Parts of a gun with a job: the slide or the pump moves back with every shot, and the magazine comes out to reload. */
	inline constexpr uint32 GunSlideColor = 0x474b52;
	inline constexpr uint32 GunPumpColor = 0x6e4528;
	inline constexpr uint32 GunMagazineColor = 0x2a2b30;
	inline constexpr uint32 GunRocketColor = 0x56603a;
	/** The label of the spray can: shows the colour that is in it */
	inline constexpr uint32 SprayLabelColor = 0xb8231d;

	/** Reads one section as arrays the procedural mesh component understands. */
	void ReadSection(const FAutoModel& Model, int32 SectionIndex, TArray<FVector>& OutPositions, TArray<FVector>& OutNormals);

	/** The windows of the car are see-through; each has its own colour in the model (front, rear, left, right). */
	inline constexpr uint32 FirstWindowColor = 0x1c2a33;
	inline constexpr int32 NumWindows = 6;

	/** Head lamps, tail lamps and indicators, always left and right: each has its own colour too, so it can break by itself. */
	inline constexpr int32 NumLamps = 6;
	inline constexpr uint32 LampColors[NumLamps] = { 0xe9ecde, 0xd98120, 0x8e0f13, 0x8e0f14, 0xd98121, 0xd98122 };

	/** Painted sheet metal of the car (paint, stripes, the grey fender)? The other sections are plastic, glass and so on. */
	bool IsBodywork(uint32 Color);

	/** Fills a mesh component with a model: painted with its texture, or one flat colour per section. No collision. */
	void Build(UProceduralMeshComponent* Target, const FAutoModel& Model);

	/** A plain box around the middle in one colour. Half: half of its size (cm) */
	void BuildBox(UProceduralMeshComponent* Target, const FVector& Half, const FLinearColor& Color);

	/** Gives one section a new colour (0xRRGGBB or linear). */
	void Paint(UProceduralMeshComponent* Target, int32 SectionIndex, const FLinearColor& Color);

	/** Gives the bodywork of a car part its paint, which can be scratched off (see AutoMaterials::CarPaint). */
	void PaintBodywork(UProceduralMeshComponent* Target, const FAutoModel& Model, const FLinearColor& PaintColor);

	/** After a fire: soot on everything but the glass. */
	void Burn(UProceduralMeshComponent* Target, const FAutoModel& Model);

	/** First visible triangle on the way from Start to End that is nearer than MaxDistance. Our models have no collision of their own. */
	bool FindHit(UProceduralMeshComponent* Target, const FVector& Start, const FVector& End, double MaxDistance, FModelHit& OutHit);

	FLinearColor ToLinear(uint32 HexColor);
}
