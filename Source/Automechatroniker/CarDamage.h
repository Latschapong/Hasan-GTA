// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "AutoModel.h"
#include "Components/ActorComponent.h"
#include "CarDamage.generated.h"

class UMaterialInterface;
class UProceduralMeshComponent;
struct FAutoModel;

/** What a bullet meets on a car. */
enum class ECarSurface : uint8
{
	Metal,
	Glass,
	Lamp,
	/** Tyres, plastic, seats */
	Soft
};

/** The parts of the car's body that can be damaged. */
enum class ECarPart : uint8
{
	Body,
	DoorLeft,
	DoorRight,
	Bonnet,
	BumperFront,
	BumperRear,
	/** The rear window and the spoiler */
	Hatch,
	Num
};

/** One colour section of the car's model with its dents. */
struct FDentedSection
{
	TArray<FVector> RestPositions;
	TArray<FVector> RestNormals;
	/** How far each point has been pushed so far, without the folds */
	TArray<FVector> Crush;
	/** 0 = fresh paint, 1 = bare metal */
	TArray<float> Wear;
	/** Points of a lamp or number plate move together: which one, or -1 */
	TArray<int8> Zones;
	TArray<FVector2D> UVs;

	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<FColor> Colors;
	/** Metal folds, plastic and glass do not */
	bool bFolds = false;
	bool bWindow = false;
};

struct FDentedPart
{
	UProceduralMeshComponent* Mesh = nullptr;
	const FAutoModel* Model = nullptr;
	/** Where the part sits in the car */
	FVector Offset = FVector::ZeroVector;
	TArray<FDentedSection> Sections;
	/** A section that is not as in the model any more: see SetBumperSection */
	int32 NewSection = -1;
	TArray<FVector> NewPositions;
	TArray<FVector> NewNormals;
};

/** A stiff thing on the body: it is pushed and tilted, but keeps its shape. */
struct FStiffZone
{
	/** At its middle, a bit to the right of it and a bit above */
	FVector Crush[3] = {};
	FVector Move = FVector::ZeroVector;
	FQuat Turn = FQuat::Identity;
};

struct FCarWindow
{
	ECarPart Part = ECarPart::Body;
	int32 Section = -1;
	FVector Middle = FVector::ZeroVector;
	/** 0 = fine, above CrackedAt = cracked, 1 = gone */
	float Hurt = 0.f;
	bool bCracked = false;
	bool bGone = false;
};

/** One hit, in the car's own space. */
struct FCrashPush
{
	FVector Point = FVector::ZeroVector;
	FVector Inwards = FVector::ZeroVector;
	FVector Across = FVector::ZeroVector;
	double HalfWidth = 0.0;
	double Depth = 0.0;
};

/** A part that swings on what is left of its bolts. */
struct FSwingingPart
{
	/** How far it wants to hang (degrees), how far it hangs, and how fast it moves */
	float Target = 0.f;
	float Angle = 0.f;
	float Speed = 0.f;
	/** The side that still holds: -1 = left, 1 = right */
	float HoldSide = 1.f;
	bool bGone = false;
};

/**
 * Crash damage. The metal is pushed in where the car was hit and folds; the bonnet bends open; bumpers hang down
 * and fall off; lamps and windows break; the paint is scratched to the metal; in the end the engine smokes.
 * The car always stays drivable.
 */
UCLASS()
class AUTOMECHATRONIKER_API UCarDamageComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** After the models are built. One mesh per ECarPart. Later again: then all damage is forgotten */
	void Setup(const TArray<UProceduralMeshComponent*>& Meshes);
	/** This section of a bumper looks different from the model from now on, for example another number plate. End: 0 = front, 1 = back */
	void SetBumperSection(int32 End, int32 SectionIndex, const TArray<FVector>& Positions, const TArray<FVector>& Normals, const TArray<int32>& Triangles);

	/**
	 * All in the car's own space. Point: middle of the hit area on the body. Inwards: the way the metal is pushed.
	 * HalfWidth: how wide the thing is that it hit. Speed: how much speed the car lost in that direction (cm/s).
	 * Returns how deep the dent is (cm), 0 = nothing happened.
	 */
	float Crash(const FVector& Point, const FVector& Inwards, float HalfWidth, float Speed);

	/**
	 * A bullet. Point: in the car's own space. Power: 1 breaks a window.
	 * Windows crack and fall out, lamps go dark, the engine does not like it either.
	 */
	ECarSurface Shoot(const UProceduralMeshComponent* Mesh, int32 SectionIndex, const FVector& Point, float Power);

	/** Something heavy goes through the window that is nearest to this place (car space). */
	void SmashWindow(const FVector& Point);
	/** The pane beside a front seat. Door: 0 = left, 1 = right */
	bool IsDoorWindowOpen(int32 Door) const { return Windows[FirstDoorWindow + Door].bGone; }
	/** From now on it is down for good */
	void RollWindowDown(int32 Door);
	void SmashDoorWindow(int32 Door);

	/** Blown up: no windows, no lamps, no bonnet and bumpers, and the engine smokes. */
	void Wreck();

	/** Sliding along something: costs paint, not shape. Same space as Crash. */
	void Scrape(const FVector& Point, const FVector& Inwards, float HalfWidth);

	/** Loose parts swing. Velocity: of the car, in the world (cm/s). */
	void Swing(float DeltaSeconds, const FVector& Velocity);

	/** Somebody has opened it and put the rod below it, or closes it again */
	void PropBonnet(bool bOpen) { bPropped = bOpen; bPropMoves = true; }
	bool IsBonnetOpen() const { return bPropped && !Bonnet.bGone; }

	/** 0 = like new, 1 = scrap metal. */
	float GetAmount() const { return Amount; }

	/** 0 = no smoke, 1 = black smoke. */
	float GetEngineSmoke() const { return FMath::Clamp((EngineHurt - 0.4f) / 0.6f, 0.f, 1.f); }

private:
	void ReadModels();
	/** Pushes one point and returns how hard it was touched (0..1). */
	static double AddCrush(FVector& Crush, const FVector& Rest, const FCrashPush& Push);
	/** How far the front edge of the bonnet has been pushed back at this Y (cm). */
	double GetFrontPush(double Y) const;
	FVector Buckle(const FVector& Rest, const FVector& Crush) const;
	FVector Fold(const FVector& Rest, const FVector& Crush, double& OutShade) const;
	FVector BendBonnet(const FVector& Rest, const FVector& Crush, double& OutShade, double& OutWear) const;
	void Reshape(int32 PartIndex, FDentedSection& Section);
	void Relight(FDentedPart& Part, int32 SectionIndex);
	/** The tank is under the back seats. Place: in the car's own space */
	void HitTank(const FVector& Place);
	void LoosenParts(const FCrashPush& Push);
	void BreakLamps();
	void BreakLamp(int32 Lamp);
	static constexpr int32 FirstDoorWindow = 4;
	void HurtWindows(const FVector& Point, const FVector& Inwards, float Speed);
	void CrackWindow(const FCarWindow& Window, const FVector& Point);
	void BreakWindow(FCarWindow& Window);
	UProceduralMeshComponent* GetMesh(ECarPart Part) const { return Parts[static_cast<int32>(Part)].Mesh; }

	/** Ready from the start, so that Unreal has finished its shaders before the first window cracks. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> Cracks;

	TArray<FDentedPart> Parts;
	TArray<FStiffZone> Zones;
	TArray<FVector> BonnetEdge;
	TArray<FCarWindow> Windows;
	FSwingingPart Bonnet;
	bool bPropped = false;
	bool bPropMoves = false;
	FSwingingPart Bumpers[2];
	bool bLampBroken[AutoModels::NumLamps] = {};
	bool bBurnt = false;
	bool bTankLeaks = false;
	/** All dents of the front and of the back added up (cm) */
	float EndHurt[2] = {};
	float Amount = 0.f;
	float EngineHurt = 0.f;
	float NextScrapeSpark = 0.f;
	/** Every car folds a little differently */
	FVector Seed = FVector::ZeroVector;
};
