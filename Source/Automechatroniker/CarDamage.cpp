// Grand Theft Automechatroniker

#include "CarDamage.h"
#include "AutoMaterials.h"
#include "AutoModel.h"
#include "CrashEffects.h"
#include "HasanCar.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
	/** Slower knocks than this (cm/s) leave no mark */
	constexpr float HarmlessSpeed = 160.f;
	/** Deepest dent of one crash and of all together (cm) */
	constexpr float DeepestDent = 38.f;
	constexpr float CrackedAt = 0.42f;

	/** How far the metal at this place can move (cm): the ends crumple, the cabin holds, and nothing gets into the wheels. */
	FVector GetLimits(const FVector& Rest)
	{
		const double X = FMath::Abs(Rest.X);
		const double High = FMath::Clamp((Rest.Z - 6.0) / 16.0, 0.0, 1.0); // above the wheels?
		const double Along = FMath::Lerp(FMath::Clamp((X - 160.0) * 0.8, 1.5, 40.0), FMath::Clamp((X - 95.0) * 0.36, 4.0, 40.0), High);
		const double NearWheel = FMath::Clamp((56.0 - FMath::Abs(X - 125.0)) / 14.0, 0.0, 1.0) * (1.0 - High);
		const double Sideways = FMath::Lerp(Rest.Z > 28.0 ? 8.0 : 13.0, 2.0, NearWheel);
		return FVector(Along, Sideways, Rest.Z > 28.0 ? 13.0 : 7.0);
	}
}

void UCarDamageComponent::Setup(UProceduralMeshComponent* Body, UProceduralMeshComponent* LeftDoor, UProceduralMeshComponent* RightDoor)
{
	using AutoModels::FirstWindowColor;
	using AutoModels::NumWindows;

	BodyMesh = Body;
	Parts.SetNum(3);
	Parts[0].Mesh = Body;
	Parts[0].Model = &AutoModels::CarBody();
	for (int32 Door = 0; Door < 2; ++Door)
	{
		Parts[Door + 1].Mesh = Door == 0 ? LeftDoor : RightDoor;
		Parts[Door + 1].Model = &AutoModels::CarDoor(Door);
		Parts[Door + 1].Offset = HasanCarShape::DoorHinges[Door];
	}

	// Unreal only prepares a material that is drawn somewhere: a speck of it hides under the bonnet
	Cracks = AutoMaterials::CrackedGlass(BodyMesh, TEXT("T_Cracks.jpg"));
	if (Cracks)
	{
		const int32 Speck = Parts[0].Model->NumSections;
		const TArray<FVector> Corners = { FVector(120.0, 0.0, -10.0), FVector(120.0, 0.2, -10.0), FVector(120.0, 0.0, -9.8) };
		const TArray<FVector> Up = { FVector(0.0, 0.0, 1.0), FVector(0.0, 0.0, 1.0), FVector(0.0, 0.0, 1.0) };
		const TArray<int32> Triangle = { 0, 1, 2 };
		BodyMesh->CreateMeshSection(Speck, Corners, Triangle, Up, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
		BodyMesh->SetMaterial(Speck, Cracks);
	}

	const FVector Middles[NumWindows] = { FVector(52.0, 0.0, 50.0), FVector(-164.0, 0.0, 48.0), FVector(-105.0, -67.0, 48.0), FVector(-105.0, 67.0, 48.0) };
	Windows.SetNum(NumWindows);
	const FAutoModel& Model = AutoModels::CarBody();
	for (int32 Section = 0; Section < Model.NumSections; ++Section)
	{
		const uint32 Color = Model.Sections[Section].Color;
		if (Color >= FirstWindowColor && Color < FirstWindowColor + NumWindows)
		{
			const int32 Index = static_cast<int32>(Color - FirstWindowColor);
			Windows[Index].Section = Section;
			Windows[Index].Middle = Middles[Index];
		}
	}
}

void UCarDamageComponent::ReadModels()
{
	for (FDentedPart& Part : Parts)
	{
		if (Part.Sections.Num() > 0)
		{
			continue;
		}
		Part.Sections.SetNum(Part.Model->NumSections);
		for (int32 Index = 0; Index < Part.Sections.Num(); ++Index)
		{
			FDentedSection& Section = Part.Sections[Index];
			AutoModels::ReadSection(*Part.Model, Index, Section.RestPositions, Section.RestNormals);
			Section.Positions = Section.RestPositions;
			Section.Normals = Section.RestNormals;
		}
	}
}

float UCarDamageComponent::Crash(const FVector& Point, const FVector& Inwards, float HalfWidth, float Speed)
{
	if (Speed < HarmlessSpeed || Parts.Num() == 0)
	{
		return 0.f;
	}
	ReadModels(); // only cars that crash need the memory

	const FVector Push = Inwards.GetSafeNormal();
	const bool bFromEnds = FMath::Abs(Push.X) > 0.7;
	const float Depth = FMath::Clamp((Speed - HarmlessSpeed) * (bFromEnds ? 0.021f : 0.014f), 1.5f, DeepestDent);
	const FVector Across = FVector::CrossProduct(FVector(0.0, 0.0, 1.0), Push).GetSafeNormal();
	const double Zone = 3.0 * Depth + 6.0;   // this far behind the dent the metal still moves
	const double Reach = 38.0 + 0.8 * Depth; // and this far beside it
	++NumCrashes;
	const FVector Seed(17.3 * NumCrashes, 5.1 * NumCrashes, 0.0);

	for (FDentedPart& Part : Parts)
	{
		for (int32 SectionIndex = 0; SectionIndex < Part.Sections.Num(); ++SectionIndex)
		{
			FDentedSection& Section = Part.Sections[SectionIndex];
			bool bMoved = false;
			for (int32 Index = 0; Index < Section.Positions.Num(); ++Index)
			{
				const FVector Now = Section.Positions[Index] + Part.Offset;
				const FVector FromPoint = Now - Point;
				const double Behind = FVector::DotProduct(FromPoint, Push);
				const double Beside = FMath::Max(0.0, FMath::Abs(FVector::DotProduct(FromPoint, Across)) - HalfWidth);
				const double Above = FMath::Max(0.0, FMath::Abs(FromPoint.Z) - 22.0);
				const double Squash = FMath::Clamp((Zone - Behind) / Zone, 0.0, 1.0);
				const double Share = Squash * FMath::Exp(-(Beside * Beside) / (Reach * Reach) - (Above * Above) / (55.0 * 55.0));
				if (Share < 0.02)
				{
					continue;
				}

				// Metal does not move evenly: it folds. Same place, same fold, so neighbouring parts stay together
				const FVector Rest = Section.RestPositions[Index] + Part.Offset;
				const double Folds = FMath::PerlinNoise3D(Rest * 0.075 + Seed);
				const double Small = FMath::PerlinNoise3D(Rest * 0.19 - Seed);
				const double Move = Depth * Share;
				const FVector Crumple = Across * (Small * 0.14) + FVector(0.0, 0.0, (bFromEnds && Rest.Z > 14.0 ? 0.30 : 0.10) * Folds + 0.06 * Small);
				const FVector Wanted = Now + Push * (Move * (1.0 + 0.45 * Folds)) + Crumple * Move;

				// Even fully crushed metal keeps its folds: the limit is not the same everywhere
				const double Folded = FMath::Clamp(0.78 + 0.45 * FMath::PerlinNoise3D(Rest * 0.085) + 0.2 * FMath::PerlinNoise3D(Rest * 0.2), 0.45, 1.0);
				const FVector Limit = GetLimits(Rest) * FVector(Folded, Folded, 1.0);
				const FVector Moved = Wanted - Rest;
				const FVector Allowed(
					FMath::Clamp(Moved.X, -Limit.X, Limit.X),
					FMath::Clamp(Moved.Y, -Limit.Y, Limit.Y),
					FMath::Clamp(Moved.Z, -Limit.Z, Limit.Z));
				Section.Positions[Index] = Section.RestPositions[Index] + Allowed;
				bMoved = true;
			}
			if (!bMoved)
			{
				continue;
			}

			// ---- Light: turn every normal as much as its faces have turned ----
			const FAutoModelSection& Source = Part.Model->Sections[SectionIndex];
			TArray<FVector> Before;
			TArray<FVector> After;
			Before.Init(FVector::ZeroVector, Section.Positions.Num());
			After.Init(FVector::ZeroVector, Section.Positions.Num());
			const int32* Triangle = Part.Model->Indices + Source.FirstIndex;
			for (int32 Corner = 0; Corner + 2 < Source.NumIndices; Corner += 3, Triangle += 3)
			{
				const FVector RestNormal = FVector::CrossProduct(
					Section.RestPositions[Triangle[1]] - Section.RestPositions[Triangle[0]],
					Section.RestPositions[Triangle[2]] - Section.RestPositions[Triangle[0]]);
				const FVector NewNormal = FVector::CrossProduct(
					Section.Positions[Triangle[1]] - Section.Positions[Triangle[0]],
					Section.Positions[Triangle[2]] - Section.Positions[Triangle[0]]);
				for (int32 Vertex = 0; Vertex < 3; ++Vertex)
				{
					Before[Triangle[Vertex]] += RestNormal;
					After[Triangle[Vertex]] += NewNormal;
				}
			}
			for (int32 Index = 0; Index < Section.Normals.Num(); ++Index)
			{
				const FVector& Rest = Section.RestNormals[Index];
				const double Side = FVector::DotProduct(Before[Index], Rest) < 0.0 ? -1.0 : 1.0;
				const FVector Changed = (Rest + (After[Index].GetSafeNormal() - Before[Index].GetSafeNormal()) * Side).GetSafeNormal();
				Section.Normals[Index] = Changed.IsNearlyZero() ? Rest : Changed;
			}
			Part.Mesh->UpdateMeshSection(SectionIndex, Section.Positions, Section.Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
		}
	}

	Amount = FMath::Min(1.f, Amount + 0.45f * Depth / DeepestDent);
	if (Push.X < -0.7)
	{
		EngineHurt = FMath::Min(1.f, EngineHurt + 0.55f * Depth / DeepestDent);
	}
	HurtWindows(Point, Push, Speed);
	return Depth;
}

void UCarDamageComponent::HurtWindows(const FVector& Point, const FVector& Inwards, float Speed)
{
	for (FCarWindow& Window : Windows)
	{
		if (Window.Section < 0 || Window.bGone)
		{
			continue;
		}
		// Windows on the side that was hit suffer most, the opposite one hardly
		const double Facing = FVector::DotProduct(FVector(Window.Middle.X, Window.Middle.Y * 2.0, 0.0).GetSafeNormal(), -Inwards);
		const double Distance = (Window.Middle - Point).Size();
		const float Share = static_cast<float>(FMath::Clamp(0.35 + 0.65 * Facing, 0.05, 1.0) * FMath::Clamp(1.35 - Distance / 260.0, 0.1, 1.0));
		Window.Hurt += FMath::Max(0.f, Speed - 260.f) / 900.f * Share;

		if (Window.Hurt >= 1.f)
		{
			BreakWindow(Window);
		}
		else if (Window.Hurt >= CrackedAt && !Window.bCracked)
		{
			Window.bCracked = true;
			CrackWindow(Window, Point);
		}
	}
}

void UCarDamageComponent::CrackWindow(const FCarWindow& Window, const FVector& Point)
{
	if (!Cracks)
	{
		// No picture: then at least milky
		AutoModels::Paint(BodyMesh, Window.Section, AutoModels::ToLinear(0x9fb0b6));
		return;
	}

	// Lay the picture on the window from the front (or from the side), its middle where the hit was nearest
	const bool bSideWindow = FMath::Abs(Window.Middle.Y) > 1.0;
	const double Reach = bSideWindow ? 30.0 : 38.0;
	const double Middle = bSideWindow
		? FMath::Clamp(Point.X, Window.Middle.X - Reach, Window.Middle.X + Reach)
		: FMath::Clamp(Point.Y, -Reach, Reach);
	const FDentedSection& Section = Parts[0].Sections[Window.Section];
	TArray<FVector2D> UVs;
	for (const FVector& Position : Section.RestPositions)
	{
		const double Across = (bSideWindow ? Position.X : Position.Y) - Middle;
		UVs.Add(FVector2D(0.5 + Across / 230.0, 0.5 - (Position.Z - Window.Middle.Z + 6.0) / 230.0));
	}
	BodyMesh->UpdateMeshSection(Window.Section, Section.Positions, Section.Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>());
	BodyMesh->SetMaterial(Window.Section, Cracks);
}

void UCarDamageComponent::BreakWindow(FCarWindow& Window)
{
	Window.bGone = true;
	BodyMesh->SetMeshSectionVisible(Window.Section, false);

	if (ACrashEffects* Effects = ACrashEffects::Get(GetWorld()))
	{
		const FTransform Car = GetOwner()->GetActorTransform();
		const FVector Out = Car.TransformVectorNoScale(FVector(Window.Middle.X, Window.Middle.Y * 2.0, 0.0).GetSafeNormal());
		const FVector Across = Car.TransformVectorNoScale(FVector(FMath::Abs(Window.Middle.Y) > 1.0 ? 1.0 : 0.0, FMath::Abs(Window.Middle.Y) > 1.0 ? 0.0 : 1.0, 0.0));
		for (const double Place : { -30.0, 0.0, 30.0 })
		{
			Effects->AddChips(Car.TransformPosition(Window.Middle) + Across * Place, Out * 0.6, GetOwner()->GetVelocity(), FLinearColor(0.35f, 0.5f, 0.52f), 16, 3.4f);
		}
	}
}
