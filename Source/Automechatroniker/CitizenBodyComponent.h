// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "BodyWounds.h"
#include "HasanBodyComponent.h"
#include "PersonActing.h"
#include "PersonRagdoll.h"
#include "ProceduralMeshComponent.h"
#include "CitizenBodyComponent.generated.h"

struct FPersonModel;

/** Parts that can come off. Bits, so that several can be gone. */
namespace PersonParts
{
	enum EPart : int32
	{
		Head = 1 << 0,
		ForearmL = 1 << 1,
		ForearmR = 1 << 2,
		ShinL = 1 << 3,
		ShinR = 1 << 4,
		ArmL = 1 << 5,
		ArmR = 1 << 6
	};
}

/** Triangles that have been cut out of a body, as they are in this moment. All in the world, seen from Middle. */
struct FBodyPiece
{
	FVector Middle = FVector::ZeroVector;
	TArray<FVector> Positions;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FColor> Colors;
	TArray<int32> Triangles;
	/** What somebody has sprayed on it */
	FLinearColor Paint;
};

/**
 * The body of somebody on the street: walks like Hasan, but with its own shape and clothes, acts, falls and gets hurt.
 * Simpler inside than Hasan's, so that many of them fit on one street.
 */
UCLASS()
class AUTOMECHATRONIKER_API UCitizenBodyComponent : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	explicit UCitizenBodyComponent(const FObjectInitializer& ObjectInitializer);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Which body and which clothes. Size: 1 = as drawn. */
	void SetPerson(int32 Kind, int32 Look, float NewSize);
	const FPersonModel& GetPerson() const { return *Person; }
	int32 GetLook() const { return LookIndex; }

	FPersonActing Acting;

	/** Looks at a place, as far as the neck turns. */
	void LookAt(const FVector& Place, float Strength = 1.f);
	void StopLooking() { WantedLook = 0.f; }
	/** Old people take short steps and bend forward, tired and wounded ones limp. 0..1 */
	void SetStiffness(float NewStiffness) { Stiffness = NewStiffness; }
	void SetLimp(float NewLimp) { Limp = NewLimp; }
	/** Points a gun in the right hand. Raised: 0..1 */
	void AimGun(float Raised, const FVector& Target);
	/** Where the gun in the right hand is, in the world */
	FTransform GetRightHand() const;
	/** A long gun slung on the back, muzzle up, in the world. Middle: of the gun, in its own space. HalfThick: from there to its side */
	FTransform GetSlungGun(const FVector& Middle, double HalfThick) const;

	// ---- Falling ----
	/** Lets go of everything. Velocity in cm/s. */
	void Collapse(const FVector& Velocity);
	bool IsLimp() const { return bLimpBody; }
	FPersonRagdoll& GetRagdoll() { return Ragdoll; }
	/** Out of the fall into the current act, starting from the way the body lies now. The owner must already stand in the right place. */
	void Recover();

	// ---- Getting hurt ----
	/** The bone at this place on the skin. All in the world. */
	EHasanBone FindBone(const FVector& Place) const;
	/** A bleeding hole or cut. Size in cm; it soaks the clothes and runs down. */
	void AddWound(const FVector& Place, float WoundSize);
	/** Splashed by somebody else's or their own blood. */
	void AddStain(const FVector& Place, float StainSize);
	/** 0..1 */
	void Burn(float Amount);
	/** Somebody sprays paint into the face */
	void PaintFace(const FLinearColor& Color);
	/** Takes a part off and hands it over, if it is still there. */
	bool CutOff(PersonParts::EPart Part, FBodyPiece& OutPiece);
	bool HasLost(int32 Parts) const { return (LostParts & Parts) != 0; }
	/** Where the stump of a lost part is, and which way it points. In the world. */
	void GetStump(PersonParts::EPart Part, FVector& OutPlace, FVector& OutWay) const;

	/** In the world */
	FVector GetBonePlace(EHasanBone Bone) const;
	FVector GetHeadPlace() const;
	FVector GetFootPlace(bool bLeft) const;
	/** Counts the steps: goes up by one whenever a foot lands. Even numbers: the left one. */
	int32 GetStepCount() const { return StepCount; }

private:
	void BuildMesh();
	void MakeBones(const FHasanPose& Pose, FQuat* OutRotation, FVector* OutPosition) const;
	void PointArm(FQuat* InOutRotation, FVector* InOutPosition) const;
	void BendSkin(const FQuat* InRotation, const FVector* InPosition);
	void PaintBlood();
	int32 FindVertex(const FVector& Place) const;
	static int32 GetPartBones(int32 Parts);

	const FPersonModel* Person = nullptr;
	int32 LookIndex = 0;
	/** Where the back is, behind the chest (cm, as drawn) */
	double BackX = -14.0;
	float Size = 1.f;
	bool bBuilt = false;

	/** As drawn; the vertices are kept as plain numbers, because there are many of them every picture */
	TArray<FVector> RestPositions;
	TArray<FVector> RestNormals;
	TArray<FVector> BentPositions;
	TArray<FVector> BentNormals;
	TArray<FColor> BloodColors;
	FBodyWounds Wounds;
	float Soot = 0.f;
	float FacePaint = 0.f;
	FLinearColor FaceColor = FLinearColor(0.42f, 0.012f, 0.01f);
	bool bPaintNeeded = false;
	float PaintPause = 0.f;
	int32 LostParts = 0;

	/** The bones of the last picture, in the space of this component */
	FQuat BoneRotation[FHasanPose::NumBones];
	FVector BonePosition[FHasanPose::NumBones];
	/** Coming out of a fall: the bones as they lay */
	FQuat FromRotation[FHasanPose::NumBones];
	FVector FromPosition[FHasanPose::NumBones];
	float RecoverTime = 10.f;

	FPersonRagdoll Ragdoll;
	bool bLimpBody = false;
	bool bSkinned = false;

	float Time = 0.f;
	float StepPhase = 0.f;
	int32 StepCount = 0;
	float MoveAlpha = 0.f;
	float RunAlpha = 0.f;
	float Stiffness = 0.f;
	float Limp = 0.f;
	float LookNow = 0.f;
	float WantedLook = 0.f;
	FVector LookPlace = FVector::ZeroVector;
	float GunRaised = 0.f;
	FVector GunTarget = FVector::ZeroVector;
	int32 FrameCount = 0;
	float SavedTime = 0.f;
};
