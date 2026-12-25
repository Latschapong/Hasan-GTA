// Grand Theft Automechatroniker

#include "LoosePart.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
	/** Seconds until it is gone, and how many may lie around */
	constexpr float LoosePartLife = 45.f;
	constexpr int32 MaxLooseParts = 44;
}

ALoosePart::ALoosePart()
{
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetCollisionProfileName(TEXT("PhysicsActor"));
	// Light plastic and sheet metal: cars drive over it, cameras and wheels do not notice it
	Box->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Box->SetLinearDamping(0.25f);
	Box->SetAngularDamping(0.7f);
	Box->SetCanEverAffectNavigation(false);
	RootComponent = Box;

	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Box);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
}

void ALoosePart::BreakOff(UProceduralMeshComponent* Source, const FVector& Velocity, const FVector& Spin, double Thinnest)
{
	UWorld* World = Source ? Source->GetWorld() : nullptr;
	if (!World || !Source->IsVisible())
	{
		return;
	}
	Source->SetVisibility(false, /*bPropagateToChildren*/ true); // the bullet holes in it too

	// The oldest one makes room
	TArray<ALoosePart*> Others;
	for (TActorIterator<ALoosePart> It(World); It; ++It)
	{
		Others.Add(*It);
	}
	if (Others.Num() >= MaxLooseParts)
	{
		Others[0]->Destroy();
	}

	FVector Low(UE_BIG_NUMBER, UE_BIG_NUMBER, UE_BIG_NUMBER);
	FVector High(-UE_BIG_NUMBER, -UE_BIG_NUMBER, -UE_BIG_NUMBER);
	for (int32 Index = 0; Index < Source->GetNumSections(); ++Index)
	{
		for (const FProcMeshVertex& Vertex : Source->GetProcMeshSection(Index)->ProcVertexBuffer)
		{
			Low = FVector(FMath::Min(Low.X, Vertex.Position.X), FMath::Min(Low.Y, Vertex.Position.Y), FMath::Min(Low.Z, Vertex.Position.Z));
			High = FVector(FMath::Max(High.X, Vertex.Position.X), FMath::Max(High.Y, Vertex.Position.Y), FMath::Max(High.Z, Vertex.Position.Z));
		}
	}
	const FVector Middle = (Low + High) * 0.5;
	const FTransform& Place = Source->GetComponentTransform();

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ALoosePart* Part = World->SpawnActor<ALoosePart>(ALoosePart::StaticClass(), Place.TransformPosition(Middle), Source->GetComponentRotation(), Params);
	if (!Part)
	{
		return;
	}

	for (int32 Index = 0; Index < Source->GetNumSections(); ++Index)
	{
		Part->Mesh->SetProcMeshSection(Index, *Source->GetProcMeshSection(Index));
		Part->Mesh->SetMaterial(Index, Source->GetMaterial(Index));
	}
	Part->Mesh->SetRelativeLocation(-Middle);

	// A bit smaller than the part: thin ends may dip into the road
	const FVector Half = (High - Low) * 0.5;
	Part->Box->SetBoxExtent(FVector(FMath::Max(Thinnest, Half.X * 0.8), FMath::Max(Thinnest, Half.Y * 0.85), FMath::Clamp(Half.Z * 0.75, Thinnest, Half.X > 40.0 ? 5.0 : 30.0))); // a folded bonnet must not stand on its edge
	Part->Box->SetSimulatePhysics(true);
	Part->Box->SetMassOverrideInKg(NAME_None, 12.f, true);
	Part->Box->SetPhysicsLinearVelocity(Velocity);
	Part->Box->SetPhysicsAngularVelocityInRadians(Spin);
	Part->SetLifeSpan(LoosePartLife);
}
