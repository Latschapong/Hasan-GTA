// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

/** Wounds and stains on a body, measured on the body as it was drawn. The blood soaks the clothes and runs down. The same for Hasan and everybody else. */
class FBodyWounds
{
public:
	/** Size in cm. A stain is somebody else's blood: it does not run. */
	void Add(const FVector& Place, float Size, bool bStain);
	/** Washed, or fresh clothes. */
	void Clear();
	/** Returns true if the blood has moved and the body should be painted again. */
	bool Update(float DeltaTime);
	/** 0..1 at a vertex */
	float GetBlood(const FVector& Place, int32 Vertex) const;
	/** The same for every vertex and every body: ragged edges */
	static float GetRoughness(int32 Vertex) { return 0.72f + 0.56f * static_cast<float>((Vertex * 37 % 101) / 101.0); }
	bool IsEmpty() const { return Wounds.Num() == 0; }

private:
	struct FWound
	{
		FVector Place;
		float Size;
		/** How far the blood has run down (cm) */
		float Run;
		float MostRun;
		bool bStain;
	};
	static constexpr int32 MostWounds = 24;
	TArray<FWound> Wounds;
};
