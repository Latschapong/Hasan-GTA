// Grand Theft Automechatroniker

#include "IslandMaterials.h"
#include "AutoMaterials.h"
#include "Automechatroniker.h"

#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_EDITOR
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionVertexColor.h"
#endif

namespace
{
#if WITH_EDITOR
	template <class T>
	T* AddExpression(UMaterial* Material)
	{
		T* Node = NewObject<T>(Material);
		Material->GetExpressionCollection().AddExpression(Node);
		return Node;
	}

	UMaterialExpressionConstant* AddNumber(UMaterial* Material, float Value)
	{
		UMaterialExpressionConstant* Node = AddExpression<UMaterialExpressionConstant>(Material);
		Node->R = Value;
		return Node;
	}
#endif

	/** Colour of the corners, with or without a picture on top. */
	UMaterialInterface* ColoredParent(bool bPicture)
	{
		static TStrongObjectPtr<UMaterialInterface> Parents[2];
		TStrongObjectPtr<UMaterialInterface>& Parent = Parents[bPicture ? 1 : 0];
#if WITH_EDITOR
		if (!Parent.IsValid())
		{
			UMaterial* Material = NewObject<UMaterial>(GetTransientPackage(), bPicture ? TEXT("M_IslandPicture") : TEXT("M_IslandColor"), RF_Transient);
			UMaterialEditorOnlyData* Inputs = Material->GetEditorOnlyData();

			// The corners carry screen colours; squared they are (nearly) light values
			UMaterialExpressionVertexColor* Corner = AddExpression<UMaterialExpressionVertexColor>(Material);
			UMaterialExpressionMultiply* Light = AddExpression<UMaterialExpressionMultiply>(Material);
			Light->A.Connect(0, Corner);
			Light->B.Connect(0, Corner);

			if (bPicture)
			{
				UMaterialExpressionTextureSampleParameter2D* Picture = AddExpression<UMaterialExpressionTextureSampleParameter2D>(Material);
				Picture->ParameterName = TEXT("Picture");
				Picture->Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/DefaultTexture.DefaultTexture"));
				Picture->SamplerType = SAMPLERTYPE_Color;
				UMaterialExpressionMultiply* Both = AddExpression<UMaterialExpressionMultiply>(Material);
				Both->A.Connect(0, Light);
				Both->B.Connect(0, Picture);
				Inputs->BaseColor.Connect(0, Both);
			}
			else
			{
				Inputs->BaseColor.Connect(0, Light);
			}
			Inputs->Roughness.Connect(0, AddNumber(Material, 0.88f));
			Inputs->Specular.Connect(0, AddNumber(Material, 0.2f));

			Material->PreEditChange(nullptr);
			Material->PostEditChange();
			Parent.Reset(Material);
		}
#endif
		return Parent.Get();
	}

	UMaterialInterface* WaterMaterial()
	{
		static TStrongObjectPtr<UMaterialInterface> Water;
#if WITH_EDITOR
		if (!Water.IsValid())
		{
			UMaterial* Material = NewObject<UMaterial>(GetTransientPackage(), TEXT("M_IslandWater"), RF_Transient);
			UMaterialEditorOnlyData* Inputs = Material->GetEditorOnlyData();
			UMaterialExpressionConstant3Vector* Color = AddExpression<UMaterialExpressionConstant3Vector>(Material);
			Color->Constant = FLinearColor(0.022f, 0.075f, 0.105f);
			Inputs->BaseColor.Connect(0, Color);
			Inputs->Roughness.Connect(0, AddNumber(Material, 0.12f));
			Inputs->Specular.Connect(0, AddNumber(Material, 0.5f));
			Material->PreEditChange(nullptr);
			Material->PostEditChange();
			Water.Reset(Material);
		}
#endif
		return Water.Get();
	}
}

UMaterialInterface* IslandMaterials::Get(EIslandLayer Layer, UObject* Owner)
{
	static const TCHAR* const Pictures[] = {
		TEXT("T_MapGround.jpg"), TEXT("T_MapAsphalt.jpg"), TEXT("T_MapOldTown.jpg"), TEXT("T_MapCityBlock.jpg"), TEXT("T_MapApartments.jpg"),
		TEXT("T_MapHouse.jpg"), TEXT("T_MapHall.jpg"), TEXT("T_MapGlass.jpg"), TEXT("T_MapGroundFloor.jpg"), TEXT("T_MapRoof.jpg"),
		nullptr, nullptr, nullptr, TEXT("T_MapPavement.jpg") };
	static_assert(UE_ARRAY_COUNT(Pictures) == static_cast<int32>(EIslandLayer::Count), "One picture (or none) for each layer");

	if (Layer == EIslandLayer::Water)
	{
		return WaterMaterial();
	}
	const TCHAR* FileName = Pictures[static_cast<int32>(Layer)];
	UTexture2D* Texture = FileName ? AutoMaterials::LoadTexture(FileName) : nullptr;
	UMaterialInterface* Parent = ColoredParent(Texture != nullptr);
	if (!Parent || !Texture)
	{
		return Parent;
	}
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Parent, Owner);
	Material->SetTextureParameterValue(TEXT("Picture"), Texture);
	return Material;
}
