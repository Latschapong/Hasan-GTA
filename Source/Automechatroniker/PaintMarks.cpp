// Grand Theft Automechatroniker

#include "PaintMarks.h"
#include "AutoMaterials.h"

namespace
{
	/** Enough for a name in large letters */
	constexpr int32 MaxPaintSpots = 900;
}

UPaintMarksComponent::UPaintMarksComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	SetCastShadow(false);
}

UPaintMarksComponent* UPaintMarksComponent::Find(USceneComponent* Target)
{
	for (USceneComponent* Child : Target->GetAttachChildren())
	{
		if (UPaintMarksComponent* Marks = Cast<UPaintMarksComponent>(Child))
		{
			return Marks;
		}
	}
	return nullptr;
}

UPaintMarksComponent* UPaintMarksComponent::GetOn(USceneComponent* Target)
{
	if (!Target || !Target->GetOwner())
	{
		return nullptr;
	}
	if (UPaintMarksComponent* Known = Find(Target))
	{
		return Known;
	}
	UMaterialInterface* Look = AutoMaterials::Paint();
	if (!Look)
	{
		return nullptr;
	}
	UPaintMarksComponent* Marks = NewObject<UPaintMarksComponent>(Target->GetOwner());
	Marks->SetupAttachment(Target);
	Marks->RegisterComponent();
	Marks->Positions.Init(FVector::ZeroVector, MaxPaintSpots * 4);
	Marks->Normals.Init(FVector(0.0, 0.0, 1.0), MaxPaintSpots * 4);
	Marks->Colors.Init(FColor(0, 0, 0, 0), MaxPaintSpots * 4);
	TArray<FVector2D> UVs;
	TArray<int32> Triangles;
	for (int32 Spot = 0; Spot < MaxPaintSpots; ++Spot)
	{
		UVs.Append({ FVector2D(0.0, 0.0), FVector2D(1.0, 0.0), FVector2D(1.0, 1.0), FVector2D(0.0, 1.0) });
		for (const int32 Step : { 0, 1, 2, 0, 2, 3 })
		{
			Triangles.Add(Spot * 4 + Step);
		}
	}
	Marks->CreateMeshSection(0, Marks->Positions, Triangles, Marks->Normals, UVs, Marks->Colors, TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
	Marks->SetMaterial(0, Look);
	return Marks;
}

void UPaintMarksComponent::Add(const FVector& Place, const FVector& Out, const FVector& Along, const FVector& Across, const FColor& Color)
{
	const int32 First = NextSpot * 4;
	// Later spots lie a hair above the earlier ones
	const FVector Middle = Place + Out * (0.25 + 0.15 * NextSpot / MaxPaintSpots);
	const FVector Corners[4] = { Middle - Along - Across, Middle + Along - Across, Middle + Along + Across, Middle - Along + Across };
	for (int32 Corner = 0; Corner < 4; ++Corner)
	{
		Positions[First + Corner] = Corners[Corner];
		Normals[First + Corner] = Out;
		Colors[First + Corner] = Color;
	}
	NextSpot = (NextSpot + 1) % MaxPaintSpots;
	++SpotsMade;
	Draw();
}

void UPaintMarksComponent::AddSpot(USceneComponent* Target, const FVector& Point, const FVector& Normal, const FLinearColor& Color, float Radius, float Strength)
{
	UPaintMarksComponent* Marks = GetOn(Target);
	if (!Marks)
	{
		return;
	}
	const FTransform& Place = Target->GetComponentTransform();
	const FVector Out = Place.InverseTransformVectorNoScale(Normal).GetSafeNormal();
	const FVector Right = FVector::CrossProduct(Out, FMath::Abs(Out.Z) > 0.8 ? FVector(1.0, 0.0, 0.0) : FVector(0.0, 0.0, 1.0)).GetSafeNormal();
	const FVector Above = FVector::CrossProduct(Right, Out);
	const double Turned = FMath::FRandRange(0.0, 6.2831853);
	const FVector Along = Right * FMath::Cos(Turned) + Above * FMath::Sin(Turned);
	const FColor Ink = FLinearColor(Color.R, Color.G, Color.B, Strength).ToFColor(/*bSRGB*/ false);
	const FVector Middle = Place.InverseTransformPosition(Point);
	if (Marks->SpotsMade > 0)
	{
		// The hand rests: the same spot gets thicker, it needs no second one
		const int32 Last = (Marks->NextSpot + MaxPaintSpots - 1) % MaxPaintSpots * 4;
		const FColor Before = Marks->Colors[Last];
		const FVector Diagonal = 0.5 * (Marks->Positions[Last + 2] - Marks->Positions[Last]);
		if (Before.R == Ink.R && Before.G == Ink.G && Before.B == Ink.B && Diagonal.Size() > Radius
			&& (Marks->Positions[Last] + Diagonal - Middle).Size() < 0.25 * Radius)
		{
			const uint8 Thicker = static_cast<uint8>(FMath::Min(255, Before.A + Ink.A / 3));
			for (int32 Corner = 0; Corner < 4; ++Corner)
			{
				Marks->Colors[Last + Corner].A = Thicker;
			}
			Marks->Draw();
			return;
		}
	}
	Marks->Add(Middle, Out, Along * Radius, FVector::CrossProduct(Out, Along) * Radius, Ink);
}

void UPaintMarksComponent::AddDrip(USceneComponent* Target, const FVector& Point, const FVector& Normal, const FLinearColor& Color, float Length)
{
	// On the ground nothing runs down
	UPaintMarksComponent* Marks = FMath::Abs(Normal.Z) < 0.6 ? GetOn(Target) : nullptr;
	if (!Marks)
	{
		return;
	}
	const FTransform& Place = Target->GetComponentTransform();
	const FVector Down = FVector::VectorPlaneProject(FVector(0.0, 0.0, -1.0), Normal).GetSafeNormal();
	const FVector Out = Place.InverseTransformVectorNoScale(Normal).GetSafeNormal();
	const FVector Along = Place.InverseTransformVectorNoScale(Down) * (0.5 * Length);
	const FVector Across = FVector::CrossProduct(Out, Along).GetSafeNormal() * FMath::FRandRange(0.8, 1.3);
	Marks->Add(Place.InverseTransformPosition(Point + Down * (0.45 * Length)), Out, Along, Across, FLinearColor(Color.R, Color.G, Color.B, 1.f).ToFColor(/*bSRGB*/ false));
}

void UPaintMarksComponent::ClearNear(USceneComponent* Target, const FVector& Point, double Radius)
{
	UPaintMarksComponent* Marks = Target ? Find(Target) : nullptr;
	if (!Marks)
	{
		return;
	}
	for (int32 Spot = 0; Spot < MaxPaintSpots; ++Spot)
	{
		if (FVector::DistSquared(0.5 * (Marks->Positions[Spot * 4] + Marks->Positions[Spot * 4 + 2]), Point) < Radius * Radius)
		{
			for (int32 Corner = 0; Corner < 4; ++Corner)
			{
				Marks->Positions[Spot * 4 + Corner] = FVector::ZeroVector;
			}
		}
	}
	Marks->Draw();
}

void UPaintMarksComponent::Draw()
{
	UpdateMeshSection(0, Positions, Normals, TArray<FVector2D>(), Colors, TArray<FProcMeshTangent>());
}
