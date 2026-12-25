// Grand Theft Automechatroniker

#include "IslandMaterials.h"
#include "AutoMaterials.h"
#include "Automechatroniker.h"

#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_EDITOR
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionDistance.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionPanner.h"
#include "Materials/MaterialExpressionSaturate.h"
#include "Materials/MaterialExpressionSine.h"
#include "Materials/MaterialExpressionSubtract.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionWorldPosition.h"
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

#if WITH_EDITOR
	/** One of the pictures of a material. Tiling: how often it repeats compared to the corners' own places. */
	UMaterialExpressionTextureSampleParameter2D* AddPicture(UMaterial* Material, const TCHAR* Name, float Tiling)
	{
		UMaterialExpressionTextureCoordinate* Place = AddExpression<UMaterialExpressionTextureCoordinate>(Material);
		Place->UTiling = Tiling;
		Place->VTiling = Tiling;
		UMaterialExpressionTextureSampleParameter2D* Picture = AddExpression<UMaterialExpressionTextureSampleParameter2D>(Material);
		Picture->ParameterName = Name;
		Picture->Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/DefaultTexture.DefaultTexture"));
		Picture->SamplerType = SAMPLERTYPE_Color;
		Picture->Coordinates.Connect(0, Place);
		return Picture;
	}

	/** Some of the parts X, Y, Z of a direction or a place. */
	UMaterialExpressionComponentMask* Parts(UMaterial* Material, UMaterialExpression* Whole, bool bX, bool bY, bool bZ)
	{
		UMaterialExpressionComponentMask* Node = AddExpression<UMaterialExpressionComponentMask>(Material);
		Node->R = bX;
		Node->G = bY;
		Node->B = bZ;
		Node->A = false;
		Node->Input.Connect(0, Whole);
		return Node;
	}

	UMaterialExpressionMultiply* Multiply(UMaterial* Material, UMaterialExpression* A, UMaterialExpression* B)
	{
		UMaterialExpressionMultiply* Node = AddExpression<UMaterialExpressionMultiply>(Material);
		Node->A.Connect(0, A);
		Node->B.Connect(0, B);
		return Node;
	}

	UMaterialExpressionLinearInterpolate* Mixture(UMaterial* Material, UMaterialExpression* A, UMaterialExpression* B, UMaterialExpression* Share)
	{
		UMaterialExpressionLinearInterpolate* Node = AddExpression<UMaterialExpressionLinearInterpolate>(Material);
		Node->A.Connect(0, A);
		Node->B.Connect(0, B);
		Node->Alpha.Connect(0, Share);
		return Node;
	}

	UMaterialExpressionMultiply* Multiply(UMaterial* Material, UMaterialExpression* A, float B)
	{
		UMaterialExpressionMultiply* Node = AddExpression<UMaterialExpressionMultiply>(Material);
		Node->A.Connect(0, A);
		Node->ConstB = B;
		return Node;
	}

	constexpr float GrassEnd = 4600.f;    // cm from the camera: here the last tufts are gone, see AStreetLife::GrassDistance
	constexpr float GrassFade = 1800.f;

	/** How far the wind pushes a tuft of grass: gusts run over the meadow, and only the tips move. */
	UMaterialExpression* AddWind(UMaterial* Material)
	{
		constexpr float GustLength = 900.f;   // cm
		UMaterialExpression* Place = Multiply(Material, AddExpression<UMaterialExpressionWorldPosition>(Material), 1.f / GustLength);
		UMaterialExpressionAdd* Along = AddExpression<UMaterialExpressionAdd>(Material);
		Along->A.Connect(0, Parts(Material, Place, true, false, false));
		Along->B.Connect(0, Parts(Material, Place, false, true, false));
		UMaterialExpressionAdd* Moment = AddExpression<UMaterialExpressionAdd>(Material);
		Moment->A.Connect(0, Along);
		Moment->B.Connect(0, Multiply(Material, AddExpression<UMaterialExpressionTime>(Material), 0.35f));
		UMaterialExpressionSine* Gust = AddExpression<UMaterialExpressionSine>(Material);
		Gust->Input.Connect(0, Moment);

		// The picture of the tuft is in the top quarter of the sheet: 1 at the tips, 0 at the ground
		UMaterialExpressionSubtract* Tip = AddExpression<UMaterialExpressionSubtract>(Material);
		Tip->ConstA = 1.f;
		Tip->B.Connect(0, Multiply(Material, Parts(Material, AddExpression<UMaterialExpressionTextureCoordinate>(Material), false, true, false), 4.f));
		UMaterialExpressionConstant3Vector* Push = AddExpression<UMaterialExpressionConstant3Vector>(Material);
		Push->Constant = FLinearColor(5.f, 3.f, 0.f);

		// Far away the tufts sink into the ground bit by bit, so that nobody sees where they end
		UMaterialExpressionDistance* Away = AddExpression<UMaterialExpressionDistance>(Material);
		Away->A.Connect(0, AddExpression<UMaterialExpressionWorldPosition>(Material));
		Away->B.Connect(0, AddExpression<UMaterialExpressionCameraPositionWS>(Material));
		UMaterialExpressionSubtract* Beyond = AddExpression<UMaterialExpressionSubtract>(Material);
		Beyond->A.Connect(0, Multiply(Material, Away, 1.f / GrassFade));
		Beyond->ConstB = GrassEnd / GrassFade - 1.f;
		UMaterialExpressionSaturate* Gone = AddExpression<UMaterialExpressionSaturate>(Material);
		Gone->Input.Connect(0, Beyond);
		UMaterialExpressionConstant3Vector* Sink = AddExpression<UMaterialExpressionConstant3Vector>(Material);
		Sink->Constant = FLinearColor(0.f, 0.f, -70.f);
		UMaterialExpressionAdd* Both = AddExpression<UMaterialExpressionAdd>(Material);
		Both->A.Connect(0, Multiply(Material, Multiply(Material, Gust, Tip), Push));
		Both->B.Connect(0, Multiply(Material, Multiply(Material, Gone, Tip), Sink));
		return Both;
	}

	/** One layer of waves that drifts over the water. Speeds in pictures per second. */
	UMaterialExpression* AddWaves(UMaterial* Material, float WaveSize, float SpeedX, float SpeedY)
	{
		UMaterialExpression* Place = Multiply(Material, AddExpression<UMaterialExpressionWorldPosition>(Material), 1.f / WaveSize);
		UMaterialExpressionPanner* Drift = AddExpression<UMaterialExpressionPanner>(Material);
		Drift->Coordinate.Connect(0, Parts(Material, Place, true, true, false));
		Drift->SpeedX = SpeedX;
		Drift->SpeedY = SpeedY;
		UMaterialExpressionTextureSampleParameter2D* Waves = AddPicture(Material, TEXT("Waves"), 1.f);
		Waves->Coordinates.Connect(0, Drift);
		return Waves;
	}

	/** Rock on a steep face: the picture hangs on it like on a wall, from the south or from the east. Put on from above, it would be stretched into stripes. */
	UMaterialExpression* AddRock(UMaterial* Material, UMaterialExpression* Normal)
	{
		constexpr float RockPictureSize = 1200.f;   // cm
		UMaterialExpression* Place = Multiply(Material, AddExpression<UMaterialExpressionWorldPosition>(Material), 1.f / RockPictureSize);
		UMaterialExpressionTextureSampleParameter2D* South = AddPicture(Material, TEXT("Rock"), 1.f);
		South->Coordinates.Connect(0, Parts(Material, Place, true, false, true));
		UMaterialExpressionTextureSampleParameter2D* East = AddPicture(Material, TEXT("Rock"), 1.f);
		East->Coordinates.Connect(0, Parts(Material, Place, false, true, true));

		UMaterialExpression* X = Parts(Material, Normal, true, false, false);
		UMaterialExpression* Y = Parts(Material, Normal, false, true, false);
		UMaterialExpressionSubtract* MoreEast = AddExpression<UMaterialExpressionSubtract>(Material);
		MoreEast->A.Connect(0, Multiply(Material, Multiply(Material, X, X), 6.f));
		MoreEast->B.Connect(0, Multiply(Material, Multiply(Material, Y, Y), 6.f));
		UMaterialExpressionSubtract* Shifted = AddExpression<UMaterialExpressionSubtract>(Material);
		Shifted->A.Connect(0, MoreEast);
		Shifted->ConstB = -0.5f;
		UMaterialExpressionSaturate* Share = AddExpression<UMaterialExpressionSaturate>(Material);
		Share->Input.Connect(0, Shifted);
		return Mixture(Material, South, East, Share);
	}
#endif

	/**
	 * Roads and ground: with large soft patches on top, so that nobody sees how the picture repeats.
	 * The ground also changes between grass and paving stones (alpha of the corners), and is bare rock where it is steep.
	 */
	UMaterialInterface* WideParent(bool bGround)
	{
		static TStrongObjectPtr<UMaterialInterface> Parents[2];
		TStrongObjectPtr<UMaterialInterface>& Parent = Parents[bGround ? 1 : 0];
#if WITH_EDITOR
		if (!Parent.IsValid())
		{
			UMaterial* Material = NewObject<UMaterial>(GetTransientPackage(), bGround ? TEXT("M_IslandGround") : TEXT("M_IslandRoad"), RF_Transient);
			UMaterialEditorOnlyData* Inputs = Material->GetEditorOnlyData();
			UMaterialExpressionVertexColor* Corner = AddExpression<UMaterialExpressionVertexColor>(Material);
			UMaterialExpression* Color = Multiply(Material, Corner, Corner);
			UMaterialExpression* Picture = AddPicture(Material, TEXT("Picture"), bGround ? 1.75f : 1.f);
			if (bGround)
			{
				UMaterialExpressionLinearInterpolate* Grown = Mixture(Material, AddPicture(Material, TEXT("Yard"), 1.f), Picture, Corner);
				Grown->Alpha.Connect(4, Corner);
				Picture = Grown;
			}
			Color = Multiply(Material, Color, Picture);
			if (bGround)
			{
				// Steeper than about 40 degrees
				UMaterialExpression* Normal = AddExpression<UMaterialExpressionVertexNormalWS>(Material);
				UMaterialExpressionSubtract* Over = AddExpression<UMaterialExpressionSubtract>(Material);
				Over->ConstA = 0.78f;
				Over->B.Connect(0, Parts(Material, Normal, false, false, true));
				UMaterialExpressionSaturate* Steep = AddExpression<UMaterialExpressionSaturate>(Material);
				Steep->Input.Connect(0, Multiply(Material, Over, 9.f));
				UMaterialExpressionConstant3Vector* Stone = AddExpression<UMaterialExpressionConstant3Vector>(Material);
				Stone->Constant = FLinearColor(0.42f, 0.40f, 0.37f);
				Color = Mixture(Material, Color, Multiply(Material, Stone, AddRock(Material, Normal)), Steep);
			}
			// The patches are about 0.6 bright as light
			Inputs->BaseColor.Connect(0, Multiply(Material, Color, Multiply(Material, AddPicture(Material, TEXT("Clouds"), 0.125f), 1.6f)));
			Inputs->Roughness.Connect(0, AddNumber(Material, bGround ? 0.95f : 0.85f));
			Inputs->Specular.Connect(0, AddNumber(Material, bGround ? 0.12f : 0.3f));
			Material->PreEditChange(nullptr);
			Material->PostEditChange();
			Parent.Reset(Material);
		}
#endif
		return Parent.Get();
	}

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

				// The see-through part of the picture says how matt a place is: 0 is glass. Pictures without one are matt everywhere
				const auto Blend = [Material, Picture](float Glass, float Wall)
				{
					UMaterialExpressionLinearInterpolate* Node = AddExpression<UMaterialExpressionLinearInterpolate>(Material);
					Node->ConstA = Glass;
					Node->ConstB = Wall;
					Node->Alpha.Connect(4, Picture);
					return Node;
				};
				Inputs->Roughness.Connect(0, Blend(0.14f, 0.88f));
				Inputs->Specular.Connect(0, Blend(0.7f, 0.2f));
			}
			else
			{
				Inputs->BaseColor.Connect(0, Light);
				Inputs->Roughness.Connect(0, AddNumber(Material, 0.88f));
				Inputs->Specular.Connect(0, AddNumber(Material, 0.2f));
			}

			Material->PreEditChange(nullptr);
			Material->PostEditChange();
			Parent.Reset(Material);
		}
#endif
		return Parent.Get();
	}

	/** Leaves: cut out of the picture, lit from both sides, and the sun shines a bit through them. */
	UMaterialInterface* LeavesParent(bool bWind)
	{
		static TStrongObjectPtr<UMaterialInterface> Parents[2];
		TStrongObjectPtr<UMaterialInterface>& Leaves = Parents[bWind ? 1 : 0];
#if WITH_EDITOR
		if (!Leaves.IsValid())
		{
			UMaterial* Material = NewObject<UMaterial>(GetTransientPackage(), bWind ? TEXT("M_IslandGrass") : TEXT("M_IslandLeaves"), RF_Transient);
			UMaterialEditorOnlyData* Inputs = Material->GetEditorOnlyData();
			Material->BlendMode = BLEND_Masked;
			Material->OpacityMaskClipValue = 0.35f;
			Material->TwoSided = true;
			Material->SetShadingModel(MSM_TwoSidedFoliage);
			// Both sides use the direction that the crown has there, otherwise every second bunch would be dark
			Material->bTangentSpaceNormal = false;
			Inputs->Normal.Connect(0, AddExpression<UMaterialExpressionVertexNormalWS>(Material));

			UMaterialExpressionVertexColor* Corner = AddExpression<UMaterialExpressionVertexColor>(Material);
			UMaterialExpressionMultiply* Light = AddExpression<UMaterialExpressionMultiply>(Material);
			Light->A.Connect(0, Corner);
			Light->B.Connect(0, Corner);
			UMaterialExpressionTextureSampleParameter2D* Picture = AddExpression<UMaterialExpressionTextureSampleParameter2D>(Material);
			Picture->ParameterName = TEXT("Picture");
			Picture->Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/DefaultTexture.DefaultTexture"));
			Picture->SamplerType = SAMPLERTYPE_Color;
			UMaterialExpressionMultiply* Both = AddExpression<UMaterialExpressionMultiply>(Material);
			Both->A.Connect(0, Light);
			Both->B.Connect(0, Picture);
			UMaterialExpressionMultiply* Through = AddExpression<UMaterialExpressionMultiply>(Material);
			Through->A.Connect(0, Both);
			Through->ConstB = bWind ? 0.15f : 0.45f;

			Inputs->BaseColor.Connect(0, Both);
			Inputs->SubsurfaceColor.Connect(0, Through);
			if (!bWind)
			{
				// Pictures of trees (alpha 0) lose their leaves from 40 to 25 m, where the branches of the real crown take over
				UMaterialExpressionDistance* Away = AddExpression<UMaterialExpressionDistance>(Material);
				Away->A.Connect(0, AddExpression<UMaterialExpressionWorldPosition>(Material));
				Away->B.Connect(0, AddExpression<UMaterialExpressionCameraPositionWS>(Material));
				UMaterialExpressionSubtract* Beyond = AddExpression<UMaterialExpressionSubtract>(Material);
				Beyond->A.Connect(0, Multiply(Material, Away, 1.f / 1500.f));
				Beyond->ConstB = 2500.f / 1500.f;
				UMaterialExpressionSaturate* Far = AddExpression<UMaterialExpressionSaturate>(Material);
				Far->Input.Connect(0, Beyond);
				UMaterialExpressionAdd* Either = AddExpression<UMaterialExpressionAdd>(Material);
				Either->A.Connect(0, Far);
				Either->B.Connect(4, Corner);
				UMaterialExpressionSaturate* Shown = AddExpression<UMaterialExpressionSaturate>(Material);
				Shown->Input.Connect(0, Either);
				UMaterialExpressionMultiply* Mask = AddExpression<UMaterialExpressionMultiply>(Material);
				Mask->A.Connect(4, Picture);
				Mask->B.Connect(0, Shown);
				Inputs->OpacityMask.Connect(0, Mask);
			}
			else
			{
				Inputs->OpacityMask.Connect(4, Picture);
				Inputs->WorldPositionOffset.Connect(0, AddWind(Material));
			}
			Inputs->Roughness.Connect(0, AddNumber(Material, 0.75f));
			Inputs->Specular.Connect(0, AddNumber(Material, 0.15f));
			Material->PreEditChange(nullptr);
			Material->PostEditChange();
			Leaves.Reset(Material);
		}
#endif
		return Leaves.Get();
	}

	UMaterialInterface* WaterParent()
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

			// Two layers of waves cross each other. Each picture holds directions as 0 to 1, so the sum minus 1 is their middle
			Material->bTangentSpaceNormal = false;
			UMaterialExpressionAdd* Both = AddExpression<UMaterialExpressionAdd>(Material);
			Both->A.Connect(0, AddWaves(Material, 1400.f, 0.045f, 0.02f));
			Both->B.Connect(0, AddWaves(Material, 3700.f, -0.012f, 0.02f));
			UMaterialExpressionSubtract* Direction = AddExpression<UMaterialExpressionSubtract>(Material);
			Direction->A.Connect(0, Both);
			Direction->ConstB = 1.f;
			Inputs->Normal.Connect(0, Direction);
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
		TEXT("T_MapGround.jpg"), TEXT("T_MapAsphalt.jpg"), TEXT("T_MapOldTown.png"), TEXT("T_MapCityBlock.png"), TEXT("T_MapApartments.png"),
		TEXT("T_MapHouse.png"), TEXT("T_MapHall.png"), TEXT("T_MapGlass.png"), TEXT("T_MapGroundFloor.png"), TEXT("T_MapRoof.jpg"),
		nullptr, TEXT("T_MapLeaves.png"), nullptr, TEXT("T_MapPavement.jpg") };
	static_assert(UE_ARRAY_COUNT(Pictures) == static_cast<int32>(EIslandLayer::Count), "One picture (or none) for each layer");

	if (Layer == EIslandLayer::Water)
	{
		UMaterialInterface* Water = WaterParent();
		UTexture2D* Waves = AutoMaterials::LoadTexture(TEXT("T_MapWaves.jpg"));
		if (!Water || !Waves)
		{
			return Water;
		}
		UMaterialInstanceDynamic* Surface = UMaterialInstanceDynamic::Create(Water, Owner);
		Surface->SetTextureParameterValue(TEXT("Waves"), Waves);
		return Surface;
	}
	const TCHAR* FileName = Pictures[static_cast<int32>(Layer)];
	UTexture2D* Texture = FileName ? AutoMaterials::LoadTexture(FileName) : nullptr;
	const bool bGround = Layer == EIslandLayer::Ground;
	const bool bWide = bGround || Layer == EIslandLayer::Asphalt || Layer == EIslandLayer::Pavement;
	UMaterialInterface* Parent = !Texture ? ColoredParent(false) : Layer == EIslandLayer::Leaves ? LeavesParent(false) : bWide ? WideParent(bGround) : ColoredParent(true);
	if (!Parent || !Texture)
	{
		return Parent;
	}
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Parent, Owner);
	Material->SetTextureParameterValue(TEXT("Picture"), Texture);
	if (bWide)
	{
		Material->SetTextureParameterValue(TEXT("Clouds"), AutoMaterials::LoadTexture(TEXT("T_MapClouds.jpg")));
	}
	if (bGround)
	{
		Material->SetTextureParameterValue(TEXT("Yard"), AutoMaterials::LoadTexture(TEXT("T_MapYard.jpg")));
		Material->SetTextureParameterValue(TEXT("Rock"), AutoMaterials::LoadTexture(TEXT("T_MapRock.jpg")));
	}
	return Material;
}

UMaterialInterface* IslandMaterials::GetGrass(UObject* Owner)
{
	UMaterialInterface* Parent = LeavesParent(true);
	UTexture2D* Texture = AutoMaterials::LoadTexture(TEXT("T_MapLeaves.png"));
	if (!Parent || !Texture)
	{
		return Parent;
	}
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Parent, Owner);
	Material->SetTextureParameterValue(TEXT("Picture"), Texture);
	return Material;
}
