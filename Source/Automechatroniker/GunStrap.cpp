// Grand Theft Automechatroniker

#include "GunStrap.h"
#include "AutoModel.h"
#include "HasanBodyComponent.h"

namespace
{
	constexpr double StrapHalfWidth = 1.7;
	constexpr double StrapThickness = 0.45;
	/** How far above the hoodie its middle lies */
	constexpr double StrapAbove = 0.55;
	/** The way around the body is a circle of directions from the middle of the chest: over the left shoulder, across the chest, under the right arm */
	constexpr int32 NumStrapAnchors = 40;
	constexpr double StrapFrom = -58.0;
	constexpr double StrapTo = 198.0;
	/** The straight pieces from the body to the gun */
	constexpr int32 NumStrapEnds = 4;
	constexpr uint32 StrapColor = 0x3b2f22;

	/** Belongs to the body and not to an arm, a leg or the head. */
	bool IsTorso(const FAutoModel& Model, int32 Vertex)
	{
		const uint8* Skin = Model.Skin + Vertex * 3;
		const int32 Bone = Skin[2] > 127 ? Skin[1] : Skin[0];
		return Bone == static_cast<int32>(EHasanBone::Pelvis) || Bone == static_cast<int32>(EHasanBone::Chest);
	}
}

void UGunStrapComponent::Prepare(const UHasanBodyComponent& Body)
{
	const FAutoModel& Model = UHasanBodyComponent::GetModel();
	const TArray<FVector>& Rest = Body.GetRestPositions();

	const auto Nearest = [&Model, &Rest](const FVector& Place)
	{
		int32 Best = 0;
		double Least = UE_BIG_NUMBER;
		for (int32 Vertex = 0; Vertex < Rest.Num(); ++Vertex)
		{
			const double Distance = FVector::DistSquared(Rest[Vertex], Place);
			if (Distance < Least && IsTorso(Model, Vertex))
			{
				Least = Distance;
				Best = Vertex;
			}
		}
		return Best;
	};

	// ---- How far away is the hoodie in each direction? The outermost layer counts ----
	const FVector Middle(0.0, 0.0, 121.0);
	const FVector ToShoulder = FVector(0.0, -0.62, 0.785).GetSafeNormal();
	FVector Ways[NumStrapAnchors];
	double Far[NumStrapAnchors] = {};
	for (int32 Index = 0; Index < NumStrapAnchors; ++Index)
	{
		const double Angle = FMath::DegreesToRadians(FMath::Lerp(StrapFrom, StrapTo, static_cast<double>(Index) / (NumStrapAnchors - 1)));
		Ways[Index] = ToShoulder * FMath::Cos(Angle) + FVector(1.0, 0.0, 0.0) * FMath::Sin(Angle);
	}
	for (int32 Triangle = 0; Triangle + 2 < Model.Sections[0].NumIndices; Triangle += 3)
	{
		const int32* Corner = Model.Indices + Triangle;
		if (!IsTorso(Model, Corner[0]) || !IsTorso(Model, Corner[1]) || !IsTorso(Model, Corner[2]))
		{
			continue;
		}
		const FVector From = Rest[Corner[0]] - Middle;
		const FVector SideA = Rest[Corner[1]] - Rest[Corner[0]];
		const FVector SideB = Rest[Corner[2]] - Rest[Corner[0]];
		for (int32 Index = 0; Index < NumStrapAnchors; ++Index)
		{
			// Where does the ray go through this triangle?
			const FVector Cross = FVector::CrossProduct(Ways[Index], SideB);
			const double Scale = FVector::DotProduct(SideA, Cross);
			if (FMath::Abs(Scale) < 1.0e-9)
			{
				continue;
			}
			const double A = FVector::DotProduct(From * -1.0, Cross) / Scale;
			const FVector Other = FVector::CrossProduct(From * -1.0, SideA);
			const double B = FVector::DotProduct(Ways[Index], Other) / Scale;
			if (A >= 0.0 && B >= 0.0 && A + B <= 1.0)
			{
				Far[Index] = FMath::Max(Far[Index], FVector::DotProduct(SideB, Other) / Scale);
			}
		}
	}

	// It is pulled tight: over a small hollow it goes straight on
	const double StepCosine = FMath::Cos(FMath::DegreesToRadians((StrapTo - StrapFrom) / (NumStrapAnchors - 1)));
	for (int32 Round = 0; Round < 6; ++Round)
	{
		for (int32 Index = 1; Index + 1 < NumStrapAnchors; ++Index)
		{
			const double Before = Far[Index - 1];
			const double After = Far[Index + 1];
			Far[Index] = FMath::Max(Far[Index], 2.0 * Before * After * StepCosine / FMath::Max(Before + After, 1.0));
		}
	}

	Anchors.Reset();
	for (int32 Index = 0; Index < NumStrapAnchors; ++Index)
	{
		const FVector Place = Middle + Ways[Index] * (Far[Index] + StrapAbove);
		FAnchor Anchor;
		Anchor.Vertex = Nearest(Place);
		Anchor.Offset = Place - Rest[Anchor.Vertex];
		Anchor.Out = Ways[Index];
		Anchors.Add(Anchor);
	}

	BackVertices.Reset();
	for (double Height = 88.0; Height <= 150.0; Height += 6.2)
	{
		for (const double Side : { -4.0, 0.0, 4.0 })
		{
			BackVertices.Add(Nearest(FVector(-21.0, Side, Height)));
		}
	}
}

void UGunStrapComponent::Bend(const UHasanBodyComponent& Body, const FAnchor& Anchor, FVector& OutPlace, FVector& OutAway)
{
	// The hoodie turns where its surface turns
	const FQuat Turn = FQuat::FindBetweenNormals(Body.GetRestNormals()[Anchor.Vertex], Body.GetBentNormals()[Anchor.Vertex].GetSafeNormal());
	OutPlace = Body.GetBentPositions()[Anchor.Vertex] + Turn.RotateVector(Anchor.Offset);
	OutAway = Turn.RotateVector(Anchor.Out);
}

FTransform UGunStrapComponent::FindBack(const UHasanBodyComponent& Body) const
{
	const TArray<FVector>& Bent = Body.GetBentPositions();
	const FTransform& Chest = Body.GetChestMove();
	const int32 Num = BackVertices.Num();
	if (Num < 6)
	{
		return FTransform(Chest.GetRotation() * FRotationMatrix::MakeFromXZ(FVector(0.0, 0.0, 1.0), FVector(0.0, -1.0, 0.0)).ToQuat(), Chest.TransformPosition(FVector(-18.4, 0.0, 119.0)));
	}

	// From the lowest to the highest points; then as far out as the roundest place in between
	FVector Low = FVector::ZeroVector;
	FVector High = FVector::ZeroVector;
	for (int32 Index = 0; Index < 6; ++Index)
	{
		Low += Bent[BackVertices[Index]] * (1.0 / 6.0);
		High += Bent[BackVertices[Num - 1 - Index]] * (1.0 / 6.0);
	}
	const FVector Up = (High - Low).GetSafeNormal();
	const FVector Left = Chest.GetRotation().RotateVector(FVector(0.0, -1.0, 0.0));
	const FVector Out = FVector::CrossProduct(Left, Up).GetSafeNormal();
	const FVector Center = (Low + High) * 0.5;
	double Farthest = -UE_BIG_NUMBER;
	for (const int32 Vertex : BackVertices)
	{
		Farthest = FMath::Max(Farthest, FVector::DotProduct(Bent[Vertex] - Center, Out));
	}
	return FTransform(FRotationMatrix::MakeFromXZ(Up, FVector::CrossProduct(Up, Out)).ToQuat(), Center + Out * Farthest);
}

void UGunStrapComponent::Follow(const UHasanBodyComponent& Body, const FVector& Top, const FVector& Bottom)
{
	if (Anchors.Num() < 2)
	{
		return;
	}
	TArray<FVector> Places;
	TArray<FVector> Aways;
	FVector Place;
	FVector Away;
	const auto AddEnd = [&Places, &Aways](const FVector& From, const FVector& To, const FVector& Direction, bool bWithTo)
	{
		for (int32 Index = bWithTo ? 1 : 0; Index < NumStrapEnds + (bWithTo ? 1 : 0); ++Index)
		{
			Places.Add(FMath::Lerp(From, To, static_cast<double>(Index) / NumStrapEnds));
			Aways.Add(Direction);
		}
	};
	Bend(Body, Anchors[0], Place, Away);
	AddEnd(Top, Place, Away, false);
	for (const FAnchor& Anchor : Anchors)
	{
		Bend(Body, Anchor, Place, Away);
		Places.Add(Place);
		Aways.Add(Away);
	}
	AddEnd(Place, Bottom, Away, true);
	// Leather has no kinks: wherever the hoodie makes folds, it goes over them
	for (int32 Round = 0; Round < 3; ++Round)
	{
		FVector Before = Places[0];
		for (int32 Index = 1; Index + 1 < Places.Num(); ++Index)
		{
			const FVector Now = Places[Index];
			const FVector Middle = (Before + Places[Index + 1]) * 0.5;
			// Outwards as much as it takes, inwards only a little
			const double Out = FVector::DotProduct(Middle - Now, Aways[Index]);
			Places[Index] = FMath::Lerp(Now, Middle, 0.5) - Aways[Index] * FMath::Min(0.0, 0.5 * Out + 0.05);
			Before = Now;
		}
	}

	// ---- A flat band: every place gets four corners, every side has its own points so that the edges stay sharp ----
	const int32 Num = Places.Num();
	TArray<FVector> Points;
	TArray<FVector> Normals;
	TArray<int32> Triangles;
	for (int32 Side = 0; Side < 4; ++Side)
	{
		for (int32 Index = 0; Index < Num; ++Index)
		{
			const FVector Along = (Places[FMath::Min(Index + 1, Num - 1)] - Places[FMath::Max(Index - 1, 0)]).GetSafeNormal();
			const FVector Across = FVector::CrossProduct(Along, Aways[Index]).GetSafeNormal();
			const FVector Outwards = FVector::CrossProduct(Across, Along);
			const FVector Corners[] = { Across * StrapHalfWidth + Outwards * StrapThickness * 0.5, Across * -StrapHalfWidth + Outwards * StrapThickness * 0.5,
				Across * -StrapHalfWidth - Outwards * StrapThickness * 0.5, Across * StrapHalfWidth - Outwards * StrapThickness * 0.5 };
			const FVector Faces[] = { Outwards, Across * -1.0, Outwards * -1.0, Across };
			Points.Add(Places[Index] + Corners[Side]);
			Points.Add(Places[Index] + Corners[(Side + 1) % 4]);
			Normals.Add(Faces[Side]);
			Normals.Add(Faces[Side]);
			if (Index + 1 < Num)
			{
				const int32 First = (Side * Num + Index) * 2;
				Triangles.Append({ First, First + 1, First + 2, First + 1, First + 3, First + 2 });
			}
		}
	}
	const TArray<FVector2D> NoUVs;
	const TArray<FColor> NoColors;
	const TArray<FProcMeshTangent> NoTangents;
	if (GetNumSections() == 0)
	{
		CreateMeshSection(0, Points, Triangles, Normals, NoUVs, NoColors, NoTangents, /*bCreateCollision*/ false);
		AutoModels::Paint(this, 0, AutoModels::ToLinear(StrapColor));
	}
	else
	{
		UpdateMeshSection(0, Points, Normals, NoUVs, NoColors, NoTangents);
	}
}
