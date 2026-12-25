// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

struct FAutoModel;

/** One kind of body on the street, made by Tools/Blender/people.py. They have the same bones as Hasan. */
struct FPersonModel
{
	const TCHAR* Name;
	const FAutoModel* Model;
	/** The 13 joints in the order of EHasanBone, then the left and the right wrist (cm) */
	const FVector3f* Joints;
	/** Textures: other clothes, other hair */
	const TCHAR* const* Looks;
	int32 NumLooks;
	bool bFemale;
	bool bOld;
	/** 0 = thin, 1 = as heavy as they come */
	float Weight;
};

namespace PersonModels
{
	inline constexpr int32 LeftWrist = 13;
	inline constexpr int32 RightWrist = 14;

	enum EKind : int32
	{
		Office, Worker, Senior, Gym, Casual, Manager, Grandma, Heavy,
		/** How many kinds just walk around. After them come those who are on duty. */
		Num,
		Police = Num, Policewoman, Special, Soldier,
		/** Only in the missions, and only once each */
		Kevin, Buenzli, Edi, Hufschmid,
		/** Only on the wild ways up in the mountains: see FWalkway::bWild */
		Hunter,
		NumAll
	};

	const FPersonModel& Get(int32 Kind);
}
