// Grand Theft Automechatroniker

#include "StreetProp.h"
#include "AutoModel.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

AStreetProp::AStreetProp()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	RootComponent = Mesh;
}

AStreetProp* AStreetProp::Put(UWorld* World, const FAutoModel& Model, const FTransform& Place, const FVector& Block)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStreetProp* Prop = World ? World->SpawnActor<AStreetProp>(AStreetProp::StaticClass(), Place.GetLocation(), Place.Rotator(), Params) : nullptr;
	if (!Prop)
	{
		return nullptr;
	}
	AutoModels::Build(Prop->Mesh, Model);
	if (!Block.IsZero())
	{
		UBoxComponent* Box = NewObject<UBoxComponent>(Prop);
		Box->SetupAttachment(Prop->Mesh);
		Box->SetRelativeLocation(FVector(0.0, 0.0, Block.Z));
		Box->SetBoxExtent(Block);
		Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Box->SetCanEverAffectNavigation(false);
		Box->RegisterComponent();
	}
	return Prop;
}

void AStreetProp::Show(bool bVisible)
{
	Mesh->SetVisibility(bVisible);
}

void AStreetProp::MoveTo(const FTransform& Place)
{
	SetActorLocationAndRotation(Place.GetLocation(), Place.GetRotation());
}
