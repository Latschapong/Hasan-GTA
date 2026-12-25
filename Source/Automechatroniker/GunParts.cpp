// Grand Theft Automechatroniker

#include "GunParts.h"
#include "AutoModel.h"

#include "ModelData/PartPistolMagazine.inl"
#include "ModelData/PartRifleDrum.inl"
#include "ModelData/PartScope.inl"
#include "ModelData/PartShotgunTube.inl"
#include "ModelData/PartSight.inl"
#include "ModelData/PartSilencer.inl"
#include "ModelData/PartSmgMagazine.inl"
#include "ModelData/PartTorch.inl"

namespace
{
	struct FGunMounts
	{
		FVector Silencer;
		FVector Torch;
		FVector Sight;
		int32 BigMagazine;
		const TCHAR* MagazineName;
	};

	/** The guns 1 to 4: the same numbers as in Tools/Blender/weapons.py */
	const FGunMounts GunMounts[] = {
		{ FVector(15.2, 0.0, 6.1), FVector(10.6, 0.0, 2.6), FVector(-1.2, 0.0, 7.45), 25, TEXT("Long magazine (25)") },
		{ FVector(31.3, 0.0, 6.4), FVector(26.5, 0.0, 5.0), FVector(9.0, 0.0, 9.3), 55, TEXT("Long magazine (55)") },
		{ FVector(61.8, 0.0, 6.9), FVector(42.5, 0.0, 2.75), FVector(10.0, 0.0, 8.25), 11, TEXT("Longer tube (11)") },
		{ FVector(52.6, 0.0, 6.6), FVector(40.0, 0.0, 5.7), FVector(17.5, 0.0, 9.9), 75, TEXT("Drum (75)") } };

	const FGunMounts& MountsOf(int32 Slot)
	{
		return GunMounts[FMath::Clamp(Slot, 1, 4) - 1];
	}

	const FAutoModel& GunPartModel(int32 Slot, EGunPart Part)
	{
		switch (Part)
		{
		case EGunPart::Silencer: return AutoData_PartSilencer::Model;
		case EGunPart::Torch: return AutoData_PartTorch::Model;
		case EGunPart::Sight: return Slot == 4 ? AutoData_PartScope::Model : AutoData_PartSight::Model;
		default: return Slot == 1 ? AutoData_PartPistolMagazine::Model : Slot == 2 ? AutoData_PartSmgMagazine::Model : Slot == 3 ? AutoData_PartShotgunTube::Model : AutoData_PartRifleDrum::Model;
		}
	}
}

const TCHAR* UGunPartsComponent::GetName(int32 Slot, EGunPart Part)
{
	switch (Part)
	{
	case EGunPart::Silencer: return TEXT("Silencer");
	case EGunPart::Torch: return TEXT("Torch");
	case EGunPart::Sight: return Slot == 4 ? TEXT("Scope") : TEXT("Red dot sight");
	default: return MountsOf(Slot).MagazineName;
	}
}

int32 UGunPartsComponent::GetBigMagazine(int32 Slot)
{
	return MountsOf(Slot).BigMagazine;
}

FVector UGunPartsComponent::FindPlace(int32 Slot, EGunPart Part)
{
	const FGunMounts& Mounts = MountsOf(Slot);
	return Part == EGunPart::Silencer ? Mounts.Silencer : Part == EGunPart::Torch ? Mounts.Torch : Part == EGunPart::Sight ? Mounts.Sight : FVector::ZeroVector;
}

void UGunPartsComponent::Show(UProceduralMeshComponent* Gun, int32 Slot, int32 Mask)
{
	if (!Gun || !Gun->GetOwner())
	{
		return;
	}
	const int32 Wanted = FitsOn(Slot) ? Mask : 0;
	UGunPartsComponent* Parts = nullptr;
	for (USceneComponent* Child : Gun->GetAttachChildren())
	{
		UGunPartsComponent* Found = Cast<UGunPartsComponent>(Child);
		Parts = Found ? Found : Parts;
	}
	if (!Parts)
	{
		if (Wanted == 0)
		{
			return;
		}
		Parts = NewObject<UGunPartsComponent>(Gun->GetOwner());
		Parts->SetupAttachment(Gun);
		Parts->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Parts->SetGenerateOverlapEvents(false);
		Parts->SetCanEverAffectNavigation(false);
		Parts->RegisterComponent();
		Parts->SetVisibility(Gun->IsVisible());
	}
	if (Parts->ShownSlot == Slot && Parts->ShownMask == Wanted)
	{
		return;
	}
	Parts->ShownSlot = Slot;
	Parts->ShownMask = Wanted;
	Parts->ClearAllMeshSections();

	int32 Next = 0;
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<int32> Triangles;
	for (int32 Index = 0; Index < NumParts; ++Index)
	{
		const EGunPart Part = static_cast<EGunPart>(Index);
		if ((Wanted & GetBit(Part)) == 0)
		{
			continue;
		}
		const FAutoModel& Model = GunPartModel(Slot, Part);
		const FVector Mount = FindPlace(Slot, Part);
		for (int32 Section = 0; Section < Model.NumSections; ++Section, ++Next)
		{
			AutoModels::ReadSection(Model, Section, Positions, Normals);
			for (FVector& Position : Positions)
			{
				Position += Mount;
			}
			Triangles.Reset();
			Triangles.Append(Model.Indices + Model.Sections[Section].FirstIndex, Model.Sections[Section].NumIndices);
			Parts->CreateMeshSection(Next, Positions, Triangles, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
			AutoModels::Paint(Parts, Next, AutoModels::ToLinear(Model.Sections[Section].Color));
		}
	}
}
