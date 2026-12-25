// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "GunParts.generated.h"

/** What can be fixed to a gun: see UHasanWeaponsComponent::HasPart */
enum class EGunPart : uint8
{
	Silencer,
	Torch,
	/** A red dot, on the rifle a scope */
	Sight,
	Magazine
};

/** The parts on one gun, as a mesh that hangs on the mesh of the gun. */
UCLASS()
class AUTOMECHATRONIKER_API UGunPartsComponent : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	static constexpr int32 NumParts = 4;
	static int32 GetBit(EGunPart Part) { return 1 << static_cast<int32>(Part); }

	/** Pistol, machine gun, shotgun and rifle. Slot: see UHasanWeaponsComponent */
	static bool FitsOn(int32 Slot) { return Slot >= 1 && Slot <= 4; }
	static const TCHAR* GetName(int32 Slot, EGunPart Part);
	/** How many bullets are in the big magazine */
	static int32 GetBigMagazine(int32 Slot);
	/** Where it is fixed, in the gun's own space */
	static FVector FindPlace(int32 Slot, EGunPart Part);
	/** How much longer the silencer makes the barrel (cm) */
	static constexpr double SilencerLength = 16.0;

	/** Shows these parts on this gun from now on, and takes all others off. Mask: see GetBit */
	static void Show(UProceduralMeshComponent* Gun, int32 Slot, int32 Mask);

private:
	int32 ShownSlot = 0;
	int32 ShownMask = 0;
};
