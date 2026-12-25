// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

struct FAutoModel;

/** Everything on Hasan that can be changed */
enum class EWear : uint8
{
	Top,
	Trousers,
	Shoes,
	Hat,
	Glasses,
	/** Haircut */
	Cut,
	/** Colour of the hair */
	Dye,
	Beard,
	Num
};

/** One number for each of them. 0 = as he has always been */
struct FHasanLook
{
	uint8 Parts[static_cast<int32>(EWear::Num)] = {};

	int32 Get(EWear Kind) const { return Parts[static_cast<int32>(Kind)]; }
	void Set(EWear Kind, int32 Index) { Parts[static_cast<int32>(Kind)] = static_cast<uint8>(Index); }
};

/** One thing on a hanger, or in the book of the barber */
struct FWearItem
{
	const TCHAR* Name;
	int32 Francs;
	const TCHAR* Text;
	/** What Mama says when she sees it, or null */
	const TCHAR* Mama;
};

namespace HasanStyle
{
	TArrayView<const FWearItem> GetItems(EWear Kind);
	const TCHAR* GetName(EWear Kind);
	/** Null: nothing on his head, or his own glasses */
	const FAutoModel* GetHat(int32 Index);
	const FAutoModel* GetGlasses(int32 Index);
}
