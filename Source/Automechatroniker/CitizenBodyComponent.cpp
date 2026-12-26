// Grand Theft Automechatroniker

#include "CitizenBodyComponent.h"
#include "AutoMaterials.h"
#include "AutoModel.h"
#include "AutoPlayerSettings.h"
#include "PersonModels.h"
#include "PoseMath.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

using namespace PoseMath;

namespace
{
	/** The bone each bone hangs on, like Hasan's */
	const int32 PersonParents[FHasanPose::NumBones] = { -1, 0, 1, 1, 3, 1, 5, 0, 7, 8, 0, 10, 11 };

	/** The parts of the body that can touch the ground: bone, place seen from its joint, and how thick it is there (cm) */
	struct FBodyBall
	{
		int32 Bone;
		FVector Place;
		double Radius;
	};
	const FBodyBall BodyBalls[] = {
		{ 9, FVector(-9.0, 0.0, -9.0), 0.0 }, { 9, FVector(11.0, 0.0, -9.0), 0.0 }, { 12, FVector(-9.0, 0.0, -9.0), 0.0 }, { 12, FVector(11.0, 0.0, -9.0), 0.0 },
		{ 8, FVector::ZeroVector, 6.5 }, { 11, FVector::ZeroVector, 6.5 }, { 0, FVector(0.0, 0.0, -6.0), 12.0 }, { 1, FVector(0.0, 0.0, 20.0), 12.0 },
		{ 1, FVector(0.0, 0.0, 36.0), 9.0 }, { 2, FVector(1.0, 0.0, 14.0), 10.0 }, { 4, FVector::ZeroVector, 5.0 }, { 6, FVector::ZeroVector, 5.0 },
		{ 4, FVector(3.0, 0.0, -34.0), 3.0 }, { 6, FVector(3.0, 0.0, -34.0), 3.0 }
	};

	constexpr float RecoverLength = 0.7f;
	/** Beyond these distances (cm) only every second, third, sixth picture moves the skin */
	constexpr double NearSkin = 2200.0;
	constexpr double FarSkin = 5000.0;
}

UCitizenBodyComponent::UCitizenBodyComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Person = &PersonModels::Get(0);
	for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
	{
		BoneRotation[Bone] = FQuat::Identity;
		BonePosition[Bone] = FVector(Person->Joints[Bone]);
	}
	Time = FMath::FRandRange(0.f, 60.f);
	FrameCount = FMath::RandRange(0, 5);
}

void UCitizenBodyComponent::SetPerson(int32 Kind, int32 Look, float NewSize)
{
	Person = &PersonModels::Get(Kind);
	LookIndex = FMath::Clamp(Look, 0, Person->NumLooks - 1);
	Size = NewSize;
	BuildMesh();
}

void UCitizenBodyComponent::BuildMesh()
{
	const FAutoModel& Model = *Person->Model;
	AutoModels::ReadSection(Model, 0, RestPositions, RestNormals);
	BloodColors.Init(FColor::White, RestPositions.Num());
	const double ChestZ = Person->Joints[static_cast<int32>(EHasanBone::Chest)].Z;
	BackX = 0.0;
	for (const FVector& Point : RestPositions)
	{
		if (FMath::Abs(Point.Y) < 9.0 && Point.Z > ChestZ - 8.0 && Point.Z < ChestZ + 20.0)
		{
			BackX = FMath::Min(BackX, Point.X);
		}
	}
	AutoModels::Build(this, Model);
	if (UMaterialInterface* Material = AutoMaterials::Person(this, Person->Looks[LookIndex]))
	{
		SetMaterial(0, Material);
	}
	bBuilt = true;
	for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
	{
		BonePosition[Bone] = FVector(Person->Joints[Bone]) * Size;
	}
}

void UCitizenBodyComponent::LookAt(const FVector& Place, float Strength)
{
	LookPlace = Place;
	WantedLook = Strength;
}

void UCitizenBodyComponent::AimGun(float Raised, const FVector& Target)
{
	GunRaised = Raised;
	GunTarget = Target;
}

void UCitizenBodyComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bBuilt || !IsVisible())
	{
		return;
	}
	Time += DeltaTime;
	Acting.Update(DeltaTime);

	// ---- Wounds: the blood runs down and soaks the clothes ----
	PaintPause -= DeltaTime;
	bPaintNeeded |= Wounds.Update(DeltaTime);
	const bool bPainted = bPaintNeeded && PaintPause <= 0.f;
	if (bPainted)
	{
		bPaintNeeded = false;
		PaintPause = 0.2f;
		PaintBlood();
	}

	// ---- Fallen: the ragdoll says where everything is ----
	if (bLimpBody)
	{
		if (Ragdoll.IsResting() && !bPainted && bSkinned)
		{
			return;
		}
		Ragdoll.Update(GetWorld(), DeltaTime, GetOwner());
		FQuat WorldRotation[FHasanPose::NumBones];
		FVector WorldPosition[FHasanPose::NumBones];
		Ragdoll.GetBones(WorldRotation, WorldPosition);
		const FTransform& Place = GetComponentTransform();
		for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
		{
			BoneRotation[Bone] = Place.GetRotation().Inverse() * WorldRotation[Bone];
			BonePosition[Bone] = Place.InverseTransformPosition(WorldPosition[Bone]);
		}
		BendSkin(BoneRotation, BonePosition);
		bSkinned = true;
		return;
	}

	// ---- On the feet ----
	float Speed = 0.f;
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		Speed = static_cast<float>(Character->GetVelocity().Size2D());
	}
	const EPersonAct Act = Acting.GetAct();
	const bool bCrawling = Act == EPersonAct::Crawl || Act == EPersonAct::LieOnBack;
	MoveAlpha = FMath::FInterpTo(MoveAlpha, bCrawling ? 0.f : FMath::Clamp((Speed - 12.f) / 50.f, 0.f, 1.f), DeltaTime, 8.f);
	RunAlpha = FMath::FInterpTo(RunAlpha, FMath::Clamp((Speed - 215.f) / 150.f, 0.f, 1.f), DeltaTime, 6.f);
	const float LongStep = FMath::Clamp(62.f + Speed * 0.55f, 60.f, 158.f) * (1.f - 0.28f * Stiffness);
	const float CycleLength = bCrawling ? 75.f : FMath::Lerp(LongStep, FMath::Clamp(165.f + Speed * 0.27f, 200.f, 335.f), RunAlpha);
	const float PhaseBefore = StepPhase;
	StepPhase = FMath::Fmod(StepPhase + Speed / Size * DeltaTime / CycleLength * UE_TWO_PI, UE_TWO_PI);
	if (!bCrawling && MoveAlpha > 0.4f)
	{
		// The left foot lands at 0, the right one half a cycle later
		if (StepPhase < PhaseBefore)
		{
			StepCount += StepCount % 2 == 0 ? 2 : 1;
		}
		else if (PhaseBefore < UE_PI && StepPhase >= UE_PI)
		{
			StepCount += StepCount % 2 == 0 ? 1 : 2;
		}
	}
	RecoverTime += DeltaTime;
	LookNow = FMath::FInterpTo(LookNow, WantedLook, DeltaTime, 5.f);

	// ---- Far away or out of sight: move the skin less often. Nobody sees it, and there are many of them ----
	SavedTime += DeltaTime;
	++FrameCount;
	int32 Every = 1;
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		if (Player->PlayerCameraManager)
		{
			const FVector ToMe = GetComponentLocation() - Player->PlayerCameraManager->GetCameraLocation();
			const double Far = ToMe.Size();
			const bool bBehind = Far > 400.0 && FVector::DotProduct(ToMe / Far, Player->PlayerCameraManager->GetCameraRotation().Vector()) < 0.1;
			Every = bBehind ? 6 : Far > FarSkin ? 3 : Far > NearSkin ? 2 : 1;
		}
	}
	if (bSkinned && FrameCount % Every != 0 && !bPainted)
	{
		return;
	}
	SavedTime = 0.f;
	bSkinned = true;

	FHasanPose Pose = FHasanPose::Idle(Time);
	Pose.Blend(FHasanPose::Walk(StepPhase, RunAlpha, CycleLength), MoveAlpha);
	if (Stiffness > 0.f)
	{
		Pose[EHasanBone::Chest] = Lean(13.f * Stiffness) * Pose[EHasanBone::Chest];
		Pose[EHasanBone::Head] = Lean(-10.f * Stiffness) * Pose[EHasanBone::Head];
	}
	if (Limp > 0.f)
	{
		// The body drops on the good leg, the other one is dragged
		const float Drop = FMath::Max(0.f, FMath::Sin(StepPhase)) * MoveAlpha * Limp;
		Pose[EHasanBone::Chest] = Tip(-13.f * Drop) * Lean(12.f * Drop) * Pose[EHasanBone::Chest];
		Pose[EHasanBone::ShinR] = FQuat::Slerp(Pose[EHasanBone::ShinR], Swing(-7.f), 0.75f * Limp * MoveAlpha);
	}
	Acting.Apply(Pose, MoveAlpha, StepPhase);
	if (LookNow > 0.01f && !bCrawling)
	{
		const FVector Way = GetComponentTransform().InverseTransformPosition(LookPlace) - FVector(0.0, 0.0, 160.0 * Size);
		const float Side = FMath::Clamp(static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X))), -105.f, 105.f) * LookNow;
		const float Up = FMath::Clamp(static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Way.Z, FMath::Max(30.0, Way.Size2D())))), -35.f, 30.f) * LookNow;
		Pose[EHasanBone::Chest] = Turn(Side * 0.28f) * Pose[EHasanBone::Chest];
		Pose[EHasanBone::Head] = FQuat::Slerp(Pose[EHasanBone::Head], Turn(Side * 0.72f) * Lean(-Up), LookNow);
	}
	if (GunRaised > 0.f)
	{
		Pose[EHasanBone::Chest] = FQuat::Slerp(Pose[EHasanBone::Chest], Turn(-34.f) * Lean(4.f), GunRaised);
		Pose[EHasanBone::Head] = FQuat::Slerp(Pose[EHasanBone::Head], Turn(34.f), GunRaised);
	}

	MakeBones(Pose, BoneRotation, BonePosition);
	if (GunRaised > 0.f)
	{
		PointArm(BoneRotation, BonePosition);
	}
	if (RecoverTime < RecoverLength)
	{
		const float Part = SmoothRamp(RecoverTime / RecoverLength);
		for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
		{
			BoneRotation[Bone] = FQuat::Slerp(FromRotation[Bone], BoneRotation[Bone], Part);
			BonePosition[Bone] = FMath::Lerp(FromPosition[Bone], BonePosition[Bone], static_cast<double>(Part));
		}
	}
	BendSkin(BoneRotation, BonePosition);
}

void UCitizenBodyComponent::MakeBones(const FHasanPose& Pose, FQuat* OutRotation, FVector* OutPosition) const
{
	for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
	{
		const FVector Joint(Person->Joints[Bone]);
		const int32 Parent = PersonParents[Bone];
		if (Parent < 0)
		{
			OutRotation[Bone] = Pose.Rotation[Bone];
			OutPosition[Bone] = Joint;
		}
		else
		{
			OutRotation[Bone] = OutRotation[Parent] * Pose.Rotation[Bone];
			OutPosition[Bone] = OutPosition[Parent] + OutRotation[Parent].RotateVector(Joint - FVector(Person->Joints[Parent]));
		}
	}

	// Whatever is lowest stands or lies on the ground
	double Lowest = UE_BIG_NUMBER;
	double LowestSole = UE_BIG_NUMBER;
	for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(BodyBalls)); ++Index)
	{
		const FBodyBall& Ball = BodyBalls[Index];
		const double Z = OutPosition[Ball.Bone].Z + OutRotation[Ball.Bone].RotateVector(Ball.Place).Z - Ball.Radius;
		Lowest = FMath::Min(Lowest, Z);
		LowestSole = Index < 4 ? Lowest : LowestSole;
	}
	const double OwnDrop = FMath::Max(-static_cast<double>(Pose.HipDrop), -LowestSole);
	double Drop = FMath::Lerp(-LowestSole, OwnDrop, static_cast<double>(Pose.HipDropWeight));
	Drop = FMath::Max(Drop, -Lowest);
	for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
	{
		OutPosition[Bone].Z += Drop;
		OutPosition[Bone] *= Size;
	}
	// The floor is about two centimetres below the feet of an Unreal character
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		const UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement();
		if (MoveComp && MoveComp->IsMovingOnGround() && MoveComp->CurrentFloor.IsWalkableFloor())
		{
			const double Gap = FMath::Clamp(MoveComp->CurrentFloor.GetDistanceToFloor(), 0.f, 6.f);
			for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
			{
				OutPosition[Bone].Z -= Gap;
			}
		}
	}
}

void UCitizenBodyComponent::PointArm(FQuat* InOutRotation, FVector* InOutPosition) const
{
	const FVector Shoulder = InOutPosition[5];
	const FVector Way = (GetComponentTransform().InverseTransformPosition(GunTarget) - Shoulder).GetSafeNormal();
	const FVector UpperRest = FVector(Person->Joints[6]) - FVector(Person->Joints[5]);
	const FVector ForeRest = FVector(Person->Joints[PersonModels::RightWrist]) - FVector(Person->Joints[6]);
	const FQuat Straight = FRotationMatrix::MakeFromXZ(Way, FVector(0.0, 0.0, 1.0)).ToQuat();
	// Thumb up, the arm nearly straight
	const FQuat Drawn = FRotationMatrix::MakeFromXZ(ForeRest, FVector(1.0, 0.0, 0.0)).ToQuat();
	const FQuat Upper = FQuat::FindBetweenNormals(UpperRest.GetSafeNormal(), (Way + FVector(0.0, 0.05, -0.12)).GetSafeNormal());
	InOutRotation[5] = FQuat::Slerp(InOutRotation[5], Upper, GunRaised);
	InOutPosition[6] = Shoulder + InOutRotation[5].RotateVector(UpperRest) * Size;
	InOutRotation[6] = FQuat::Slerp(InOutRotation[6], Straight * Drawn.Inverse(), GunRaised);
}

FTransform UCitizenBodyComponent::GetRightHand() const
{
	const FVector ForeRest = FVector(Person->Joints[PersonModels::RightWrist]) - FVector(Person->Joints[6]);
	const FQuat Hand = BoneRotation[6] * FRotationMatrix::MakeFromXZ(ForeRest, FVector(1.0, 0.0, 0.0)).ToQuat();
	const FVector Place = BonePosition[6] + BoneRotation[6].RotateVector(ForeRest) * Size + Hand.RotateVector(FVector(9.0, -2.5, 0.0)) * Size;
	const FTransform& World = GetComponentTransform();
	return FTransform(World.GetRotation() * Hand, World.TransformPosition(Place));
}

FTransform UCitizenBodyComponent::GetSlungGun(const FVector& Middle, double HalfThick) const
{
	const int32 Chest = static_cast<int32>(EHasanBone::Chest);
	const FVector Joint(Person->Joints[Chest]);
	const FQuat Slung = BoneRotation[Chest] * FRotationMatrix::MakeFromXZ(FVector(0.0, -0.26, 0.97), FVector(0.0, 0.97, 0.26)).ToQuat();
	const FVector Spot = FVector(BackX - HalfThick, 0.0, Joint.Z + 6.0) - Joint;
	const FVector Place = BonePosition[Chest] + BoneRotation[Chest].RotateVector(Spot) * Size - Slung.RotateVector(Middle);
	const FTransform& World = GetComponentTransform();
	return FTransform(World.GetRotation() * Slung, World.TransformPosition(Place));
}

void UCitizenBodyComponent::BendSkin(const FQuat* InRotation, const FVector* InPosition)
{
	const FAutoModel& Model = *Person->Model;
	const int32 NumVertices = RestPositions.Num();
	BentPositions.SetNum(NumVertices);
	BentNormals.SetNum(NumVertices);

	// Every bone as three axes and a place: a few multiplications for each vertex
	FVector AxisX[FHasanPose::NumBones];
	FVector AxisY[FHasanPose::NumBones];
	FVector AxisZ[FHasanPose::NumBones];
	FVector Offset[FHasanPose::NumBones];
	for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
	{
		AxisX[Bone] = InRotation[Bone].RotateVector(FVector(1.0, 0.0, 0.0));
		AxisY[Bone] = InRotation[Bone].RotateVector(FVector(0.0, 1.0, 0.0));
		AxisZ[Bone] = InRotation[Bone].RotateVector(FVector(0.0, 0.0, 1.0));
		const FVector Joint = FVector(Person->Joints[Bone]) * Size;
		Offset[Bone] = InPosition[Bone] - (AxisX[Bone] * Joint.X + AxisY[Bone] * Joint.Y + AxisZ[Bone] * Joint.Z);
	}

	const int32 LostBones = GetPartBones(LostParts);
	for (int32 Index = 0; Index < NumVertices; ++Index)
	{
		const uint8* Skin = Model.Skin + Index * 3;
		const int32 BoneA = Skin[0];
		const int32 BoneB = Skin[1];
		const double Part = Skin[2] / 255.0;
		const FVector P = RestPositions[Index] * Size;
		const FVector& N = RestNormals[Index];
		const FVector InA = Offset[BoneA] + AxisX[BoneA] * P.X + AxisY[BoneA] * P.Y + AxisZ[BoneA] * P.Z;
		const FVector NormalA = AxisX[BoneA] * N.X + AxisY[BoneA] * N.Y + AxisZ[BoneA] * N.Z;
		if (Skin[2] == 0)
		{
			BentPositions[Index] = InA;
			BentNormals[Index] = NormalA;
		}
		else
		{
			const FVector InB = Offset[BoneB] + AxisX[BoneB] * P.X + AxisY[BoneB] * P.Y + AxisZ[BoneB] * P.Z;
			const FVector NormalB = AxisX[BoneB] * N.X + AxisY[BoneB] * N.Y + AxisZ[BoneB] * N.Z;
			BentPositions[Index] = InA + (InB - InA) * Part;
			BentNormals[Index] = NormalA + (NormalB - NormalA) * Part;
		}

		// What is gone is pulled together into a ragged stump
		if (LostBones != 0)
		{
			const int32 Bone = Skin[2] > 127 ? BoneB : BoneA;
			if (LostBones & (1 << Bone))
			{
				int32 Root = Bone;
				while (LostBones & (1 << PersonParents[Root]))
				{
					Root = PersonParents[Root];
				}
				const double Ragged = (Index * 7 % 11) / 11.0;
				const FVector Bone01 = (InPosition[Root] - InPosition[PersonParents[Root]]).GetSafeNormal();
				BentPositions[Index] = InPosition[Root] + Bone01 * (Ragged * 5.0 - 1.0) + BentNormals[Index] * (Root == 2 ? 3.4 : 2.0) * (1.0 - Ragged);
			}
		}
	}
	UpdateMeshSection(0, BentPositions, BentNormals, TArray<FVector2D>(), BloodColors, TArray<FProcMeshTangent>());
}

// ---------------------------------------------------------------------------------------------
// Falling and getting up
// ---------------------------------------------------------------------------------------------

void UCitizenBodyComponent::Collapse(const FVector& Velocity)
{
	if (bLimpBody)
	{
		Ragdoll.PushAll(Velocity);
		return;
	}
	bLimpBody = true;
	bSkinned = false;
	GunRaised = 0.f;
	const FTransform& Place = GetComponentTransform();
	FQuat WorldRotation[FHasanPose::NumBones];
	FVector WorldPosition[FHasanPose::NumBones];
	for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
	{
		WorldRotation[Bone] = Place.GetRotation() * BoneRotation[Bone];
		WorldPosition[Bone] = Place.TransformPosition(BonePosition[Bone]);
	}
	Ragdoll.Start(*Person, Size, WorldRotation, WorldPosition, Velocity);
}

void UCitizenBodyComponent::Recover()
{
	if (!bLimpBody)
	{
		return;
	}
	bLimpBody = false;
	FQuat WorldRotation[FHasanPose::NumBones];
	FVector WorldPosition[FHasanPose::NumBones];
	Ragdoll.GetBones(WorldRotation, WorldPosition);
	const FTransform& Place = GetComponentTransform();
	for (int32 Bone = 0; Bone < FHasanPose::NumBones; ++Bone)
	{
		FromRotation[Bone] = Place.GetRotation().Inverse() * WorldRotation[Bone];
		FromPosition[Bone] = Place.InverseTransformPosition(WorldPosition[Bone]);
	}
	RecoverTime = 0.f;
	MoveAlpha = 0.f;
}

// ---------------------------------------------------------------------------------------------
// Wounds
// ---------------------------------------------------------------------------------------------

int32 UCitizenBodyComponent::FindVertex(const FVector& Place) const
{
	const FVector Local = GetComponentTransform().InverseTransformPosition(Place);
	int32 Best = -1;
	double Nearest = UE_BIG_NUMBER;
	for (int32 Index = 0; Index < BentPositions.Num(); ++Index)
	{
		const double Far = (BentPositions[Index] - Local).SizeSquared();
		if (Far < Nearest)
		{
			Nearest = Far;
			Best = Index;
		}
	}
	return Best;
}

EHasanBone UCitizenBodyComponent::FindBone(const FVector& Place) const
{
	const int32 Vertex = FindVertex(Place);
	if (Vertex < 0)
	{
		return EHasanBone::Chest;
	}
	const uint8* Skin = Person->Model->Skin + Vertex * 3;
	return static_cast<EHasanBone>(Skin[2] > 127 ? Skin[1] : Skin[0]);
}

void UCitizenBodyComponent::AddWound(const FVector& Place, float WoundSize)
{
	const EBloodAmount Blood = UAutoPlayerSettings::Get()->GetBlood();
	if (Blood == EBloodAmount::None)
	{
		return;
	}
	WoundSize *= Blood == EBloodAmount::Less ? 0.6f : 1.f;
	const int32 Vertex = FindVertex(Place);
	if (Vertex < 0)
	{
		return;
	}
	Wounds.Add(RestPositions[Vertex], WoundSize, /*bStain*/ false);
	bPaintNeeded = true;
	PaintPause = 0.f;
}

void UCitizenBodyComponent::AddStain(const FVector& Place, float StainSize)
{
	if (UAutoPlayerSettings::Get()->GetBlood() != EBloodAmount::All)
	{
		return;
	}
	const int32 Vertex = FindVertex(Place);
	if (Vertex < 0)
	{
		return;
	}
	Wounds.Add(RestPositions[Vertex], StainSize, /*bStain*/ true);
	bPaintNeeded = true;
}

void UCitizenBodyComponent::Burn(float Amount)
{
	Soot = FMath::Clamp(FMath::Max(Soot, Amount), 0.f, 1.f);
	bPaintNeeded = true;
	PaintPause = 0.f;
}

void UCitizenBodyComponent::PaintFace(const FLinearColor& Color)
{
	if (FacePaint >= 1.f && FaceColor == Color)
	{
		return;
	}
	FacePaint = FMath::Min(1.f, FacePaint + 0.12f);
	FaceColor = Color;
	if (UMaterialInstanceDynamic* Look = Cast<UMaterialInstanceDynamic>(GetMaterial(0)))
	{
		Look->SetVectorParameterValue(TEXT("Paint"), Color);
	}
	bPaintNeeded = true;
}

void UCitizenBodyComponent::PaintBlood()
{
	const FAutoModel& Model = *Person->Model;
	const int32 LostBones = GetPartBones(LostParts);
	for (int32 Index = 0; Index < RestPositions.Num(); ++Index)
	{
		const FVector& P = RestPositions[Index];
		const float Rough = FBodyWounds::GetRoughness(Index);
		float Blood = Wounds.GetBlood(P, Index);
		if (LostBones != 0)
		{
			const uint8* Skin = Model.Skin + Index * 3;
			for (int32 Bone = 1; Bone < FHasanPose::NumBones; ++Bone)
			{
				if ((LostBones & (1 << Bone)) && !(LostBones & (1 << PersonParents[Bone])))
				{
					const double Far = (P - FVector(Person->Joints[Bone])).Size();
					Blood = FMath::Max(Blood, FMath::Clamp(static_cast<float>(2.0 - Far / 11.0) * Rough, 0.f, 1.f));
				}
			}
			if (LostBones & (1 << (Skin[2] > 127 ? Skin[1] : Skin[0])))
			{
				Blood = 1.f;
			}
		}
		const float Black = FMath::Clamp(Soot * (0.75f + 0.5f * Rough) - 0.1f, 0.f, 1.f);
		float Sprayed = 0.f;
		if (FacePaint > 0.f)
		{
			const double Far = (P - FVector(Person->Joints[static_cast<int32>(EHasanBone::Head)]) - FVector(11.0, 0.0, 12.0)).Size();
			Sprayed = FacePaint * FMath::Clamp(static_cast<float>(2.1 - Far / 7.0) * Rough, 0.f, 0.95f);
		}
		BloodColors[Index] = FColor(static_cast<uint8>(255.f * (1.f - Blood)), static_cast<uint8>(255.f * (1.f - Black)), static_cast<uint8>(255.f * (1.f - Sprayed)), 255);
	}
}

int32 UCitizenBodyComponent::GetPartBones(int32 Parts)
{
	using namespace PersonParts;
	int32 Bones = 0;
	Bones |= Parts & Head ? 1 << 2 : 0;
	Bones |= Parts & ArmL ? 1 << 3 | 1 << 4 : 0;
	Bones |= Parts & ForearmL ? 1 << 4 : 0;
	Bones |= Parts & ArmR ? 1 << 5 | 1 << 6 : 0;
	Bones |= Parts & ForearmR ? 1 << 6 : 0;
	Bones |= Parts & ShinL ? 1 << 8 | 1 << 9 : 0;
	Bones |= Parts & ShinR ? 1 << 11 | 1 << 12 : 0;
	return Bones;
}

bool UCitizenBodyComponent::CutOff(PersonParts::EPart Part, FBodyPiece& OutPiece)
{
	const int32 Bones = GetPartBones(Part) & ~GetPartBones(LostParts);
	if (Bones == 0 || BentPositions.Num() != RestPositions.Num())
	{
		return false;
	}
	const FAutoModel& Model = *Person->Model;
	const FTransform& Place = GetComponentTransform();
	TArray<int32> NewIndex;
	NewIndex.Init(-1, RestPositions.Num());
	const auto IsPart = [&Model, Bones](int32 Vertex)
	{
		const uint8* Skin = Model.Skin + Vertex * 3;
		return (Bones & (1 << (Skin[2] > 127 ? Skin[1] : Skin[0]))) != 0;
	};
	FVector Sum = FVector::ZeroVector;
	for (int32 Index = 0; Index + 2 < Model.Sections[0].NumIndices; Index += 3)
	{
		const int32* Corner = Model.Indices + Index;
		if (!IsPart(Corner[0]) || !IsPart(Corner[1]) || !IsPart(Corner[2]))
		{
			continue;
		}
		for (int32 Side = 0; Side < 3; ++Side)
		{
			const int32 Vertex = Corner[Side];
			if (NewIndex[Vertex] < 0)
			{
				NewIndex[Vertex] = OutPiece.Positions.Num();
				OutPiece.Positions.Add(Place.TransformPosition(BentPositions[Vertex]));
				OutPiece.Normals.Add(Place.TransformVectorNoScale(BentNormals[Vertex]));
				OutPiece.UVs.Add(FVector2D(Model.UVs[Vertex * 2] / 65535.0, Model.UVs[Vertex * 2 + 1] / 65535.0));
				FColor Color = BloodColors[Vertex];
				Sum += OutPiece.Positions.Last();
				// Raw where it was torn off
				double Far = UE_BIG_NUMBER;
				for (int32 Bone = 1; Bone < FHasanPose::NumBones; ++Bone)
				{
					if ((Bones & (1 << Bone)) && !(Bones & (1 << PersonParents[Bone])))
					{
						Far = FMath::Min(Far, (RestPositions[Vertex] - FVector(Person->Joints[Bone])).Size());
					}
				}
				OutPiece.Paint = FaceColor;
				Color.R = static_cast<uint8>(FMath::Min(static_cast<double>(Color.R), 255.0 * FMath::Clamp(Far / 11.0 - 0.7, 0.0, 1.0)));
				OutPiece.Colors.Add(Color);
			}
			OutPiece.Triangles.Add(NewIndex[Vertex]);
		}
	}
	LostParts |= Part;
	bPaintNeeded = true;
	PaintPause = 0.f;
	bSkinned = false;
	if (OutPiece.Positions.Num() == 0)
	{
		return false;
	}
	OutPiece.Middle = Sum / OutPiece.Positions.Num();
	for (FVector& Position : OutPiece.Positions)
	{
		Position -= OutPiece.Middle;
	}
	return true;
}

void UCitizenBodyComponent::GetStump(PersonParts::EPart Part, FVector& OutPlace, FVector& OutWay) const
{
	using namespace PersonParts;
	const int32 Bone = Part == Head ? 2 : Part == ArmL ? 3 : Part == ForearmL ? 4 : Part == ArmR ? 5 : Part == ForearmR ? 6 : Part == ShinL ? 8 : 11;
	const FTransform& Place = GetComponentTransform();
	OutPlace = Place.TransformPosition(BonePosition[Bone]);
	OutWay = Place.TransformVectorNoScale((BonePosition[Bone] - BonePosition[PersonParents[Bone]]).GetSafeNormal());
}

FVector UCitizenBodyComponent::GetBonePlace(EHasanBone Bone) const
{
	return GetComponentTransform().TransformPosition(BonePosition[static_cast<int32>(Bone)]);
}

FVector UCitizenBodyComponent::GetHeadPlace() const
{
	return GetComponentTransform().TransformPosition(BonePosition[2] + BoneRotation[2].RotateVector(FVector(3.0, 0.0, 15.0)) * Size);
}

FVector UCitizenBodyComponent::GetFootPlace(bool bLeft) const
{
	const int32 Bone = bLeft ? 9 : 12;
	return GetComponentTransform().TransformPosition(BonePosition[Bone] + BoneRotation[Bone].RotateVector(FVector(4.0, 0.0, -9.0)) * Size);
}
