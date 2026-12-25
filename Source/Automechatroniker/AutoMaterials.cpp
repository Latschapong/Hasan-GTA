// Grand Theft Automechatroniker

#include "AutoMaterials.h"
#include "Automechatroniker.h"

#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Paths.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_EDITOR
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionDepthFade.h"
#include "Materials/MaterialExpressionFresnel.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionSaturate.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSubtract.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexColor.h"
#endif

namespace
{
	/** Makes a texture out of BGRA pixels, including all smaller versions (mips), so it does not shimmer far away. */
	UTexture2D* MakeTexture(TArray<FColor> Pixels, int32 Size, bool bIsColor)
	{
		UTexture2D* Texture = NewObject<UTexture2D>(GetTransientPackage(), NAME_None, RF_Transient);
		FTexturePlatformData* Data = new FTexturePlatformData();
		Data->SizeX = Size;
		Data->SizeY = Size;
		Data->PixelFormat = PF_B8G8R8A8;

		for (int32 MipSize = Size; MipSize >= 1; MipSize /= 2)
		{
			FTexture2DMipMap* Mip = new FTexture2DMipMap(MipSize, MipSize);
			Data->Mips.Add(Mip);
			Mip->BulkData.Lock(LOCK_READ_WRITE);
			void* Target = Mip->BulkData.Realloc(static_cast<int64>(MipSize) * MipSize * sizeof(FColor));
			FMemory::Memcpy(Target, Pixels.GetData(), static_cast<SIZE_T>(MipSize) * MipSize * sizeof(FColor));
			Mip->BulkData.Unlock();

			// Every pixel of the next version is the average of four. A bit less see-through, so that leaves do not get thinner far away
			const int32 Half = MipSize / 2;
			TArray<FColor> Smaller;
			Smaller.SetNumUninitialized(Half * Half);
			for (int32 Y = 0; Y < Half; ++Y)
			{
				for (int32 X = 0; X < Half; ++X)
				{
					const FColor& A = Pixels[2 * Y * MipSize + 2 * X];
					const FColor& B = Pixels[2 * Y * MipSize + 2 * X + 1];
					const FColor& C = Pixels[(2 * Y + 1) * MipSize + 2 * X];
					const FColor& D = Pixels[(2 * Y + 1) * MipSize + 2 * X + 1];
					Smaller[Y * Half + X] = FColor(
						static_cast<uint8>((A.R + B.R + C.R + D.R + 2) / 4),
						static_cast<uint8>((A.G + B.G + C.G + D.G + 2) / 4),
						static_cast<uint8>((A.B + B.B + C.B + D.B + 2) / 4),
						static_cast<uint8>(FMath::Min((A.A + B.A + C.A + D.A) * 9 / 32, 255)));
				}
			}
			Pixels = MoveTemp(Smaller);
		}

		Texture->SetPlatformData(Data);
		Texture->SRGB = bIsColor;
		Texture->NeverStream = true;
		Texture->Filter = TF_Trilinear;
		Texture->UpdateResource();
		return Texture;
	}

#if WITH_EDITOR
	template <class T>
	T* AddNode(UMaterial* Material)
	{
		T* Node = NewObject<T>(Material);
		Material->GetExpressionCollection().AddExpression(Node);
		return Node;
	}

	UMaterial* BeginMaterial(const TCHAR* Name)
	{
		return NewObject<UMaterial>(GetTransientPackage(), Name, RF_Transient);
	}

	void FinishMaterial(UMaterial* Material)
	{
		Material->PreEditChange(nullptr);
		Material->PostEditChange();
	}
#endif

	/** Lit: texture = colour. */
	UMaterialInterface* TexturedParent()
	{
		static TStrongObjectPtr<UMaterialInterface> Parent;
#if WITH_EDITOR
		if (!Parent.IsValid())
		{
			UMaterial* Material = BeginMaterial(TEXT("M_AutoTextured"));

			UMaterialExpressionTextureSampleParameter2D* Picture = AddNode<UMaterialExpressionTextureSampleParameter2D>(Material);
			Picture->ParameterName = TEXT("Picture");
			Picture->Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/DefaultTexture.DefaultTexture"));
			Picture->SamplerType = SAMPLERTYPE_Color;

			UMaterialExpressionConstant* Roughness = AddNode<UMaterialExpressionConstant>(Material);
			Roughness->R = 0.78f;
			UMaterialExpressionConstant* Specular = AddNode<UMaterialExpressionConstant>(Material);
			Specular->R = 0.25f;

			UMaterialEditorOnlyData* Inputs = Material->GetEditorOnlyData();
			Inputs->BaseColor.Connect(0, Picture);
			Inputs->Roughness.Connect(0, Roughness);
			Inputs->Specular.Connect(0, Specular);
			FinishMaterial(Material);
			Parent.Reset(Material);
		}
#endif
		return Parent.Get();
	}

	/**
	 * Car paint. Where the red part of the vertex colour goes down, the paint comes off along the scratches of a picture
	 * and shows bare metal. The green part darkens folds.
	 */
	UMaterialInterface* CarPaintParent()
	{
		static TStrongObjectPtr<UMaterialInterface> Parent;
#if WITH_EDITOR
		if (!Parent.IsValid())
		{
			UMaterial* Material = BeginMaterial(TEXT("M_AutoCarPaint"));
			UMaterialExpressionVectorParameter* Color = AddNode<UMaterialExpressionVectorParameter>(Material);
			Color->ParameterName = TEXT("Color");
			Color->DefaultValue = FLinearColor(0.37f, 0.018f, 0.012f);
			UMaterialExpressionTextureSampleParameter2D* Picture = AddNode<UMaterialExpressionTextureSampleParameter2D>(Material);
			Picture->ParameterName = TEXT("Picture");
			Picture->Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/DefaultTexture.DefaultTexture"));
			Picture->SamplerType = SAMPLERTYPE_Color;
			UMaterialExpressionVertexColor* Health = AddNode<UMaterialExpressionVertexColor>(Material);

			// Bare = how much brighter the picture is than the paint is healthy, with a hard edge
			UMaterialExpressionSubtract* Over = AddNode<UMaterialExpressionSubtract>(Material);
			Over->A.Connect(1, Picture);
			Over->B.Connect(1, Health);
			UMaterialExpressionMultiply* Harder = AddNode<UMaterialExpressionMultiply>(Material);
			Harder->A.Connect(0, Over);
			Harder->ConstB = 7.f;
			UMaterialExpressionSaturate* Bare = AddNode<UMaterialExpressionSaturate>(Material);
			Bare->Input.Connect(0, Harder);

			auto Blend = [Material, Bare](float Painted, float Scratched)
			{
				UMaterialExpressionLinearInterpolate* Node = AddNode<UMaterialExpressionLinearInterpolate>(Material);
				Node->ConstA = Painted;
				Node->ConstB = Scratched;
				Node->Alpha.Connect(0, Bare);
				return Node;
			};
			UMaterialExpressionConstant3Vector* Metal = AddNode<UMaterialExpressionConstant3Vector>(Material);
			Metal->Constant = FLinearColor(0.27f, 0.255f, 0.24f);
			UMaterialExpressionLinearInterpolate* Surface = Blend(0.f, 0.f);
			Surface->A.Connect(0, Color);
			Surface->B.Connect(0, Metal);

			UMaterialExpressionLinearInterpolate* Light = AddNode<UMaterialExpressionLinearInterpolate>(Material);
			Light->ConstA = 0.3f;
			Light->ConstB = 1.f;
			Light->Alpha.Connect(2, Health);
			UMaterialExpressionMultiply* Shaded = AddNode<UMaterialExpressionMultiply>(Material);
			Shaded->A.Connect(0, Surface);
			Shaded->B.Connect(0, Light);

			UMaterialEditorOnlyData* Inputs = Material->GetEditorOnlyData();
			Inputs->BaseColor.Connect(0, Shaded);
			Inputs->Metallic.Connect(0, Blend(0.f, 0.55f));
			Inputs->Roughness.Connect(0, Blend(0.42f, 0.55f));
			FinishMaterial(Material);
			Parent.Reset(Material);
		}
#endif
		return Parent.Get();
	}

	/**
	 * Car windows: tinted, see-through from the front, mirroring the sky from the side.
	 * Cracked: the bright lines of a picture lie on top and cannot be seen through.
	 */
	UMaterialInterface* GlassParent(bool bCracked)
	{
		static TStrongObjectPtr<UMaterialInterface> Parents[2];
		TStrongObjectPtr<UMaterialInterface>& Parent = Parents[bCracked ? 1 : 0];
#if WITH_EDITOR
		if (!Parent.IsValid())
		{
			UMaterial* Material = BeginMaterial(bCracked ? TEXT("M_AutoGlassCracked") : TEXT("M_AutoGlass"));
			Material->BlendMode = BLEND_Translucent;
			Material->TranslucencyLightingMode = TLM_SurfacePerPixelLighting; // real reflections on see-through things
			UMaterialEditorOnlyData* Inputs = Material->GetEditorOnlyData();

			UMaterialExpressionConstant* Roughness = AddNode<UMaterialExpressionConstant>(Material);
			Roughness->R = bCracked ? 0.35f : 0.06f;
			Inputs->Roughness.Connect(0, Roughness);

			// Straight on you see through, at a flat angle it mirrors
			UMaterialExpressionFresnel* Angle = AddNode<UMaterialExpressionFresnel>(Material);
			Angle->Exponent = 3.5f;
			Angle->BaseReflectFraction = 0.3f;

			if (bCracked)
			{
				UMaterialExpressionTextureSampleParameter2D* Picture = AddNode<UMaterialExpressionTextureSampleParameter2D>(Material);
				Picture->ParameterName = TEXT("Picture");
				Picture->Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/DefaultTexture.DefaultTexture"));
				Picture->SamplerType = SAMPLERTYPE_Color;
				Inputs->BaseColor.Connect(0, Picture);

				UMaterialExpressionMultiply* Lines = AddNode<UMaterialExpressionMultiply>(Material);
				Lines->A.Connect(2, Picture); // its green part = how bright
				Lines->ConstB = 1.6f;
				UMaterialExpressionAdd* Opacity = AddNode<UMaterialExpressionAdd>(Material);
				Opacity->A.Connect(0, Lines);
				Opacity->B.Connect(0, Angle);
				Inputs->Opacity.Connect(0, Opacity);
			}
			else
			{
				UMaterialExpressionConstant3Vector* Tint = AddNode<UMaterialExpressionConstant3Vector>(Material);
				Tint->Constant = FLinearColor(0.012f, 0.026f, 0.030f);
				Inputs->BaseColor.Connect(0, Tint);
				Inputs->Opacity.Connect(0, Angle);
			}
			FinishMaterial(Material);
			Parent.Reset(Material);
		}
#endif
		return Parent.Get();
	}

	/** The pixels of a file in Art/Textures. 0 = there is none */
	int32 ReadPixels(const TCHAR* FileName, TArray<FColor>& OutPixels)
	{
		const FString Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("Art"), TEXT("Textures"), FileName);
		FImage Image;
		if (!FImageUtils::LoadImage(*Path, Image))
		{
			UE_LOG(LogAuto, Warning, TEXT("Texture not found: %s"), *Path);
			return 0;
		}
		Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		if (Image.SizeX != Image.SizeY || !FMath::IsPowerOfTwo(Image.SizeX))
		{
			UE_LOG(LogAuto, Warning, TEXT("Texture must be square with a size like 1024 or 2048: %s"), *Path);
			return 0;
		}
		const TArrayView64<FColor> View = Image.AsBGRA8();
		OutPixels.Reset();
		OutPixels.Append(View.GetData(), static_cast<int32>(View.Num()));
		return Image.SizeX;
	}

	/** What the person of PersonMix wears right now */
	struct FMixedPicture
	{
		TArray<uint8> Parts;
		TArray<FColor> Pixels;
		TArray<FString> Files;
		int32 Size = 0;
		TStrongObjectPtr<UTexture2D> Texture;

		void Update(const TCHAR* PartsFile, const TArray<const TCHAR*>& NewFiles)
		{
			TArray<FColor> Read;
			if (Size == 0)
			{
				Size = ReadPixels(PartsFile, Read);
				Parts.SetNumUninitialized(Read.Num());
				for (int32 Index = 0; Index < Read.Num(); ++Index)
				{
					Parts[Index] = static_cast<uint8>((Read[Index].G + 15) / 30);
				}
				Pixels.Init(FColor(128, 128, 128, 255), Read.Num());
			}
			Files.SetNum(NewFiles.Num());
			bool bChanged = false;
			for (int32 First = 0; First < NewFiles.Num(); ++First)
			{
				if (Files[First] == NewFiles[First])
				{
					continue;
				}
				// Every other part from the same picture comes along, so that it is only read once
				const FString File = NewFiles[First];
				uint32 Wanted = 0;
				for (int32 Part = First; Part < NewFiles.Num(); ++Part)
				{
					if (File == NewFiles[Part])
					{
						Wanted |= 1u << Part;
						Files[Part] = File;
					}
				}
				if (ReadPixels(*File, Read) != Size)
				{
					continue;
				}
				for (int32 Index = 0; Index < Read.Num(); ++Index)
				{
					if (Wanted >> Parts[Index] & 1u)
					{
						Pixels[Index] = Read[Index];
					}
				}
				bChanged = true;
			}
			if (bChanged && Size > 0)
			{
				Texture.Reset(MakeTexture(Pixels, Size, true));
			}
		}
	};
}

UTexture2D* AutoMaterials::LoadTexture(const TCHAR* FileName)
{
	static TMap<FString, TStrongObjectPtr<UTexture2D>> Loaded;
	if (const TStrongObjectPtr<UTexture2D>* Known = Loaded.Find(FileName))
	{
		return Known->Get();
	}

	TArray<FColor> Pixels;
	const int32 Size = ReadPixels(FileName, Pixels);
	if (Size == 0)
	{
		return nullptr;
	}
	UTexture2D* Texture = MakeTexture(MoveTemp(Pixels), Size, true);
	Loaded.Add(FileName, TStrongObjectPtr<UTexture2D>(Texture));
	return Texture;
}

UTexture2D* AutoMaterials::MakePicture(TArray<FColor> Pixels, int32 Size)
{
	return Pixels.Num() == Size * Size ? MakeTexture(MoveTemp(Pixels), Size, true) : nullptr;
}

UMaterialInterface* AutoMaterials::CarPaint(UObject* Owner, const FLinearColor& Color)
{
	UMaterialInterface* Parent = CarPaintParent();
	UTexture2D* Texture = LoadTexture(TEXT("T_Scratches.jpg"));
	if (!Parent || !Texture)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Parent, Owner);
	Material->SetVectorParameterValue(TEXT("Color"), Color);
	Material->SetTextureParameterValue(TEXT("Picture"), Texture);
	return Material;
}

UMaterialInterface* AutoMaterials::Glass()
{
	return GlassParent(false);
}

UMaterialInterface* AutoMaterials::CrackedGlass(UObject* Owner, const TCHAR* FileName)
{
	UMaterialInterface* Parent = GlassParent(true);
	UTexture2D* Texture = LoadTexture(FileName);
	if (!Parent || !Texture)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Parent, Owner);
	Material->SetTextureParameterValue(TEXT("Picture"), Texture);
	return Material;
}

UMaterialInterface* AutoMaterials::Textured(UObject* Owner, const TCHAR* FileName)
{
	UMaterialInterface* Parent = TexturedParent();
	UTexture2D* Texture = LoadTexture(FileName);
	if (!Parent || !Texture)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Parent, Owner);
	Material->SetTextureParameterValue(TEXT("Picture"), Texture);
	return Material;
}

UMaterialInterface* AutoMaterials::SoftPuff()
{
	static TStrongObjectPtr<UMaterialInterface> Parent;
#if WITH_EDITOR
	if (!Parent.IsValid())
	{
		// A round, slightly lumpy cloud
		const int32 Size = 128;
		TArray<FColor> Pixels;
		Pixels.SetNumUninitialized(Size * Size);
		for (int32 Y = 0; Y < Size; ++Y)
		{
			for (int32 X = 0; X < Size; ++X)
			{
				const FVector2D P((X + 0.5) / Size * 2.0 - 1.0, (Y + 0.5) / Size * 2.0 - 1.0);
				const float Lumps = FMath::PerlinNoise2D(P * 2.3) * 0.35f + FMath::PerlinNoise2D(P * 5.1) * 0.18f;
				const float Edge = FMath::Clamp(1.f - static_cast<float>(P.Size()) * 1.12f, 0.f, 1.f);
				const float Alpha = FMath::Clamp(Edge * (1.25f + 1.6f * Lumps), 0.f, 1.f);
				const uint8 Value = static_cast<uint8>(255.f * Alpha * Alpha * (3.f - 2.f * Alpha));
				Pixels[Y * Size + X] = FColor(Value, Value, Value, 255);
			}
		}
		UTexture2D* Cloud = MakeTexture(MoveTemp(Pixels), Size, false);

		UMaterial* Material = BeginMaterial(TEXT("M_AutoPuff"));
		Material->BlendMode = BLEND_Translucent;
		Material->SetShadingModel(MSM_Unlit);
		Material->TwoSided = true;

		UMaterialExpressionTextureSampleParameter2D* Picture = AddNode<UMaterialExpressionTextureSampleParameter2D>(Material);
		Picture->ParameterName = TEXT("Picture");
		Picture->Texture = Cloud;
		Picture->SamplerType = SAMPLERTYPE_LinearColor;

		UMaterialExpressionVectorParameter* Color = AddNode<UMaterialExpressionVectorParameter>(Material);
		Color->ParameterName = TEXT("Color");
		Color->DefaultValue = FLinearColor(0.2f, 0.2f, 0.2f, 0.5f);

		// Opacity = cloud * strength (the alpha of the colour)
		UMaterialExpressionMultiply* Opacity = AddNode<UMaterialExpressionMultiply>(Material);
		Opacity->A.Connect(1, Picture);
		Opacity->B.Connect(4, Color);

		// Fire and smoke fade out where they touch the ground, instead of ending in a straight line
		UMaterialExpressionScalarParameter* Soft = AddNode<UMaterialExpressionScalarParameter>(Material);
		Soft->ParameterName = TEXT("Soft");
		Soft->DefaultValue = 28.f;
		UMaterialExpressionDepthFade* Fade = AddNode<UMaterialExpressionDepthFade>(Material);
		Fade->InOpacity.Connect(0, Opacity);
		Fade->FadeDistance.Connect(0, Soft);

		UMaterialEditorOnlyData* Inputs = Material->GetEditorOnlyData();
		Inputs->EmissiveColor.Connect(0, Color);
		Inputs->Opacity.Connect(0, Fade);
		FinishMaterial(Material);
		Parent.Reset(Material);
	}
#endif
	return Parent.Get();
}

UMaterialInterface* AutoMaterials::Paint()
{
	static TStrongObjectPtr<UMaterialInterface> Parent;
#if WITH_EDITOR
	if (!Parent.IsValid())
	{
		// Dense in the middle, and single dots at the edge
		const int32 Size = 64;
		TArray<FColor> Pixels;
		Pixels.SetNumUninitialized(Size * Size);
		FRandomStream Dice(36);
		for (int32 Y = 0; Y < Size; ++Y)
		{
			for (int32 X = 0; X < Size; ++X)
			{
				const FVector2D P((X + 0.5) / Size * 2.0 - 1.0, (Y + 0.5) / Size * 2.0 - 1.0);
				const float Full = FMath::Clamp(1.55f * (1.f - static_cast<float>(P.Size())), 0.f, 1.f);
				const float Alpha = FMath::Clamp(Full * Full * (3.f - 2.f * Full) * Dice.FRandRange(0.6f, 1.25f), 0.f, 1.f);
				const uint8 Value = static_cast<uint8>(255.f * Alpha);
				Pixels[Y * Size + X] = FColor(Value, Value, Value, 255);
			}
		}
		UTexture2D* Spot = MakeTexture(MoveTemp(Pixels), Size, false);

		UMaterial* Material = BeginMaterial(TEXT("M_AutoPaint"));
		Material->BlendMode = BLEND_Translucent;
		Material->TranslucencyLightingMode = TLM_SurfacePerPixelLighting;
		Material->TwoSided = true;

		UMaterialExpressionTextureSampleParameter2D* Picture = AddNode<UMaterialExpressionTextureSampleParameter2D>(Material);
		Picture->ParameterName = TEXT("Picture");
		Picture->Texture = Spot;
		Picture->SamplerType = SAMPLERTYPE_LinearColor;
		UMaterialExpressionVertexColor* Ink = AddNode<UMaterialExpressionVertexColor>(Material);
		UMaterialExpressionMultiply* Opacity = AddNode<UMaterialExpressionMultiply>(Material);
		Opacity->A.Connect(1, Picture);
		Opacity->B.Connect(4, Ink);
		UMaterialExpressionConstant* Roughness = AddNode<UMaterialExpressionConstant>(Material);
		Roughness->R = 0.55f;

		UMaterialEditorOnlyData* Inputs = Material->GetEditorOnlyData();
		Inputs->BaseColor.Connect(0, Ink);
		Inputs->Opacity.Connect(0, Opacity);
		Inputs->Roughness.Connect(0, Roughness);
		FinishMaterial(Material);
		Parent.Reset(Material);
	}
#endif
	return Parent.Get();
}

UMaterialInterface* AutoMaterials::Person(UObject* Owner, const TCHAR* FileName)
{
	static TStrongObjectPtr<UMaterialInterface> Parent;
#if WITH_EDITOR
	if (!Parent.IsValid())
	{
		UMaterial* Material = BeginMaterial(TEXT("M_AutoPerson"));
		UMaterialExpressionTextureSampleParameter2D* Picture = AddNode<UMaterialExpressionTextureSampleParameter2D>(Material);
		Picture->ParameterName = TEXT("Picture");
		Picture->Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/DefaultTexture.DefaultTexture"));
		Picture->SamplerType = SAMPLERTYPE_Color;
		UMaterialExpressionVertexColor* State = AddNode<UMaterialExpressionVertexColor>(Material);

		// Blood soaks into the bright threads first: that gives the edge of a stain its shape
		UMaterialExpressionMultiply* Threads = AddNode<UMaterialExpressionMultiply>(Material);
		Threads->A.Connect(2, Picture);
		Threads->ConstB = 0.45f;
		UMaterialExpressionSubtract* Clean = AddNode<UMaterialExpressionSubtract>(Material);
		Clean->ConstA = 0.95f;
		Clean->B.Connect(1, State);
		UMaterialExpressionAdd* Soaked = AddNode<UMaterialExpressionAdd>(Material);
		Soaked->A.Connect(0, Clean);
		Soaked->B.Connect(0, Threads);
		UMaterialExpressionSubtract* Edge = AddNode<UMaterialExpressionSubtract>(Material);
		Edge->A.Connect(0, Soaked);
		Edge->ConstB = 0.45f;
		UMaterialExpressionMultiply* Harder = AddNode<UMaterialExpressionMultiply>(Material);
		Harder->A.Connect(0, Edge);
		Harder->ConstB = 3.5f;
		UMaterialExpressionSaturate* Bloody = AddNode<UMaterialExpressionSaturate>(Material);
		Bloody->Input.Connect(0, Harder);

		// The cloth still shows a little through the blood
		UMaterialExpressionConstant3Vector* Red = AddNode<UMaterialExpressionConstant3Vector>(Material);
		Red->Constant = FLinearColor(0.34f, 0.007f, 0.005f);
		UMaterialExpressionConstant3Vector* Tint = AddNode<UMaterialExpressionConstant3Vector>(Material);
		Tint->Constant = FLinearColor(0.35f, 0.02f, 0.015f);
		UMaterialExpressionMultiply* Through = AddNode<UMaterialExpressionMultiply>(Material);
		Through->A.Connect(0, Picture);
		Through->B.Connect(0, Tint);
		UMaterialExpressionAdd* Wet = AddNode<UMaterialExpressionAdd>(Material);
		Wet->A.Connect(0, Red);
		Wet->B.Connect(0, Through);
		UMaterialExpressionLinearInterpolate* Surface = AddNode<UMaterialExpressionLinearInterpolate>(Material);
		Surface->A.Connect(0, Picture);
		Surface->B.Connect(0, Wet);
		Surface->Alpha.Connect(0, Bloody);

		// Out of a spray can, right into the face: the less blue in the vertex, the more of it
		UMaterialExpressionVectorParameter* Paint = AddNode<UMaterialExpressionVectorParameter>(Material);
		Paint->ParameterName = TEXT("Paint");
		Paint->DefaultValue = FLinearColor(0.42f, 0.012f, 0.01f);
		UMaterialExpressionLinearInterpolate* Painted = AddNode<UMaterialExpressionLinearInterpolate>(Material);
		Painted->A.Connect(0, Paint);
		Painted->B.Connect(0, Surface);
		Painted->Alpha.Connect(3, State);

		UMaterialExpressionLinearInterpolate* Light = AddNode<UMaterialExpressionLinearInterpolate>(Material);
		Light->ConstA = 0.1f;
		Light->ConstB = 1.f;
		Light->Alpha.Connect(2, State);
		UMaterialExpressionMultiply* Shaded = AddNode<UMaterialExpressionMultiply>(Material);
		Shaded->A.Connect(0, Painted);
		Shaded->B.Connect(0, Light);

		// Wet clothes: the less alpha in the vertex, the darker, and they shine
		UMaterialExpressionLinearInterpolate* Dryness = AddNode<UMaterialExpressionLinearInterpolate>(Material);
		Dryness->ConstA = 0.42f;
		Dryness->ConstB = 1.f;
		Dryness->Alpha.Connect(4, State);
		UMaterialExpressionMultiply* Soggy = AddNode<UMaterialExpressionMultiply>(Material);
		Soggy->A.Connect(0, Shaded);
		Soggy->B.Connect(0, Dryness);

		UMaterialExpressionLinearInterpolate* Cloth = AddNode<UMaterialExpressionLinearInterpolate>(Material);
		Cloth->ConstA = 0.3f;
		Cloth->ConstB = 0.78f;
		Cloth->Alpha.Connect(4, State);
		UMaterialExpressionLinearInterpolate* Roughness = AddNode<UMaterialExpressionLinearInterpolate>(Material);
		Roughness->A.Connect(0, Cloth);
		Roughness->ConstB = 0.42f;
		Roughness->Alpha.Connect(0, Bloody);
		// Wet blood would mirror the blue sky and hide its own red
		UMaterialExpressionLinearInterpolate* Specular = AddNode<UMaterialExpressionLinearInterpolate>(Material);
		Specular->ConstA = 0.3f;
		Specular->ConstB = 0.1f;
		Specular->Alpha.Connect(0, Bloody);

		UMaterialEditorOnlyData* Inputs = Material->GetEditorOnlyData();
		Inputs->BaseColor.Connect(0, Soggy);
		Inputs->Roughness.Connect(0, Roughness);
		Inputs->Specular.Connect(0, Specular);
		FinishMaterial(Material);
		Parent.Reset(Material);
	}
#endif
	UTexture2D* Texture = LoadTexture(FileName);
	if (!Parent.IsValid() || !Texture)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* Look = UMaterialInstanceDynamic::Create(Parent.Get(), Owner);
	Look->SetTextureParameterValue(TEXT("Picture"), Texture);
	return Look;
}

UMaterialInterface* AutoMaterials::PersonMix(UObject* Owner, const TCHAR* PartsFile, const TArray<const TCHAR*>& Files)
{
	static FMixedPicture Mix;
	Mix.Update(PartsFile, Files);
	UMaterialInstanceDynamic* Look = Files.Num() > 0 ? Cast<UMaterialInstanceDynamic>(Person(Owner, Files[0])) : nullptr;
	if (Look && Mix.Texture.IsValid())
	{
		Look->SetTextureParameterValue(TEXT("Picture"), Mix.Texture.Get());
	}
	return Look;
}

UMaterialInterface* AutoMaterials::Blood()
{
	static TStrongObjectPtr<UMaterialInterface> Parent;
#if WITH_EDITOR
	if (!Parent.IsValid())
	{
		UTexture2D* Texture = LoadTexture(TEXT("T_Blood.jpg"));
		if (!Texture)
		{
			return nullptr;
		}
		UMaterial* Material = BeginMaterial(TEXT("M_AutoBlood"));
		Material->BlendMode = BLEND_Masked;
		Material->OpacityMaskClipValue = 0.5f;
		Material->TwoSided = true;
		UMaterialExpressionTextureSampleParameter2D* Picture = AddNode<UMaterialExpressionTextureSampleParameter2D>(Material);
		Picture->ParameterName = TEXT("Picture");
		Picture->Texture = Texture;
		Picture->SamplerType = SAMPLERTYPE_Color;
		UMaterialExpressionVertexColor* State = AddNode<UMaterialExpressionVertexColor>(Material);

		// The spot grows by letting darker and darker parts of the picture through
		UMaterialExpressionAdd* Covered = AddNode<UMaterialExpressionAdd>(Material);
		Covered->A.Connect(1, Picture);
		Covered->B.Connect(1, State);
		UMaterialExpressionSubtract* Mask = AddNode<UMaterialExpressionSubtract>(Material);
		Mask->A.Connect(0, Covered);
		Mask->ConstB = 0.52f;

		UMaterialExpressionConstant3Vector* Thin = AddNode<UMaterialExpressionConstant3Vector>(Material);
		Thin->Constant = FLinearColor(0.46f, 0.009f, 0.006f);
		UMaterialExpressionConstant3Vector* Thick = AddNode<UMaterialExpressionConstant3Vector>(Material);
		Thick->Constant = FLinearColor(0.23f, 0.004f, 0.003f);
		UMaterialExpressionLinearInterpolate* Red = AddNode<UMaterialExpressionLinearInterpolate>(Material);
		Red->A.Connect(0, Thin);
		Red->B.Connect(0, Thick);
		Red->Alpha.Connect(2, Picture);
		UMaterialExpressionConstant3Vector* Dry = AddNode<UMaterialExpressionConstant3Vector>(Material);
		Dry->Constant = FLinearColor(0.085f, 0.009f, 0.005f);
		UMaterialExpressionLinearInterpolate* Age = AddNode<UMaterialExpressionLinearInterpolate>(Material);
		Age->A.Connect(0, Dry);
		Age->B.Connect(0, Red);
		Age->Alpha.Connect(2, State);
		UMaterialExpressionConstant3Vector* Flesh = AddNode<UMaterialExpressionConstant3Vector>(Material);
		Flesh->Constant = FLinearColor(0.34f, 0.055f, 0.04f);
		UMaterialExpressionLinearInterpolate* Surface = AddNode<UMaterialExpressionLinearInterpolate>(Material);
		Surface->A.Connect(0, Age);
		Surface->B.Connect(0, Flesh);
		Surface->Alpha.Connect(3, State);

		UMaterialExpressionLinearInterpolate* Roughness = AddNode<UMaterialExpressionLinearInterpolate>(Material);
		Roughness->ConstA = 0.85f;
		Roughness->ConstB = 0.38f;
		Roughness->Alpha.Connect(2, State);
		// Seen from standing height a pool mirrors the sky and looks blue. A little shine is enough
		UMaterialExpressionConstant* Specular = AddNode<UMaterialExpressionConstant>(Material);
		Specular->R = 0.07f;

		UMaterialEditorOnlyData* Inputs = Material->GetEditorOnlyData();
		Inputs->BaseColor.Connect(0, Surface);
		Inputs->OpacityMask.Connect(0, Mask);
		Inputs->Roughness.Connect(0, Roughness);
		Inputs->Specular.Connect(0, Specular);
		FinishMaterial(Material);
		Parent.Reset(Material);
	}
#endif
	return Parent.Get();
}
