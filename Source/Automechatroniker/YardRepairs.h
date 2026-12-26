// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

class AHasanCar;
class AJobBoard;

/** In the yard of the garage Hasan can repair any car that he has a key for, or something like a key. He pays only for the parts. */
namespace YardRepairs
{
	/** Once, when the yard is there */
	void Open(AJobBoard* Board);

	/** In francs. 0: nothing to do */
	int32 GetPrice(const AHasanCar& Car);
}
