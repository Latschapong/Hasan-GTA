// Grand Theft Automechatroniker

#include "LootBag.h"
#include "AutoModel.h"
#include "AutoSave.h"
#include "GunStrap.h"
#include "HasanBodyComponent.h"
#include "HasanCharacter.h"
#include "HasanWallet.h"

#include "ModelData/LootBag.inl"

namespace
{
	/** With so many francs in it nothing more goes in, at least it does not look like it */
	constexpr float FullBagFrancs = 6000.f;
	/** Behind the lower back, on the standing model (cm) */
	const FVector BagPlace(-19.0, 0.0, 104.0);
	constexpr double BagHalf = 11.5;
}

ULootBagComponent::ULootBagComponent(const FObjectInitializer& Initializer)
	: Super(Initializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetVisibility(false);
}

void ULootBagComponent::BeginPlay()
{
	Super::BeginPlay();
	Hasan = Cast<AHasanCharacter>(GetOwner());
	if (!Hasan)
	{
		return;
	}
	AddTickPrerequisiteComponent(Hasan->Body);
	BuildBag(this);
	Strap = NewObject<UGunStrapComponent>(Hasan);
	Strap->SetupAttachment(Hasan->Body);
	Strap->RegisterComponent();
	Strap->SetVisibility(false);
	Strap->Prepare(*Hasan->Body);

	const TWeakObjectPtr<ULootBagComponent> Self(this);
	AutoSaves::AddPart(TEXT("Loot"),
		[Self](UAutoSaveGame& Game)
		{
			if (Self.IsValid())
			{
				Game.Numbers.Add(TEXT("Loot.Value"), Self->Value);
				Game.Numbers.Add(TEXT("Loot.Marked"), Self->MarkedValue);
				Game.Numbers.Add(TEXT("Cash.Marked"), Self->Hasan->Wallet->GetMarkedCash());
			}
		},
		[Self](const UAutoSaveGame& Game)
		{
			if (Self.IsValid())
			{
				Self->Clear();
				Self->Add(FMath::RoundToInt32(Game.Numbers.FindRef(TEXT("Loot.Value"))), FMath::RoundToInt32(Game.Numbers.FindRef(TEXT("Loot.Marked"))));
				Self->Hasan->Wallet->SetMarkedCash(FMath::RoundToInt32(Game.Numbers.FindRef(TEXT("Cash.Marked"))));
			}
		});
}

void ULootBagComponent::Add(int32 Francs, int32 Marked)
{
	Value = FMath::Max(0, Value + Francs);
	MarkedValue = FMath::Clamp(MarkedValue + Marked, 0, Value);
}

void ULootBagComponent::Clear()
{
	Value = 0;
	MarkedValue = 0;
}

float ULootBagComponent::GetFill() const
{
	return Value > 0 ? FMath::Sqrt(FMath::Clamp(Value / FullBagFrancs, 0.02f, 1.f)) : 0.f;
}

void ULootBagComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Hasan || !Strap)
	{
		return;
	}
	const UHasanBodyComponent& Body = *Hasan->Body;
	// In the car it lies on the back seat
	const bool bShow = Value > 0 && Body.IsVisible() && !Body.IsSitting();
	if (IsVisible() != bShow)
	{
		SetVisibility(bShow);
		Strap->SetVisibility(bShow);
	}
	if (!bShow)
	{
		return;
	}
	// ---- It swings: a soft spring that he pulls along ----
	const FVector Velocity = Hasan->GetVelocity();
	const float Step = FMath::Min(DeltaTime, 0.05f);
	const FVector Pull = Hasan->GetActorQuat().UnrotateVector(Velocity - LastVelocity) * -0.35;
	LastVelocity = Velocity;
	SwingSpeed += Pull - (Swing * 90.0 + SwingSpeed * 9.0) * Step;
	Swing = (Swing + SwingSpeed * Step).GetClampedToMaxSize(4.0);

	const float Fill = GetFill();
	const FVector Thick(0.55 + 0.6 * Fill, 0.92 + 0.1 * Fill, 0.82 + 0.25 * Fill);
	const FTransform& Chest = Body.GetChestMove();
	const FQuat Turned = Chest.GetRotation() * FRotator(-6.0, 0.0, -14.0).Quaternion();
	const FVector Place = Chest.TransformPosition(BagPlace - FVector(BagHalf * Thick.X + Body.GetBackLoad(), 0.0, 0.0)) + FVector(FMath::Min(0.0, Swing.X), Swing.Y, 0.4 * Swing.Z);
	SetRelativeLocationAndRotation(Place, Turned);
	SetRelativeScale3D(Thick);
	Strap->Follow(Body, Place + Turned.RotateVector(FVector(2.0, -25.0, 9.0)), Place + Turned.RotateVector(FVector(2.0, 25.0, 5.0)));
}

void ULootBagComponent::BuildBag(UProceduralMeshComponent* Target)
{
	AutoModels::Build(Target, AutoData_LootBag::Model);
}
