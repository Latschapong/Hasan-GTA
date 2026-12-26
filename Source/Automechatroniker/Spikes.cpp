// Grand Theft Automechatroniker

#include "Spikes.h"
#include "AutoModel.h"
#include "HasanCar.h"
#include "PoliceCar.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"

namespace
{
	/** Half of the strip: along the road and across it (cm) */
	constexpr double SpikesHalfDeep = 16.0;
	constexpr double SpikesHalfWide = 290.0;
}

ASpikes::ASpikes()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

ASpikes* ASpikes::Lay(UWorld* World, const FVector& Middle, float Yaw)
{
	ASpikes* Strip = World ? World->SpawnActor<ASpikes>(ASpikes::StaticClass(), Middle, FRotator(0.f, Yaw, 0.f), FActorSpawnParameters()) : nullptr;
	if (Strip)
	{
		Strip->Build();
	}
	return Strip;
}

void ASpikes::Build()
{
	// Section 0: the black mats with gaps in between. Section 1: the nails
	TArray<FVector> Positions[2];
	TArray<FVector> Normals[2];
	TArray<int32> Triangles[2];
	const auto AddSide = [&](int32 Section, const FVector& A, const FVector& B, const FVector& C, const FVector& Out)
	{
		const int32 First = Positions[Section].Num();
		const bool bTurn = FVector::DotProduct(FVector::CrossProduct(C - A, B - A), Out) < 0.0;
		Positions[Section].Append({ A, bTurn ? C : B, bTurn ? B : C });
		Normals[Section].Append({ Out, Out, Out });
		Triangles[Section].Append({ First, First + 1, First + 2 });
	};
	constexpr int32 Mats = 20;
	const double Wide = 2.0 * SpikesHalfWide / Mats;
	for (int32 Mat = 0; Mat < Mats; ++Mat)
	{
		const double Middle = -SpikesHalfWide + (Mat + 0.5) * Wide;
		const double Half = 0.5 * Wide - 1.6;
		constexpr double High = 2.2;
		const FVector Top[4] = { FVector(-SpikesHalfDeep, Middle - Half, High), FVector(SpikesHalfDeep, Middle - Half, High), FVector(SpikesHalfDeep, Middle + Half, High), FVector(-SpikesHalfDeep, Middle + Half, High) };
		const FVector Down(0.0, 0.0, -High);
		AddSide(0, Top[0], Top[1], Top[2], FVector(0.0, 0.0, 1.0));
		AddSide(0, Top[0], Top[2], Top[3], FVector(0.0, 0.0, 1.0));
		for (int32 Side = 0; Side < 4; ++Side)
		{
			const FVector& From = Top[Side];
			const FVector& To = Top[(Side + 1) % 4];
			const FVector Out = ((From + To) * 0.5 - FVector(0.0, Middle, High)).GetSafeNormal();
			AddSide(0, From, To, To + Down, Out);
			AddSide(0, From, To + Down, From + Down, Out);
		}
		for (int32 Nail = 0; Nail < 6; ++Nail)
		{
			const FVector Foot((Nail % 3 - 1) * 10.0 + (Nail / 3) * 4.0 - 2.0, Middle + (Nail / 3 == 0 ? -0.5 : 0.5) * Half, High);
			const FVector Tip = Foot + FVector(0.0, 0.0, 5.5);
			for (int32 Corner = 0; Corner < 3; ++Corner)
			{
				const FVector A = Foot + FRotator(0.0, 120.0 * Corner, 0.0).Vector() * 0.75;
				const FVector B = Foot + FRotator(0.0, 120.0 * (Corner + 1), 0.0).Vector() * 0.75;
				AddSide(1, A, B, Tip, FRotator(0.0, 120.0 * Corner + 60.0, 0.0).Vector());
			}
		}
	}
	const FLinearColor Colors[2] = { FLinearColor(0.018f, 0.018f, 0.02f), FLinearColor(0.45f, 0.46f, 0.48f) };
	for (int32 Section = 0; Section < 2; ++Section)
	{
		Mesh->CreateMeshSection(Section, Positions[Section], Triangles[Section], Normals[Section], TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
		AutoModels::Paint(Mesh, Section, Colors[Section]);
	}
	Mesh->SetRelativeScale3D(FVector(1.0, 0.05, 1.0));
}

void ASpikes::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (Unrolled < 1.f)
	{
		Unrolled = FMath::Min(1.f, Unrolled + DeltaSeconds / 0.7f);
		Mesh->SetRelativeScale3D(FVector(1.0, FMath::Max(0.05f, FMath::SmoothStep(0.f, 1.f, Unrolled)), 1.0));
	}
	for (TActorIterator<AHasanCar> It(GetWorld()); It; ++It)
	{
		AHasanCar* Car = *It;
		const FVector Local = GetActorTransform().InverseTransformPositionNoScale(Car->GetActorLocation());
		// The patrols know where it lies and lift it for a moment
		if ((Car->HasTrafficDriver() && UPoliceCarComponent::Of(Car)) || FMath::Abs(Local.X) > 700.0 || FMath::Abs(Local.Y) > 700.0 || FMath::Abs(Local.Z) > 200.0)
		{
			continue;
		}
		// A fast wheel jumps over the strip from one picture to the next: look at the whole way
		const FVector Way = GetActorTransform().InverseTransformVectorNoScale(Car->GetVelocity()) * DeltaSeconds;
		for (int32 Wheel = 0; Wheel < 4; ++Wheel)
		{
			const FVector Hub = GetActorTransform().InverseTransformPositionNoScale(Car->WheelHubs[Wheel]->GetComponentLocation());
			const double Low = FMath::Min(Hub.X, Hub.X - Way.X) - SpikesHalfDeep;
			const double High = FMath::Max(Hub.X, Hub.X - Way.X) + SpikesHalfDeep;
			if (Low < 0.0 && High > 0.0 && FMath::Abs(Hub.Y) < SpikesHalfWide * Unrolled && Hub.Z < 48.0 && Car->GetFlat(Wheel) <= 0.f)
			{
				Car->BurstTyre(Wheel);
			}
		}
	}
}
