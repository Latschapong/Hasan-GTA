// Grand Theft Automechatroniker

#include "BulletMarks.h"
#include "AutoModel.h"

namespace
{
	constexpr int32 MaxMarks = 60;
	/** Corners of the hole and of the rim around it */
	constexpr int32 MarkCorners = 7;
	constexpr int32 HoleSection = 0;
	constexpr int32 RimSection = 1;
}

UBulletMarksComponent::UBulletMarksComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	SetCastShadow(false);
}

UBulletMarksComponent* UBulletMarksComponent::Find(USceneComponent* Target)
{
	for (USceneComponent* Child : Target->GetAttachChildren())
	{
		if (UBulletMarksComponent* Marks = Cast<UBulletMarksComponent>(Child))
		{
			return Marks;
		}
	}
	return nullptr;
}

void UBulletMarksComponent::AddMark(USceneComponent* Target, const FVector& Point, const FVector& Normal, bool bMetal, float Size)
{
	if (!Target || !Target->GetOwner())
	{
		return;
	}
	UBulletMarksComponent* Marks = Find(Target);
	if (!Marks)
	{
		Marks = NewObject<UBulletMarksComponent>(Target->GetOwner());
		Marks->SetupAttachment(Target);
		Marks->RegisterComponent();

		Marks->Places.Init(FVector::ZeroVector, MaxMarks);
		Marks->Holes.Init(FVector::ZeroVector, MaxMarks * MarkCorners);
		Marks->Rims.Init(FVector::ZeroVector, MaxMarks * MarkCorners);
		Marks->HoleNormals.Init(FVector(0.0, 0.0, 1.0), MaxMarks * MarkCorners);
		Marks->RimNormals = Marks->HoleNormals;
		TArray<int32> Triangles;
		for (int32 Mark = 0; Mark < MaxMarks; ++Mark)
		{
			for (int32 Corner = 1; Corner + 1 < MarkCorners; ++Corner)
			{
				Triangles.Add(Mark * MarkCorners);
				Triangles.Add(Mark * MarkCorners + Corner + 1);
				Triangles.Add(Mark * MarkCorners + Corner);
			}
		}
		for (const int32 Section : { HoleSection, RimSection })
		{
			Marks->CreateMeshSection(Section, Marks->Holes, Triangles, Marks->HoleNormals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
		}
		AutoModels::Paint(Marks, HoleSection, FLinearColor(0.004f, 0.004f, 0.005f));
		AutoModels::Paint(Marks, RimSection, bMetal ? FLinearColor(0.36f, 0.37f, 0.38f) : FLinearColor(0.42f, 0.39f, 0.35f));
	}

	const FTransform& Place = Target->GetComponentTransform();
	const FVector Local = Place.InverseTransformPosition(Point);
	const FVector Out = Place.InverseTransformVectorNoScale(Normal).GetSafeNormal();
	const FVector Right = FVector::CrossProduct(Out, FMath::Abs(Out.Z) > 0.8 ? FVector(1.0, 0.0, 0.0) : FVector(0.0, 0.0, 1.0)).GetSafeNormal();
	const FVector Above = FVector::CrossProduct(Right, Out);
	const int32 First = Marks->NextMark * MarkCorners;
	const double Start = FMath::FRandRange(0.0, 6.28);
	for (int32 Corner = 0; Corner < MarkCorners; ++Corner)
	{
		const double Angle = Start + Corner * (6.2831853 / MarkCorners);
		const FVector Side = Right * FMath::Cos(Angle) + Above * FMath::Sin(Angle);
		// Two flat, uneven discs: the dark hole lies a hair above the bright rim
		Marks->Holes[First + Corner] = Local + Out * 0.22 + Side * (Size * FMath::FRandRange(0.85, 1.1));
		Marks->Rims[First + Corner] = Local + Out * 0.12 + Side * (Size * FMath::FRandRange(bMetal ? 1.4 : 1.7, bMetal ? 2.2 : 3.4));
		Marks->HoleNormals[First + Corner] = Out;
		Marks->RimNormals[First + Corner] = Out;
	}
	Marks->Places[Marks->NextMark] = Local;
	Marks->NextMark = (Marks->NextMark + 1) % MaxMarks;
	Marks->Draw();
}

void UBulletMarksComponent::ClearNear(USceneComponent* Target, const FVector& Point, double Radius)
{
	UBulletMarksComponent* Marks = Target ? Find(Target) : nullptr;
	if (!Marks)
	{
		return;
	}
	for (int32 Mark = 0; Mark < MaxMarks; ++Mark)
	{
		if (FVector::DistSquared(Marks->Places[Mark], Point) < Radius * Radius)
		{
			for (int32 Corner = 0; Corner < MarkCorners; ++Corner)
			{
				Marks->Holes[Mark * MarkCorners + Corner] = FVector::ZeroVector;
				Marks->Rims[Mark * MarkCorners + Corner] = FVector::ZeroVector;
			}
		}
	}
	Marks->Draw();
}

void UBulletMarksComponent::Draw()
{
	UpdateMeshSection(HoleSection, Holes, HoleNormals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
	UpdateMeshSection(RimSection, Rims, RimNormals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
}
