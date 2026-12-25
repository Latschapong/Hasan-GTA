// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Loot.generated.h"

class AHasanCharacter;
class UProceduralMeshComponent;

/** What stands around in other people's houses and is worth something */
enum class ELoot : uint8
{
	// ---- These need both hands ----
	Tv,
	Coffee,
	Painting,
	// ---- These go into the bag ----
	Jewels,
	Laptop,
	Tin,
	Num
};

struct FLootInfo
{
	/** As in "take the television" */
	const TCHAR* Name;
	/** CHF, from a whole one */
	int32 Lowest;
	int32 Highest;
	/** Does not fit into a bag */
	bool bHeavy;
	/** From its middle down to where it stands (cm) */
	double Low;
};

/** One such thing, where somebody has left it. Hasan takes it with E / D-pad right. */
UCLASS()
class AUTOMECHATRONIKER_API ALoot : public AActor
{
	GENERATED_BODY()

public:
	ALoot();

	static const FLootInfo& GetInfo(ELoot What);
	static void Build(UProceduralMeshComponent* Target, ELoot What);

	/** Middle: where the middle of the thing is. Francs: what it is worth */
	static ALoot* Put(UWorld* World, ELoot NewKind, const FVector& Middle, float Yaw, int32 NewFrancs);
	/** The same, on the ground below this place */
	static ALoot* PutDown(UWorld* World, ELoot NewKind, const FVector& Above, float Yaw, int32 NewFrancs);

	ELoot GetKind() const { return Kind; }
	int32 GetFrancs() const { return Francs; }

private:
	bool CanTake(const AHasanCharacter& Hasan) const;
	void Take(AHasanCharacter& Hasan);

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Mesh;

	ELoot Kind = ELoot::Tv;
	int32 Francs = 0;
};
