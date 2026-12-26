// Grand Theft Automechatroniker

#include "AutoModel.h"
#include "AutoMaterials.h"

#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/Bottle.inl"
#include "ModelData/Brick.inl"
#include "ModelData/CarBody.inl"
#include "ModelData/CarBonnet.inl"
#include "ModelData/CarBumperFront.inl"
#include "ModelData/CarBumperRear.inl"
#include "ModelData/CarDoorLeft.inl"
#include "ModelData/CarDoorRight.inl"
#include "ModelData/CarHatch.inl"
#include "ModelData/CarWheel.inl"
#include "ModelData/Flashbang.inl"
#include "ModelData/Grenade.inl"
#include "ModelData/Helicopter.inl"
#include "ModelData/HelicopterLight.inl"
#include "ModelData/HelicopterRotor.inl"
#include "ModelData/HelicopterTailRotor.inl"
#include "ModelData/Launcher.inl"
#include "ModelData/Pistol.inl"
#include "ModelData/Rifle.inl"
#include "ModelData/Rocket.inl"
#include "ModelData/Shotgun.inl"
#include "ModelData/Smg.inl"
#include "ModelData/SprayCan.inl"
#include "ModelData/StickyBomb.inl"
#include "ModelData/TrafficCone.inl"
#include "ModelData/WheelBrace.inl"
#include "ModelData/Wrench.inl"

namespace AutoModels
{
	const FAutoModel& CarBody()
	{
		return AutoData_CarBody::Model;
	}

	const FAutoModel& CarDoor(int32 Side)
	{
		return Side == 0 ? AutoData_CarDoorLeft::Model : AutoData_CarDoorRight::Model;
	}

	const FAutoModel& CarBonnet()
	{
		return AutoData_CarBonnet::Model;
	}

	const FAutoModel& CarHatch()
	{
		return AutoData_CarHatch::Model;
	}

	const FAutoModel& CarBumper(int32 End)
	{
		return End == 0 ? AutoData_CarBumperFront::Model : AutoData_CarBumperRear::Model;
	}

	const FAutoModel& CarWheel()
	{
		return AutoData_CarWheel::Model;
	}

	const FAutoModel& Weapon(int32 Kind)
	{
		static const FAutoModel* const Guns[] = { &AutoData_Pistol::Model, &AutoData_Smg::Model, &AutoData_Shotgun::Model, &AutoData_Rifle::Model,
			&AutoData_Grenade::Model, &AutoData_Flashbang::Model, &AutoData_StickyBomb::Model, &AutoData_Launcher::Model,
			&AutoData_Wrench::Model, &AutoData_WheelBrace::Model, &AutoData_SprayCan::Model, &AutoData_Rocket::Model };
		return *Guns[FMath::Clamp(Kind, 0, static_cast<int32>(UE_ARRAY_COUNT(Guns)) - 1)];
	}

	const FAutoModel& Throwable(int32 Kind)
	{
		static const FAutoModel* const Things[] = { &AutoData_Bottle::Model, &AutoData_Brick::Model, &AutoData_TrafficCone::Model };
		return *Things[FMath::Clamp(Kind, 0, static_cast<int32>(UE_ARRAY_COUNT(Things)) - 1)];
	}

	const FAutoModel& Helicopter(int32 Part)
	{
		static const FAutoModel* const Parts[] = { &AutoData_Helicopter::Model, &AutoData_HelicopterRotor::Model, &AutoData_HelicopterTailRotor::Model, &AutoData_HelicopterLight::Model };
		return *Parts[FMath::Clamp(Part, 0, static_cast<int32>(UE_ARRAY_COUNT(Parts)) - 1)];
	}

	bool FindHit(UProceduralMeshComponent* Target, const FVector& Start, const FVector& End, double MaxDistance, FModelHit& OutHit)
	{
		if (!Target)
		{
			return false;
		}
		const FTransform& Place = Target->GetComponentTransform();
		const FVector From = Place.InverseTransformPosition(Start);
		const FVector Way = Place.InverseTransformVectorNoScale(End - Start).GetSafeNormal();
		double Nearest = FMath::Min(MaxDistance, (End - Start).Size());
		FVector Normal = FVector::ZeroVector;
		int32 Found = -1;

		for (int32 SectionIndex = 0; SectionIndex < Target->GetNumSections(); ++SectionIndex)
		{
			const FProcMeshSection* Section = Target->GetProcMeshSection(SectionIndex);
			if (!Section || !Section->bSectionVisible || Section->ProcIndexBuffer.Num() == 0
				|| !FMath::LineBoxIntersection(Section->SectionLocalBox.ExpandBy(2.0), From, From + Way * Nearest, Way * Nearest))
			{
				continue;
			}
			const TArray<FProcMeshVertex>& Vertices = Section->ProcVertexBuffer;
			const TArray<uint32>& Indices = Section->ProcIndexBuffer;
			for (int32 Index = 0; Index + 2 < Indices.Num(); Index += 3)
			{
				// Moeller and Trumbore's test: is the line inside the triangle, and how far away?
				const FVector A = Vertices[Indices[Index]].Position;
				const FVector AB = Vertices[Indices[Index + 1]].Position - A;
				const FVector AC = Vertices[Indices[Index + 2]].Position - A;
				const FVector Across = FVector::CrossProduct(Way, AC);
				const double Size = FVector::DotProduct(AB, Across);
				if (FMath::Abs(Size) < 1e-9)
				{
					continue;
				}
				const FVector ToStart = From - A;
				const double U = FVector::DotProduct(ToStart, Across) / Size;
				if (U < 0.0 || U > 1.0)
				{
					continue;
				}
				const FVector Other = FVector::CrossProduct(ToStart, AB);
				const double V = FVector::DotProduct(Way, Other) / Size;
				const double Distance = FVector::DotProduct(AC, Other) / Size;
				if (V >= 0.0 && U + V <= 1.0 && Distance > 0.0 && Distance < Nearest)
				{
					Nearest = Distance;
					Normal = FVector::CrossProduct(AB, AC).GetSafeNormal();
					Found = SectionIndex;
				}
			}
		}
		if (Found < 0)
		{
			return false;
		}
		if (FVector::DotProduct(Normal, Way) > 0.0)
		{
			Normal = -Normal;
		}
		OutHit.Point = Place.TransformPosition(From + Way * Nearest);
		OutHit.Normal = Place.TransformVectorNoScale(Normal);
		OutHit.Distance = Nearest;
		OutHit.Section = Found;
		return true;
	}

	FLinearColor ToLinear(uint32 HexColor)
	{
		// FColor -> FLinearColor also converts from screen colours (sRGB) to light values
		return FLinearColor(FColor(
			static_cast<uint8>((HexColor >> 16) & 0xFF),
			static_cast<uint8>((HexColor >> 8) & 0xFF),
			static_cast<uint8>(HexColor & 0xFF)));
	}

	void ReadSection(const FAutoModel& Model, int32 SectionIndex, TArray<FVector>& OutPositions, TArray<FVector>& OutNormals)
	{
		const FAutoModelSection& Section = Model.Sections[SectionIndex];
		OutPositions.SetNum(Section.NumVertices);
		OutNormals.SetNum(Section.NumVertices);

		for (int32 Index = 0; Index < Section.NumVertices; ++Index)
		{
			const int32* P = Model.Positions + (Section.FirstVertex + Index) * 3;
			const int8* N = Model.Normals + (Section.FirstVertex + Index) * 3;
			OutPositions[Index] = FVector(P[0], P[1], P[2]) * Model.Scale;
			OutNormals[Index] = FVector(N[0], N[1], N[2]).GetSafeNormal();
		}
	}

	void Paint(UProceduralMeshComponent* Target, int32 SectionIndex, const FLinearColor& Color)
	{
		// The engine's basic shape material has one "Color" setting: all we need for flat PS2 colours
		UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		if (!Target || !BaseMaterial)
		{
			return;
		}

		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(BaseMaterial, Target);
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		Target->SetMaterial(SectionIndex, Material);
	}

	bool IsBodywork(uint32 Color)
	{
		return Color == 0xa3241d || Color == 0x77797c || Color == 0xecebe6; // paint, primer and stripes in Tools/Blender/car.py
	}

	void PaintBodywork(UProceduralMeshComponent* Target, const FAutoModel& Model, const FLinearColor& PaintColor)
	{
		for (int32 Section = 0; Target && Section < Model.NumSections; ++Section)
		{
			const uint32 Color = Model.Sections[Section].Color;
			if (!IsBodywork(Color))
			{
				continue;
			}
			const FLinearColor Wanted = Section == Model.PaintSection ? PaintColor : ToLinear(Color);
			if (UMaterialInterface* Material = AutoMaterials::CarPaint(Target, Wanted))
			{
				Target->SetMaterial(Section, Material);
			}
			else
			{
				Paint(Target, Section, Wanted);
			}
		}
	}

	void Burn(UProceduralMeshComponent* Target, const FAutoModel& Model)
	{
		for (int32 Section = 0; Target && Section < Model.NumSections; ++Section)
		{
			const uint32 Color = Model.Sections[Section].Color;
			if (Color >= FirstWindowColor && Color < FirstWindowColor + NumWindows)
			{
				continue;
			}
			// A little of the old colour shines through, so the parts can still be told apart
			const FLinearColor Old = ToLinear(Color);
			const FLinearColor Soot(0.010f + 0.035f * Old.R, 0.009f + 0.03f * Old.G, 0.008f + 0.028f * Old.B);
			UMaterialInterface* Material = IsBodywork(Color) ? AutoMaterials::CarPaint(Target, Soot) : nullptr;
			if (Material)
			{
				Target->SetMaterial(Section, Material);
			}
			else
			{
				Paint(Target, Section, Soot);
			}
		}
	}

	void BuildBox(UProceduralMeshComponent* Target, const FVector& Half, const FLinearColor& Color)
	{
		TArray<FVector> Positions;
		TArray<FVector> Normals;
		TArray<int32> Triangles;
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			for (const double End : { -1.0, 1.0 })
			{
				FVector Normal = FVector::ZeroVector;
				FVector Across = FVector::ZeroVector;
				Normal[Axis] = End;
				Across[(Axis + 1) % 3] = 1.0;
				const FVector Upwards = FVector::CrossProduct(Normal, Across);
				const int32 First = Positions.Num();
				for (const FVector2D& Corner : { FVector2D(-1.0, -1.0), FVector2D(1.0, -1.0), FVector2D(1.0, 1.0), FVector2D(-1.0, 1.0) })
				{
					Positions.Add((Normal + Across * Corner.X + Upwards * Corner.Y) * Half);
					Normals.Add(Normal);
				}
				for (const int32 Step : { 0, 2, 1, 0, 3, 2 })
				{
					Triangles.Add(First + Step);
				}
			}
		}
		Target->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Target->SetGenerateOverlapEvents(false);
		Target->SetCanEverAffectNavigation(false);
		Target->CreateMeshSection(0, Positions, Triangles, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
		Paint(Target, 0, Color);
	}

	void Build(UProceduralMeshComponent* Target, const FAutoModel& Model)
	{
		if (!Target)
		{
			return;
		}

		Target->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Target->SetGenerateOverlapEvents(false);
		Target->SetCanEverAffectNavigation(false);

		TArray<FVector> Positions;
		TArray<FVector> Normals;
		TArray<int32> Triangles;
		TArray<FVector2D> UVs;
		const TArray<FColor> NoColors;
		const TArray<FProcMeshTangent> NoTangents;

		for (int32 SectionIndex = 0; SectionIndex < Model.NumSections; ++SectionIndex)
		{
			const FAutoModelSection& Section = Model.Sections[SectionIndex];
			ReadSection(Model, SectionIndex, Positions, Normals);

			Triangles.Reset(Section.NumIndices);
			Triangles.Append(Model.Indices + Section.FirstIndex, Section.NumIndices);

			UVs.Reset();
			if (Model.UVs)
			{
				const uint16* UV = Model.UVs + Section.FirstVertex * 2;
				for (int32 Index = 0; Index < Section.NumVertices; ++Index)
				{
					UVs.Add(FVector2D(UV[Index * 2] / 65535.0, UV[Index * 2 + 1] / 65535.0));
				}
			}

			Target->CreateMeshSection(SectionIndex, Positions, Triangles, Normals, UVs, NoColors, NoTangents, /*bCreateCollision*/ false);

			const bool bWindow = Section.Color >= FirstWindowColor && Section.Color < FirstWindowColor + NumWindows;
			UMaterialInterface* Painted = bWindow ? AutoMaterials::Glass() : Model.Texture ? AutoMaterials::Textured(Target, Model.Texture) : nullptr;
			if (Painted)
			{
				Target->SetMaterial(SectionIndex, Painted);
			}
			else
			{
				Paint(Target, SectionIndex, ToLinear(Section.Color));
			}
		}
	}
}
