// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Mission.h"
#include "Rampage.generated.h"

class AMate;

/** Whom Kevin does not like today, and with what */
enum class ERampage : uint8
{
	/** Muscles from the fitness studio, a shotgun */
	Muscles,
	/** Estate agents, an SMG. Some of them have pistols */
	Agents,
	/** Kevin's old football club, a pipe wrench */
	Club,
	Num
};

/** Kevin stands there and has an idea. The ideas themselves are missions: see FRampage */
UCLASS()
class AUTOMECHATRONIKER_API ARampageSpot : public AActor
{
	GENERATED_BODY()

public:
	ARampageSpot();

	virtual void Tick(float DeltaSeconds) override;

	/** Ground: where Kevin stands. Yaw: where he looks; 3 m in front of him should be free, and streets with people all around */
	static ARampageSpot* Put(UWorld* World, ERampage NewKind, const FVector& Ground, float Yaw);
	/** The one that is nearest to Hasan, or null */
	static ARampageSpot* Find(const UWorld* World, ERampage OfKind);

	/** He is there, whatever it takes */
	AMate* NeedKevin();

private:
	ERampage Kind = ERampage::Muscles;
	TWeakObjectPtr<AMate> Kevin;
	float LookPause = 0.f;
};

namespace Rampages
{
	void AddAll(TArray<TSharedRef<FMission>>& Missions);
}
