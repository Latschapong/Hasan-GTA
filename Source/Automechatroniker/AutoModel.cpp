// Grand Theft Automechatroniker

#include "AutoModel.h"
#include "AutoMaterials.h"

#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/CarBody.inl"
#include "ModelData/CarBonnet.inl"
#include "ModelData/CarBumperFront.inl"
#include "ModelData/CarBumperRear.inl"
#include "ModelData/CarDoorLeft.inl"
#include "ModelData/CarDoorRight.inl"
#include "ModelData/CarWheel.inl"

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

	const FAutoModel& CarBumper(int32 End)
	{
		return End == 0 ? AutoData_CarBumperFront::Model : AutoData_CarBumperRear::Model;
	}

	const FAutoModel& CarWheel()
	{
		return AutoData_CarWheel::Model;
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
