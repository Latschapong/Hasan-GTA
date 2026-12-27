// Grand Theft Automechatroniker

#include "CarDamage.h"
#include "AutoMaterials.h"
#include "AutoModel.h"
#include "BulletMarks.h"
#include "CrashEffects.h"
#include "HasanCar.h"
#include "HasanSkills.h"
#include "LoosePart.h"
#include "PaintMarks.h"
#include "StreetFire.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
	/** Slower knocks than this (cm/s) leave no mark */
	constexpr float HarmlessSpeed = 160.f;
	/** Deepest dent of one crash (cm) */
	constexpr float DeepestDent = 38.f;
	constexpr float CrackedAt = 0.42f;

	/** Added up dents (cm) after which a bumper hangs, a bumper falls off, the bonnet springs open and the bonnet flies away */
	constexpr float BumperHangs = 11.f;
	constexpr float BumperFalls = 34.f;
	constexpr float BonnetOpens = 7.f;
	constexpr float BonnetFlies = 66.f;
	constexpr float HangAngle = 6.5f;

	/** The bonnet: hinges at the windscreen, front edge at the nose */
	constexpr double BonnetBack = 81.5;
	constexpr double BonnetFront = 189.4;
	constexpr double BonnetHeight = 25.0;
	constexpr int32 NumEdgePoints = 17;
	constexpr double EdgeStep = 10.0;

	/** Lamps, plates and the like. Color: only this section belongs to it, 0 = all but the bodywork */
	struct FZoneBox
	{
		ECarPart Part;
		FVector Middle;
		FVector Half;
		uint32 Color;
	};
	const FZoneBox ZoneBoxes[] = {
		// The first ones are the lamps, in the order of AutoModels::LampColors
		{ ECarPart::Body, FVector(200.0, -60.0, -4.9), FVector(9.0, 9.0, 9.0), 0 },
		{ ECarPart::Body, FVector(200.0, 60.0, -4.9), FVector(9.0, 9.0, 9.0), 0 },
		{ ECarPart::Body, FVector(-199.0, -60.0, 2.6), FVector(6.0, 14.0, 10.0), 0 },
		{ ECarPart::Body, FVector(-199.0, 60.0, 2.6), FVector(6.0, 14.0, 10.0), 0 },
		{ ECarPart::Body, FVector(195.5, -72.0, -4.9), FVector(5.6, 4.6, 6.6), 0xd98121 },
		{ ECarPart::Body, FVector(195.5, 72.0, -4.9), FVector(5.6, 4.6, 6.6), 0xd98122 },
		{ ECarPart::Body, FVector(203.5, 0.0, -4.9), FVector(3.5, 48.5, 9.0), 0 }, // the grille
		{ ECarPart::Body, FVector(-202.5, 22.0, 11.6), FVector(4.0, 34.0, 9.0), 0xb9bcc3 }, // the lettering
		{ ECarPart::Body, FVector(-203.0, 48.0, -38.0), FVector(14.0, 8.0, 8.0), 0 },
		{ ECarPart::BumperFront, FVector(212.5, 0.0, -24.4), FVector(2.4, 26.0, 7.0), 0 },
		{ ECarPart::BumperRear, FVector(-212.5, 0.0, -24.4), FVector(2.4, 26.0, 7.0), 0 },
	};
	constexpr int32 NumZones = UE_ARRAY_COUNT(ZoneBoxes);
	/** The chrome rings around the head lamps, left and right */
	constexpr uint32 LampRings[] = { 0xb9bcc1, 0xb9bcc2 };
	/** How far the second and third point of a zone are from its middle (cm) */
	constexpr double ZoneArm = 8.0;

	double Smooth(double From, double To, double X)
	{
		const double T = FMath::Clamp((X - From) / (To - From), 0.0, 1.0);
		return T * T * (3.0 - 2.0 * T);
	}

	/** Goes up and down in straight lines between -1 and 1: metal bends in sharp edges, not in soft waves */
	double Zigzag(double X)
	{
		const double Part = X - FMath::FloorToDouble(X);
		return 1.0 - 4.0 * FMath::Abs(Part - 0.5);
	}

	/** How far the metal at this place can move (cm): the ends crumple, the cabin holds, and nothing gets into the wheels. */
	FVector GetLimits(const FVector& Rest)
	{
		const double X = FMath::Abs(Rest.X);
		const double High = FMath::Clamp((Rest.Z - 6.0) / 16.0, 0.0, 1.0); // above the wheels?
		const double Along = FMath::Lerp(FMath::Clamp((X - 160.0) * 0.8, 1.5, 40.0), FMath::Clamp((X - 95.0) * 0.36, 4.0, 40.0), High);
		const double NearWheel = FMath::Clamp((56.0 - FMath::Abs(X - 125.0)) / 14.0, 0.0, 1.0) * (1.0 - High);
		const double Sideways = FMath::Lerp(Rest.Z > 28.0 ? 8.0 : 13.0, 2.0, NearWheel);
		return FVector(Along, Sideways, Rest.Z > 28.0 ? 13.0 : 7.0);
	}
}

void UCarDamageComponent::Setup(const TArray<UProceduralMeshComponent*>& Meshes)
{
	using AutoModels::FirstWindowColor;
	using AutoModels::NumWindows;

	const FAutoModel* Models[] = { &AutoModels::CarBody(), &AutoModels::CarDoor(0), &AutoModels::CarDoor(1),
		&AutoModels::CarBonnet(), &AutoModels::CarBumper(0), &AutoModels::CarBumper(1), &AutoModels::CarHatch() };
	Parts.Reset();
	Zones.Reset();
	Windows.Reset();
	Bonnet = FSwingingPart();
	bPropped = bPropMoves = false;
	Bumpers[0] = Bumpers[1] = FSwingingPart();
	for (bool& bBroken : bLampBroken)
	{
		bBroken = false;
	}
	bBurnt = bTankLeaks = false;
	EndHurt[0] = EndHurt[1] = Amount = EngineHurt = 0.f;
	Parts.SetNum(static_cast<int32>(ECarPart::Num));
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		Parts[Index].Mesh = Meshes[Index];
		Parts[Index].Model = Models[Index];
	}
	Parts[static_cast<int32>(ECarPart::DoorLeft)].Offset = HasanCarShape::DoorHinges[0];
	Parts[static_cast<int32>(ECarPart::DoorRight)].Offset = HasanCarShape::DoorHinges[1];
	Zones.SetNum(NumZones);
	BonnetEdge.Init(FVector::ZeroVector, NumEdgePoints);
	Seed = FVector(FMath::FRandRange(0.0, 90.0), FMath::FRandRange(0.0, 90.0), 0.0);

	// Unreal only prepares a material that is drawn somewhere: a speck of it hides under the bonnet
	UProceduralMeshComponent* BodyMesh = GetMesh(ECarPart::Body);
	Cracks = AutoMaterials::CrackedGlass(BodyMesh, TEXT("T_Cracks.jpg"));
	if (Cracks)
	{
		const int32 Speck = Parts[0].Model->NumSections;
		const TArray<FVector> Corners = { FVector(126.0, 6.0, -20.0), FVector(126.0, 6.2, -20.0), FVector(126.0, 6.0, -19.8) };
		const TArray<FVector> Up = { FVector(0.0, 0.0, 1.0), FVector(0.0, 0.0, 1.0), FVector(0.0, 0.0, 1.0) };
		const TArray<int32> Triangle = { 0, 1, 2 };
		BodyMesh->CreateMeshSection(Speck, Corners, Triangle, Up, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
		BodyMesh->SetMaterial(Speck, Cracks);
	}

	const FVector Middles[NumWindows] = { FVector(52.0, 0.0, 50.0), FVector(-164.0, 0.0, 48.0), FVector(-105.0, -67.0, 48.0), FVector(-105.0, 67.0, 48.0),
		FVector(0.0, -67.0, 48.0), FVector(0.0, 67.0, 48.0) };
	Windows.SetNum(NumWindows);
	for (const ECarPart Kind : { ECarPart::Body, ECarPart::Hatch, ECarPart::DoorLeft, ECarPart::DoorRight })
	{
		const FAutoModel& Model = *Parts[static_cast<int32>(Kind)].Model;
		for (int32 Section = 0; Section < Model.NumSections; ++Section)
		{
			const uint32 Color = Model.Sections[Section].Color;
			if (Color >= FirstWindowColor && Color < FirstWindowColor + NumWindows)
			{
				const int32 Index = static_cast<int32>(Color - FirstWindowColor);
				Windows[Index].Part = Kind;
				Windows[Index].Section = Section;
				Windows[Index].Middle = Middles[Index];
			}
		}
	}
}

void UCarDamageComponent::SetBumperSection(int32 End, int32 SectionIndex, const TArray<FVector>& Positions, const TArray<FVector>& Normals, const TArray<int32>& Triangles)
{
	FDentedPart& Part = Parts[static_cast<int32>(End == 0 ? ECarPart::BumperFront : ECarPart::BumperRear)];
	if (Part.Sections.Num() > 0)
	{
		return; // has dents already
	}
	Part.NewSection = SectionIndex;
	Part.NewPositions = Positions;
	Part.NewNormals = Normals;
	UMaterialInterface* Material = Part.Mesh->GetMaterial(SectionIndex);
	Part.Mesh->CreateMeshSection(SectionIndex, Positions, Triangles, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
	Part.Mesh->SetMaterial(SectionIndex, Material);
}

void UCarDamageComponent::ReadModels()
{
	for (int32 PartIndex = 0; PartIndex < Parts.Num(); ++PartIndex)
	{
		FDentedPart& Part = Parts[PartIndex];
		if (Part.Sections.Num() > 0)
		{
			continue;
		}
		const ECarPart Kind = static_cast<ECarPart>(PartIndex);
		const bool bBumper = Kind == ECarPart::BumperFront || Kind == ECarPart::BumperRear;
		Part.Sections.SetNum(Part.Model->NumSections);
		for (int32 Index = 0; Index < Part.Sections.Num(); ++Index)
		{
			FDentedSection& Section = Part.Sections[Index];
			const uint32 Color = Part.Model->Sections[Index].Color;
			AutoModels::ReadSection(*Part.Model, Index, Section.RestPositions, Section.RestNormals);
			if (Index == Part.NewSection)
			{
				Section.RestPositions = Part.NewPositions;
				Section.RestNormals = Part.NewNormals;
			}
			Section.Positions = Section.RestPositions;
			Section.Normals = Section.RestNormals;
			const int32 Count = Section.RestPositions.Num();
			Section.Crush.Init(FVector::ZeroVector, Count);
			Section.Wear.Init(0.f, Count);
			Section.Zones.Init(-1, Count);
			Section.Colors.Init(FColor::White, Count);
			Section.bWindow = Color >= AutoModels::FirstWindowColor && Color < AutoModels::FirstWindowColor + AutoModels::NumWindows;
			Section.bFolds = !bBumper && !Section.bWindow;

			const bool bBodywork = !bBumper && AutoModels::IsBodywork(Color);
			bool bOwnZone = false;
			for (const FZoneBox& Box : ZoneBoxes)
			{
				bOwnZone |= Box.Color != 0 && Box.Color == Color;
			}
			for (int32 Vertex = 0; Vertex < Count; ++Vertex)
			{
				const FVector Rest = Section.RestPositions[Vertex] + Part.Offset;
				// Lays the picture of the scratches over the car: from the side it runs along the car, on top across
				Section.UVs.Add(FVector2D((Rest.X + Rest.Y * 0.6) / 95.0, (Rest.Z + Rest.Y * 0.8) / -95.0));
				for (int32 Zone = 0; Zone < NumZones && !bBodywork; ++Zone)
				{
					const FZoneBox& Box = ZoneBoxes[Zone];
					const FVector Away = Rest - Box.Middle;
					if (Box.Part == Kind && (bOwnZone ? Box.Color == Color : Box.Color == 0)
						&& FMath::Abs(Away.X) <= Box.Half.X && FMath::Abs(Away.Y) <= Box.Half.Y && FMath::Abs(Away.Z) <= Box.Half.Z)
					{
						Section.Zones[Vertex] = static_cast<int8>(Zone);
						break;
					}
				}
			}
		}
	}
}

double UCarDamageComponent::AddCrush(FVector& Crush, const FVector& Rest, const FCrashPush& Push)
{
	const FVector FromPoint = Rest + Crush - Push.Point;
	const double Beside = FMath::Max(0.0, FMath::Abs(FVector::DotProduct(FromPoint, Push.Across)) - Push.HalfWidth);
	const double Above = FMath::Max(0.0, FMath::Abs(FromPoint.Z) - 22.0);
	// Beside the hit the metal is pulled along: a straight slope with a rounded end
	const double Reach = 44.0 + 0.9 * Push.Depth;
	const double Pulled = FMath::Max(0.0, 1.0 - Beside / Reach);
	const double Depth = Push.Depth * Pulled * (0.55 + 0.45 * Pulled) * FMath::Exp(-(Above * Above) / (55.0 * 55.0));
	const double Behind = FVector::DotProduct(FromPoint, Push.Inwards);
	const double Zone = 3.0 * Depth + 6.0; // the metal behind the dent is squeezed together this far
	if (Depth < 0.15 || Behind >= Zone)
	{
		return 0.0;
	}

	// In front everything is pressed flat against the thing that was hit; behind it the push fades away.
	// Nothing overtakes anything else, so parts that lie on each other stay that way
	const double Kept = FMath::Abs(Push.Inwards.X) > 0.7 ? 0.12 : 0.4;
	const double Moved = Behind < Depth
		? Depth + Kept * FMath::Max(Behind, -6.0)
		: FMath::Lerp(Depth * (1.0 + Kept), Zone, (Behind - Depth) / (Zone - Depth));
	const FVector Wanted = Crush + Push.Inwards * FMath::Max(0.0, Moved - Behind);
	const FVector Limit = GetLimits(Rest);
	Crush = FVector(
		FMath::Clamp(Wanted.X, -Limit.X, Limit.X),
		FMath::Clamp(Wanted.Y, -Limit.Y, Limit.Y),
		FMath::Clamp(Wanted.Z, -Limit.Z, Limit.Z));
	return Behind < Depth + 1.0 ? FMath::Clamp(Depth / 12.0, 0.0, 1.0) : 0.0;
}

double UCarDamageComponent::GetFrontPush(double Y) const
{
	const double Place = FMath::Clamp(Y / EdgeStep + (NumEdgePoints - 1) / 2, 0.0, NumEdgePoints - 1.001);
	const int32 Index = FMath::FloorToInt32(Place);
	return FMath::Max(0.0, -FMath::Lerp(BonnetEdge[Index].X, BonnetEdge[Index + 1].X, Place - Index));
}

FVector UCarDamageComponent::Buckle(const FVector& Rest, const FVector& Crush) const
{
	// Nose and tail do not end up as flat as a wall. The same for everything that lies behind each other
	const double Deep = FMath::Min(5.0, 0.2 * FMath::Abs(Crush.X)) * Smooth(168.0, 190.0, FMath::Abs(Rest.X));
	return FVector((Rest.X > 0.0 ? -Deep : Deep) * FMath::PerlinNoise3D(FVector(0.0, Rest.Y * 0.031, Rest.Z * 0.04) + Seed), 0.0, 0.0);
}

FVector UCarDamageComponent::Fold(const FVector& Rest, const FVector& Crush, double& OutShade) const
{
	const double Squeezed = FMath::Abs(Crush.X);
	const double PushedIn = FMath::Abs(Crush.Y);
	const double OnSide = Smooth(58.0, 72.0, FMath::Abs(Rest.Y)); // the sides fold outwards, the top folds up
	const double Outwards = Rest.Y < 0.0 ? -1.0 : 1.0;
	FVector Result = Crush + Buckle(Rest, Crush);

	// Squeezed from the end: a few folds one behind the other, like a concertina
	const double Deep = FMath::Min(7.0, 0.36 * Squeezed) * FMath::Clamp((200.0 - FMath::Abs(Rest.X)) / 8.0, 0.0, 1.0);
	if (Deep > 0.05)
	{
		const double Wave = Zigzag(Rest.X / 21.0 + Rest.Z * 0.011 + 0.9 * FMath::PerlinNoise3D(Rest * FVector(0.017, 0.006, 0.017) + Seed));
		const double Out = Deep * (0.35 + 0.65 * Wave);
		Result.Y += Outwards * OnSide * Out;
		Result.Z += (1.0 - OnSide) * Out;
		OutShade += FMath::Max(0.0, -Wave) * Deep / 7.0;
	}

	// Pushed in from the side: a hollow with a few hard creases
	const double Creased = FMath::Min(2.8, 0.32 * PushedIn);
	if (Creased > 0.05)
	{
		const double Crease = 1.0 - 3.2 * FMath::Abs(FMath::PerlinNoise3D(Rest * FVector(0.024, 0.0, 0.045) - Seed));
		Result.Y -= Outwards * OnSide * Creased * Crease;
		OutShade += FMath::Max(0.0, Crease) * Creased / 2.8 * 0.7;
	}

	// The roof after rolling over
	Result.Z += FMath::Min(3.0, 0.25 * FMath::Abs(Crush.Z)) * FMath::PerlinNoise3D(Rest * 0.05 + Seed);
	return Result;
}

FVector UCarDamageComponent::BendBonnet(const FVector& Rest, const FVector& Crush, double& OutShade, double& OutWear) const
{
	// Pushed back at the nose and held at the hinges, a bonnet has only one way to go: it breaks in the middle and stands up
	const double Push = GetFrontPush(Rest.Y);
	const double Length = BonnetFront - BonnetBack;
	const double Along = FMath::Clamp((Rest.X - BonnetBack) / Length, 0.0, 1.0);
	FVector Result(-Push * Along, Crush.Y, Crush.Z);
	if (Push < 0.3)
	{
		return Result;
	}

	const double Ridge = FMath::Clamp(0.5 + 0.0009 * Rest.Y + 0.11 * FMath::PerlinNoise3D(FVector(Rest.Y * 0.03, 0.0, 0.0) + Seed), 0.36, 0.64);
	const double Half = Length * 0.5;
	const double Shorter = FMath::Min(Half, Push * 0.34);
	const double Height = 0.68 * FMath::Sqrt(Half * Half - (Half - Shorter) * (Half - Shorter));
	const double Tent = FMath::Min(Along / Ridge, (1.0 - Along) / (1.0 - Ridge));
	// The edge itself is a little round
	const double Round = 0.06;
	const double Bend = Tent > 1.0 - Round ? 1.0 - Round + (Tent - 1.0 + Round) * (1.0 - 0.5 * (Tent - 1.0 + Round) / Round) : Tent;
	Result.Z += Height * Bend;

	// Smaller kinks: towards the nose, where it hit, and slanted ones on the way up
	const double Front = Smooth(0.62, 0.95, Along);
	const double Kink = Zigzag(Rest.X / 21.0 + Rest.Y * 0.013 + 0.8 * FMath::PerlinNoise3D(Rest * 0.022 - Seed));
	Result.Z += Kink * (FMath::Min(3.2, 0.17 * Push) * Front + FMath::Min(2.2, 0.09 * Push) * Tent * (1.0 - Front));
	Result.Z -= FMath::Min(4.0, 0.12 * Push) * Smooth(0.93, 1.0, Along);

	OutShade += FMath::Max(0.0, -Kink) * Front * FMath::Min(1.0, Push / 20.0);
	OutWear += FMath::Clamp(Height / 40.0, 0.0, 0.5) * Smooth(0.9, 0.985, Tent) + 0.5 * FMath::Clamp(Push / 24.0, 0.0, 1.0) * Smooth(0.86, 1.0, Along);
	return Result;
}

void UCarDamageComponent::Reshape(int32 PartIndex, FDentedSection& Section)
{
	const FDentedPart& Part = Parts[PartIndex];
	const bool bBonnet = PartIndex == static_cast<int32>(ECarPart::Bonnet);
	for (int32 Index = 0; Index < Section.Positions.Num(); ++Index)
	{
		const FVector Rest = Section.RestPositions[Index] + Part.Offset;
		double Shade = 0.0;
		double Wear = Section.Wear[Index];
		FVector Moved = Section.Crush[Index];
		if (Section.Zones[Index] >= 0)
		{
			const FStiffZone& Zone = Zones[Section.Zones[Index]];
			const FVector Arm = Rest - ZoneBoxes[Section.Zones[Index]].Middle;
			Moved = Zone.Move + Zone.Turn.RotateVector(Arm) - Arm;
		}
		else if (bBonnet)
		{
			Moved = BendBonnet(Rest, Moved, Shade, Wear);
		}
		else if (Section.bFolds)
		{
			Moved = Fold(Rest, Moved, Shade);
		}
		else if (!Section.bWindow)
		{
			Moved += Buckle(Rest, Moved);
		}
		Section.Positions[Index] = Section.RestPositions[Index] + Moved;
		// Red: what is left of the paint. Green: light in the folds
		const double Whole = FMath::Clamp(1.0 - Wear - 0.12 * Shade, 0.0, 1.0);
		const double Light = FMath::Clamp(1.0 - 0.75 * Shade, 0.0, 1.0);
		Section.Colors[Index] = FColor(static_cast<uint8>(FMath::RoundToInt32(255.0 * Whole)), static_cast<uint8>(FMath::RoundToInt32(255.0 * Light)), 255, 255);
	}
}

void UCarDamageComponent::Relight(FDentedPart& Part, int32 SectionIndex)
{
	if (SectionIndex == Part.NewSection)
	{
		return; // flat letters
	}
	// Turn every normal as much as its faces have turned
	FDentedSection& Section = Part.Sections[SectionIndex];
	const FAutoModelSection& Source = Part.Model->Sections[SectionIndex];
	TArray<FVector> Before;
	TArray<FVector> After;
	Before.Init(FVector::ZeroVector, Section.Positions.Num());
	After.Init(FVector::ZeroVector, Section.Positions.Num());
	const int32* Triangle = Part.Model->Indices + Source.FirstIndex;
	for (int32 Corner = 0; Corner + 2 < Source.NumIndices; Corner += 3, Triangle += 3)
	{
		const FVector RestNormal = FVector::CrossProduct(
			Section.RestPositions[Triangle[1]] - Section.RestPositions[Triangle[0]],
			Section.RestPositions[Triangle[2]] - Section.RestPositions[Triangle[0]]);
		const FVector NewNormal = FVector::CrossProduct(
			Section.Positions[Triangle[1]] - Section.Positions[Triangle[0]],
			Section.Positions[Triangle[2]] - Section.Positions[Triangle[0]]);
		for (int32 Vertex = 0; Vertex < 3; ++Vertex)
		{
			Before[Triangle[Vertex]] += RestNormal;
			After[Triangle[Vertex]] += NewNormal;
		}
	}
	for (int32 Index = 0; Index < Section.Normals.Num(); ++Index)
	{
		const FVector& Rest = Section.RestNormals[Index];
		const double Side = FVector::DotProduct(Before[Index], Rest) < 0.0 ? -1.0 : 1.0;
		const FVector Changed = (Rest + (After[Index].GetSafeNormal() - Before[Index].GetSafeNormal()) * Side).GetSafeNormal();
		Section.Normals[Index] = Changed.IsNearlyZero() ? Rest : Changed;
	}
}

float UCarDamageComponent::Crash(const FVector& Point, const FVector& Inwards, float HalfWidth, float Speed)
{
	if (Speed < HarmlessSpeed || Parts.Num() == 0)
	{
		return 0.f;
	}
	ReadModels(); // only cars that crash need the memory

	FCrashPush Push;
	Push.Point = Point;
	Push.Inwards = Inwards.GetSafeNormal();
	Push.Across = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), Push.Inwards).GetSafeNormal();
	Push.HalfWidth = HalfWidth;
	const bool bFromEnds = FMath::Abs(Push.Inwards.X) > 0.7;
	const float Depth = FMath::Clamp((Speed - HarmlessSpeed) * (bFromEnds ? 0.021f : 0.014f), 1.5f, DeepestDent);
	Push.Depth = Depth;

	for (int32 Index = 0; Index < NumEdgePoints; ++Index)
	{
		AddCrush(BonnetEdge[Index], FVector(BonnetFront, (Index - (NumEdgePoints - 1) / 2) * EdgeStep, 14.0), Push);
	}
	for (int32 Index = 0; Index < NumZones; ++Index)
	{
		FStiffZone& Zone = Zones[Index];
		const FVector Arms[3] = { FVector::ZeroVector, FVector(0.0, ZoneArm, 0.0), FVector(0.0, 0.0, ZoneArm) };
		for (int32 Arm = 0; Arm < 3; ++Arm)
		{
			AddCrush(Zone.Crush[Arm], ZoneBoxes[Index].Middle + Arms[Arm], Push);
		}
		const double Yaw = -FMath::Atan2(Zone.Crush[1].X - Zone.Crush[0].X, ZoneArm);
		const double Pitch = FMath::Atan2(Zone.Crush[2].X - Zone.Crush[0].X, ZoneArm);
		Zone.Move = Zone.Crush[0];
		// The metal behind it is uneven now: it rests on the part that stands out most
		const double Out = ZoneBoxes[Index].Middle.X > 0.0 ? 1.0 : -1.0;
		double Most = -100.0;
		for (const double Place : { -1.0, -0.5, 0.0, 0.5, 1.0 })
		{
			Most = FMath::Max(Most, Out * Buckle(ZoneBoxes[Index].Middle + FVector(0.0, Place * ZoneBoxes[Index].Half.Y, 0.0), Zone.Crush[0]).X);
		}
		Zone.Move.X += Out * Most;
		// Stiff things stand out a little where the metal around them has given way
		Zone.Move.X -= FMath::Sign(Zone.Crush[0].X) * FMath::Min(2.5, 0.12 * FMath::Abs(Zone.Crush[0].X));
		Zone.Turn = FQuat(FVector(0.0, 0.0, 1.0), FMath::Clamp(Yaw, -0.5, 0.5)) * FQuat(FVector(0.0, 1.0, 0.0), FMath::Clamp(Pitch, -0.35, 0.35));
	}
	BreakLamps();

	for (int32 PartIndex = 0; PartIndex < Parts.Num(); ++PartIndex)
	{
		FDentedPart& Part = Parts[PartIndex];
		if (!Part.Mesh->IsVisible())
		{
			continue; // lies on the road somewhere
		}
		for (int32 SectionIndex = 0; SectionIndex < Part.Sections.Num(); ++SectionIndex)
		{
			FDentedSection& Section = Part.Sections[SectionIndex];
			bool bChanged = PartIndex == static_cast<int32>(ECarPart::Bonnet);
			for (int32 Index = 0; Index < Section.Crush.Num(); ++Index)
			{
				const FVector Before = Section.Crush[Index];
				const FVector Rest = Section.RestPositions[Index] + Part.Offset;
				const double Touched = AddCrush(Section.Crush[Index], Rest, Push);
				if (Touched > 0.0)
				{
					// Paint goes in patches, most where the metal stood out
					const double Patch = 0.22 + 0.55 * FMath::PerlinNoise3D(Rest * 0.045 + Seed);
					Section.Wear[Index] = FMath::Min(0.8f, Section.Wear[Index] + static_cast<float>(Touched * FMath::Clamp(Patch, 0.03, 0.6)));
				}
				bChanged |= Touched > 0.0 || FVector::DistSquared(Before, Section.Crush[Index]) > 1e-4;
			}
			if (bChanged)
			{
				Reshape(PartIndex, Section);
				Relight(Part, SectionIndex);
				Part.Mesh->UpdateMeshSection(SectionIndex, Section.Positions, Section.Normals,
					Section.bWindow ? TArray<FVector2D>() : Section.UVs, Section.Colors, TArray<FProcMeshTangent>());
			}
		}
	}

	for (const FDentedPart& Part : Parts)
	{
		UBulletMarksComponent::ClearNear(Part.Mesh, Push.Point - Part.Offset, Push.HalfWidth + 45.0);
		UPaintMarksComponent::ClearNear(Part.Mesh, Push.Point - Part.Offset, Push.HalfWidth + 45.0);
	}

	Amount = FMath::Min(1.f, Amount + 0.45f * Depth / DeepestDent);
	if (Push.Inwards.X < -0.7)
	{
		EngineHurt = FMath::Min(1.f, EngineHurt + 0.55f * Depth / DeepestDent);
	}
	if (bFromEnds)
	{
		LoosenParts(Push);
	}
	if (Push.Inwards.X > 0.7 && Depth > 0.55f * DeepestDent)
	{
		HitTank(Point);
	}
	HurtWindows(Point, Push.Inwards, Speed);
	return Depth;
}

ECarSurface UCarDamageComponent::Shoot(const UProceduralMeshComponent* Mesh, int32 SectionIndex, const FVector& Point, float Power)
{
	int32 PartIndex = 0;
	while (PartIndex < Parts.Num() && Parts[PartIndex].Mesh != Mesh)
	{
		++PartIndex;
	}
	if (PartIndex >= Parts.Num() || SectionIndex < 0 || SectionIndex >= Parts[PartIndex].Model->NumSections)
	{
		return ECarSurface::Soft; // a wheel
	}
	ReadModels();

	const uint32 Color = Parts[PartIndex].Model->Sections[SectionIndex].Color;
	if (Parts[PartIndex].Sections[SectionIndex].bWindow)
	{
		FCarWindow& Window = Windows[static_cast<int32>(Color - AutoModels::FirstWindowColor)];
		Window.Hurt += Power;
		if (Window.Hurt >= 1.f)
		{
			BreakWindow(Window);
		}
		else if (!Window.bCracked)
		{
			Window.bCracked = true;
			CrackWindow(Window, Point);
		}
		return ECarSurface::Glass;
	}
	for (int32 Lamp = 0; Lamp < AutoModels::NumLamps; ++Lamp)
	{
		if (Color == AutoModels::LampColors[Lamp])
		{
			if (!bLampBroken[Lamp])
			{
				BreakLamp(Lamp);
			}
			return ECarSurface::Lamp;
		}
	}

	const ECarPart Kind = static_cast<ECarPart>(PartIndex);
	if (Kind == ECarPart::Bonnet || (Kind == ECarPart::Body && Point.X > 95.0))
	{
		EngineHurt = FMath::Min(1.f, EngineHurt + 0.09f * Power);
	}
	if (Kind == ECarPart::Body && Point.X < -50.0 && Point.Z < 12.0 && FMath::FRand() < 0.5f * FMath::Max(0.5f, Power))
	{
		HitTank(Point);
	}
	return AutoModels::IsBodywork(Color) ? ECarSurface::Metal : ECarSurface::Soft;
}

void UCarDamageComponent::HitTank(const FVector& Place)
{
	if (bTankLeaks || bBurnt)
	{
		return;
	}
	bTankLeaks = true;
	if (AStreetFire* Fire = AStreetFire::Get(GetWorld()))
	{
		// It runs out at the lowest place, near the hole
		Fire->AddLeak(GetOwner(), FVector(FMath::Clamp(Place.X, -165.0, -95.0), FMath::Clamp(Place.Y, -45.0, 45.0), -25.0));
	}
}

void UCarDamageComponent::Wreck()
{
	ReadModels();
	bBurnt = true;

	// The big spoiler sinks down onto the tailgate: a wreck that lands on its roof would stick it into the road
	constexpr double RoofHeight = 72.0;
	FDentedPart& HatchPart = Parts[static_cast<int32>(ECarPart::Hatch)];
	for (int32 SectionIndex = 0; SectionIndex < HatchPart.Sections.Num(); ++SectionIndex)
	{
		FDentedSection& Section = HatchPart.Sections[SectionIndex];
		bool bChanged = false;
		for (FVector& Rest : Section.RestPositions)
		{
			if (Rest.Z > RoofHeight - 6.0)
			{
				const double Above = Rest.Z - (RoofHeight - 6.0);
				Rest.Z = RoofHeight - 6.0 + Above * 0.12 - 0.1 * FMath::Max(0.0, -138.0 - Rest.X);
				bChanged = true;
			}
		}
		if (bChanged)
		{
			Reshape(static_cast<int32>(ECarPart::Hatch), Section);
			Relight(HatchPart, SectionIndex);
			HatchPart.Mesh->UpdateMeshSection(SectionIndex, Section.Positions, Section.Normals, Section.bWindow ? TArray<FVector2D>() : Section.UVs, Section.Colors, TArray<FProcMeshTangent>());
		}
	}

	for (FCarWindow& Window : Windows)
	{
		if (Window.Section >= 0 && !Window.bGone)
		{
			BreakWindow(Window);
		}
	}
	for (int32 Lamp = 0; Lamp < AutoModels::NumLamps; ++Lamp)
	{
		if (!bLampBroken[Lamp])
		{
			BreakLamp(Lamp);
		}
	}
	const FVector Velocity = GetOwner()->GetVelocity();
	const FVector Forward = GetOwner()->GetActorForwardVector();
	auto Spin = []() { return FVector(FMath::FRandRange(-5.0, 5.0), FMath::FRandRange(-6.0, 6.0), FMath::FRandRange(-4.0, 4.0)); };
	if (!Bonnet.bGone)
	{
		Bonnet.bGone = true;
		ALoosePart::BreakOff(GetMesh(ECarPart::Bonnet), Velocity + FVector(FMath::FRandRange(-160.0, 160.0), FMath::FRandRange(-160.0, 160.0), 850.0), Spin());
	}
	for (int32 End = 0; End < 2; ++End)
	{
		if (!Bumpers[End].bGone)
		{
			Bumpers[End].bGone = true;
			ALoosePart::BreakOff(GetMesh(End == 0 ? ECarPart::BumperFront : ECarPart::BumperRear), Velocity + Forward * (End == 0 ? 420.0 : -420.0) + FVector(0.0, 0.0, 380.0), Spin());
		}
	}
	EngineHurt = 1.f;
	Amount = 1.f;
}

void UCarDamageComponent::Scrape(const FVector& Point, const FVector& Inwards, float HalfWidth)
{
	ReadModels();
	const FVector Across = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), Inwards).GetSafeNormal();
	for (int32 PartIndex = 0; PartIndex < Parts.Num(); ++PartIndex)
	{
		FDentedPart& Part = Parts[PartIndex];
		for (int32 SectionIndex = 0; SectionIndex < Part.Sections.Num() && Part.Mesh->IsVisible(); ++SectionIndex)
		{
			FDentedSection& Section = Part.Sections[SectionIndex];
			if (!AutoModels::IsBodywork(Part.Model->Sections[SectionIndex].Color))
			{
				continue;
			}
			bool bChanged = false;
			for (int32 Index = 0; Index < Section.Positions.Num(); ++Index)
			{
				const FVector FromPoint = Section.Positions[Index] + Part.Offset - Point;
				const double Behind = FVector::DotProduct(FromPoint, Inwards);
				if (Behind < 4.5 && FMath::Abs(FromPoint.Z) < 28.0 && FMath::Abs(FVector::DotProduct(FromPoint, Across)) < HalfWidth + 6.0 && Section.Wear[Index] < 0.6f)
				{
					Section.Wear[Index] += 0.07f;
					bChanged = true;
				}
			}
			if (bChanged)
			{
				Reshape(PartIndex, Section);
				Part.Mesh->UpdateMeshSection(SectionIndex, Section.Positions, Section.Normals, Section.UVs, Section.Colors, TArray<FProcMeshTangent>());
			}
		}
	}
}

void UCarDamageComponent::BreakLamp(int32 Lamp)
{
	bLampBroken[Lamp] = true;
	UProceduralMeshComponent* BodyMesh = GetMesh(ECarPart::Body);
	const FTransform& Body = BodyMesh->GetComponentTransform();
	const FAutoModel& Model = AutoModels::CarBody();
	for (int32 Section = 0; Section < Model.NumSections; ++Section)
	{
		const uint32 Color = Model.Sections[Section].Color;
		if (Color == AutoModels::LampColors[Lamp])
		{
			if (Lamp < 2)
			{
				BodyMesh->SetMeshSectionVisible(Section, false); // behind the glass: reflector, bulb and splinters
			}
			else if (!bBurnt)
			{
				AutoModels::Paint(BodyMesh, Section, AutoModels::ToLinear(Lamp < 4 ? 0x2a0a0b : 0x2b1a0c));
			}
		}
		else if (Lamp < 2 && !bBurnt && Color == LampRings[Lamp])
		{
			AutoModels::Paint(BodyMesh, Section, AutoModels::ToLinear(0x4b4d50));
		}
	}
	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		const bool bSignal = Lamp >= 4;
		const bool bFront = Lamp < 2 || bSignal;
		const FVector Away = Body.TransformVectorNoScale(FVector(bFront ? 0.5 : -0.5, 0.0, 0.5));
		Effects->AddChips(Body.TransformPosition(ZoneBoxes[Lamp].Middle + Zones[Lamp].Move), Away, GetOwner()->GetVelocity() * 0.4,
			bSignal ? FLinearColor(0.7f, 0.22f, 0.02f) : bFront ? FLinearColor(0.7f, 0.72f, 0.65f) : FLinearColor(0.35f, 0.01f, 0.01f), bSignal ? 6 : 12, 1.8f);
	}
}

void UCarDamageComponent::BreakLamps()
{
	for (int32 Lamp = 0; Lamp < AutoModels::NumLamps; ++Lamp)
	{
		FStiffZone& Zone = Zones[Lamp];
		if (!bLampBroken[Lamp] && Zone.Move.Size() > 4.5)
		{
			BreakLamp(Lamp);
		}
		if (bLampBroken[Lamp] && Lamp < 4)
		{
			// Dangles a bit crooked in its hole
			Zone.Turn = Zone.Turn * FQuat(FVector(0.0, 1.0, 0.0), (Lamp < 2 ? 0.16 : -0.1) + 0.03 * Lamp) * FQuat(FVector(0.0, 0.0, 1.0), Lamp == 0 ? -0.18 : 0.12);
		}
	}
}

void UCarDamageComponent::LoosenParts(const FCrashPush& Push)
{
	const bool bFront = Push.Inwards.X < 0.0;
	const int32 End = bFront ? 0 : 1;
	const float Before = EndHurt[End];
	EndHurt[End] += static_cast<float>(Push.Depth);
	const FVector Velocity = GetOwner()->GetVelocity();
	const FVector Out = GetOwner()->GetActorTransform().TransformVectorNoScale(-Push.Inwards);

	FSwingingPart& Bumper = Bumpers[End];
	if (!Bumper.bGone && EndHurt[End] > BumperFalls)
	{
		Bumper.bGone = true;
		ALoosePart::BreakOff(GetMesh(bFront ? ECarPart::BumperFront : ECarPart::BumperRear), Velocity * 0.7 + Out * 130.0 + FVector(0.0, 0.0, 170.0),
			FVector(FMath::FRandRange(-2.0, 2.0), FMath::FRandRange(-3.0, 3.0), FMath::FRandRange(-2.5, 2.5)));
	}
	else if (!Bumper.bGone && EndHurt[End] > BumperHangs && Before <= BumperHangs)
	{
		// The bolts break where it hit; the other side still holds
		Bumper.Target = HangAngle;
		Bumper.HoldSide = Push.Point.Y > 4.0 || (Push.Point.Y > -4.0 && FMath::FRandRange(0.f, 1.f) < 0.5f) ? -1.f : 1.f;
	}

	if (bFront && !Bonnet.bGone && EndHurt[0] > BonnetFlies)
	{
		Bonnet.bGone = true;
		ALoosePart::BreakOff(GetMesh(ECarPart::Bonnet), Velocity * 0.8 + FVector(0.0, 0.0, 420.0), FVector(FMath::FRandRange(-1.0, 1.0), FMath::FRandRange(-4.0, -2.0), FMath::FRandRange(-1.0, 1.0)));
	}
	else if (bFront && EndHurt[0] > BonnetOpens)
	{
		Bonnet.Target = FMath::Min(8.f, 2.5f + (EndHurt[0] - BonnetOpens) * 0.14f);
	}
}

void UCarDamageComponent::Swing(float DeltaSeconds, const FVector& Velocity)
{
	const float Step = FMath::Min(DeltaSeconds, 0.05f);
	const float Speed = static_cast<float>(Velocity.Size());
	const float Shake = FMath::Clamp(Speed / 2500.f, 0.f, 1.f);
	auto Move = [Step](FSwingingPart& Part, float Wanted, float Stiffness, float Damping, float Lowest, float Highest)
	{
		Part.Speed += ((Wanted - Part.Angle) * Stiffness - Part.Speed * Damping) * Step;
		Part.Angle += Part.Speed * Step;
		if (Part.Angle > Highest || Part.Angle < Lowest)
		{
			Part.Angle = FMath::Clamp(Part.Angle, Lowest, Highest);
			Part.Speed *= -0.3f;
		}
	};

	for (int32 End = 0; End < 2; ++End)
	{
		FSwingingPart& Bumper = Bumpers[End];
		if (Bumper.Target <= 0.f || Bumper.bGone)
		{
			continue;
		}
		Move(Bumper, Bumper.Target + FMath::FRandRange(-9.f, 9.f) * Shake, 160.f, 6.f, 0.f, HangAngle + 1.5f);
		// It turns around the bolts that are left
		const float Hold = Bumper.HoldSide;
		const FVector Bolts(End == 0 ? 188.0 : -188.0, 74.0 * Hold, -20.0);
		const FQuat Turn = FQuat(FVector(1.0, 0.0, 0.0), FMath::DegreesToRadians(Bumper.Angle * Hold)) * FQuat(FVector(0.0, 0.0, 1.0), FMath::DegreesToRadians(Bumper.Angle * 0.5f * Hold * (End == 0 ? 1.f : -1.f)));
		UProceduralMeshComponent* Mesh = GetMesh(End == 0 ? ECarPart::BumperFront : ECarPart::BumperRear);
		Mesh->SetRelativeLocation(Bolts - Turn.RotateVector(Bolts));
		Mesh->SetRelativeRotation(Turn);

		const float Now = GetWorld()->GetTimeSeconds();
		if (Speed > 500.f && Now > NextScrapeSpark)
		{
			NextScrapeSpark = Now + FMath::FRandRange(0.05f, 0.16f);
			if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
			{
				const FVector LowEnd = Mesh->GetComponentTransform().TransformPosition(FVector(End == 0 ? 190.0 : -190.0, -76.0 * Hold, -34.0));
				Effects->AddSparks(LowEnd, FVector(0.0, 0.0, 0.4), Velocity * 0.6, 2);
			}
		}
	}

	if ((Bonnet.Target > 0.f || bPropMoves) && !Bonnet.bGone)
	{
		// The wind gets under it
		const float Wind = FMath::Clamp(Speed / 4000.f, 0.f, 1.f);
		if (bPropMoves)
		{
			Move(Bonnet, bPropped ? 60.f : Bonnet.Target, 40.f, 9.f, Bonnet.Target > 0.f ? 0.5f : 0.f, 62.f);
			bPropMoves = bPropped || Bonnet.Angle > 0.05f || Bonnet.Speed > 0.5f;
		}
		else
		{
			Move(Bonnet, Bonnet.Target + 3.5f * Wind + FMath::FRandRange(-14.f, 14.f) * Wind, 130.f, 7.f, 0.5f, 13.f);
		}
		const FVector Hinges(BonnetBack, 0.0, BonnetHeight);
		const FQuat Turn(FVector(0.0, 1.0, 0.0), -FMath::DegreesToRadians(Bonnet.Angle));
		UProceduralMeshComponent* Mesh = GetMesh(ECarPart::Bonnet);
		Mesh->SetRelativeLocation(Hinges - Turn.RotateVector(Hinges));
		Mesh->SetRelativeRotation(Turn);
	}
}

void UCarDamageComponent::HurtWindows(const FVector& Point, const FVector& Inwards, float Speed)
{
	for (FCarWindow& Window : Windows)
	{
		if (Window.Section < 0 || Window.bGone)
		{
			continue;
		}
		// Windows on the side that was hit suffer most, the opposite one hardly
		const double Facing = FVector::DotProduct(FVector(Window.Middle.X, Window.Middle.Y * 2.0, 0.0).GetSafeNormal(), -Inwards);
		const double Distance = (Window.Middle - Point).Size();
		const float Share = static_cast<float>(FMath::Clamp(0.35 + 0.65 * Facing, 0.05, 1.0) * FMath::Clamp(1.35 - Distance / 260.0, 0.1, 1.0));
		Window.Hurt += FMath::Max(0.f, Speed - 260.f) / 900.f * Share;

		if (Window.Hurt >= 1.f)
		{
			BreakWindow(Window);
		}
		else if (Window.Hurt >= CrackedAt && !Window.bCracked)
		{
			Window.bCracked = true;
			CrackWindow(Window, Point);
		}
	}
}

void UCarDamageComponent::SmashWindow(const FVector& Point)
{
	FCarWindow* Nearest = nullptr;
	double Far = 90.0;
	for (FCarWindow& Window : Windows)
	{
		const double Distance = (Window.Middle - Point).Size();
		if (Window.Section >= 0 && Distance < Far)
		{
			Far = Distance;
			Nearest = &Window;
		}
	}
	if (Nearest && !Nearest->bGone)
	{
		BreakWindow(*Nearest);
	}
}

void UCarDamageComponent::RollWindowDown(int32 Door)
{
	FCarWindow& Window = Windows[FirstDoorWindow + Door];
	if (Window.Section >= 0 && !Window.bGone)
	{
		Window.bGone = true;
		GetMesh(Window.Part)->SetMeshSectionVisible(Window.Section, false);
	}
}

void UCarDamageComponent::SmashDoorWindow(int32 Door)
{
	FCarWindow& Window = Windows[FirstDoorWindow + Door];
	if (Window.Section >= 0 && !Window.bGone)
	{
		ReadModels();
		BreakWindow(Window);
	}
}

void UCarDamageComponent::CrackWindow(const FCarWindow& Window, const FVector& Point)
{
	if (!Cracks)
	{
		// No picture: then at least milky
		AutoModels::Paint(GetMesh(Window.Part), Window.Section, AutoModels::ToLinear(0x9fb0b6));
		return;
	}

	// Lay the picture on the window from the front (or from the side), its middle where the hit was nearest
	const bool bSideWindow = FMath::Abs(Window.Middle.Y) > 1.0;
	const double Reach = bSideWindow ? 30.0 : 38.0;
	const double Middle = bSideWindow
		? FMath::Clamp(Point.X, Window.Middle.X - Reach, Window.Middle.X + Reach)
		: FMath::Clamp(Point.Y, -Reach, Reach);
	const FDentedSection& Section = Parts[static_cast<int32>(Window.Part)].Sections[Window.Section];
	TArray<FVector2D> UVs;
	for (const FVector& Rest : Section.RestPositions)
	{
		const FVector Position = Rest + Parts[static_cast<int32>(Window.Part)].Offset;
		const double Across = (bSideWindow ? Position.X : Position.Y) - Middle;
		UVs.Add(FVector2D(0.5 + Across / 230.0, 0.5 - (Position.Z - Window.Middle.Z + 6.0) / 230.0));
	}
	GetMesh(Window.Part)->UpdateMeshSection(Window.Section, Section.Positions, Section.Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>());
	GetMesh(Window.Part)->SetMaterial(Window.Section, Cracks);
}

void UCarDamageComponent::BreakWindow(FCarWindow& Window)
{
	Window.bGone = true;
	GetMesh(Window.Part)->SetMeshSectionVisible(Window.Section, false);
	UHasanSkillsComponent::CountFor(GetWorld(), EHasanCount::Windows);

	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		const FTransform Car = GetOwner()->GetActorTransform();
		const FVector Out = Car.TransformVectorNoScale(FVector(Window.Middle.X, Window.Middle.Y * 2.0, 0.0).GetSafeNormal());
		const FVector Across = Car.TransformVectorNoScale(FVector(FMath::Abs(Window.Middle.Y) > 1.0 ? 1.0 : 0.0, FMath::Abs(Window.Middle.Y) > 1.0 ? 0.0 : 1.0, 0.0));
		for (const double Place : { -30.0, 0.0, 30.0 })
		{
			Effects->AddChips(Car.TransformPosition(Window.Middle) + Across * Place, Out * 0.6, GetOwner()->GetVelocity(), FLinearColor(0.35f, 0.5f, 0.52f), 16, 3.4f);
		}
	}
}
