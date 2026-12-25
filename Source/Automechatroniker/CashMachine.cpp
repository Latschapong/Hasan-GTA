// Grand Theft Automechatroniker

#include "CashMachine.h"
#include "AutoModel.h"
#include "GunSounds.h"
#include "HasanCharacter.h"
#include "HasanWallet.h"
#include "HasanWeapons.h"
#include "Mission.h"
#include "UsePlace.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

#include "ModelData/CashMachine.inl"

namespace
{
	enum EBankRow : int32
	{
		BankAllIn,
		BankHundredIn,
		BankHundredOut,
		BankFiveHundredOut,
		BankFines,
		NumBankRows
	};
}

ACashMachine::ACashMachine()
{
	PrimaryActorTick.bCanEverTick = true;
	Machine = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Machine"));
	RootComponent = Machine;
	Machine->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Wall = CreateDefaultSubobject<UBoxComponent>(TEXT("Wall"));
	Wall->SetupAttachment(RootComponent);
	Wall->SetRelativeLocation(FVector(-44.0, 0.0, 120.0));
	Wall->InitBoxExtent(FVector(44.0, 60.0, 120.0));
	Wall->SetCollisionProfileName(TEXT("BlockAll"));
}

ACashMachine* ACashMachine::Put(UWorld* World, const FVector& Ground, float Yaw)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACashMachine* Bank = World->SpawnActor<ACashMachine>(ACashMachine::StaticClass(), Ground, FRotator(0.0, Yaw, 0.0), Params);
	if (Bank)
	{
		AutoModels::Build(Bank->Machine, AutoData_CashMachine::Model);
		const TWeakObjectPtr<ACashMachine> Self(Bank);
		FUsePlace Keys;
		Keys.Owner = Bank;
		Keys.GetHint = [Self](const AHasanCharacter& Hasan) { return Self.IsValid() && Self->IsHere(Hasan) ? FString(TEXT("E / D-pad right: put the card in")) : FString(); };
		Keys.Use = [Self](AHasanCharacter& Hasan)
		{
			const bool bHere = Self.IsValid() && Self->IsHere(Hasan);
			if (bHere)
			{
				Self->Open(Hasan);
			}
			return bHere;
		};
		UsePlaces::Add(Keys);
	}
	return Bank;
}

bool ACashMachine::IsHere(const AHasanCharacter& Hasan) const
{
	const AMissions* Story = AMissions::Find(GetWorld());
	const FVector Local = GetActorTransform().InverseTransformPosition(Hasan.GetActorLocation());
	return !bOpen && !(Story && Story->IsInScene()) && Hasan.GetDownTime() < 0.f && Local.X > 0.0 && Local.X < 115.0 && FMath::Abs(Local.Y) < 65.0 && Local.Z > 0.0 && Local.Z < 180.0;
}

void ACashMachine::Open(AHasanCharacter& Hasan)
{
	bOpen = true;
	Customer = &Hasan;
	Answer = nullptr;
	Menu.Row = 0;
	Menu.Title = TEXT("Tsürcher Bank");
	Menu.Keys = TEXT("Enter / A: do it      Backspace / B: take the card");
	Hasan.Freeze(true);
	Describe(Hasan);
	FListMenu::Show(this, &Menu);
	UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Click, GetActorLocation(), 0.4f);
}

void ACashMachine::Close(AHasanCharacter& Hasan)
{
	bOpen = false;
	FListMenu::Show(nullptr, nullptr);
	if (Hasan.GetDownTime() < 0.f)
	{
		Hasan.Freeze(false);
	}
}

void ACashMachine::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AHasanCharacter* Hasan = bOpen ? Customer.Get() : nullptr;
	if (!Hasan)
	{
		return;
	}
	switch (const EListKey Key = FListMenu::ReadKeyOrLeave(*Hasan))
	{
	case EListKey::Back:
		Close(*Hasan);
		break;
	case EListKey::Ok:
		Confirm(*Hasan);
		break;
	case EListKey::Up:
	case EListKey::Down:
		Menu.Step(Key == EListKey::Up ? -1 : 1);
		Answer = nullptr;
		UHasanWeaponsComponent::PlayAt(GetWorld(), EGunSound::Beep, GetActorLocation(), 0.2f);
		Describe(*Hasan);
		break;
	default:
		break;
	}
}

void ACashMachine::Describe(const AHasanCharacter& Hasan)
{
	const UHasanWalletComponent& Wallet = *Hasan.Wallet;
	const TCHAR* const Names[NumBankRows] = { TEXT("Pay everything in"), TEXT("Pay CHF 100 in"), TEXT("Take CHF 100 out"), TEXT("Take CHF 500 out"), TEXT("Pay the open fines") };
	const int32 Francs[NumBankRows] = { Wallet.GetCash(), 100, 100, 500, Wallet.GetUnpaid() };
	const TCHAR* const Texts[NumBankRows] = {
		TEXT("On the account nobody can steal it. Except for the fees."), TEXT("A small step for the bank, a large one for Hasan."), TEXT("Your own money. The machine is sad about it all the same."),
		TEXT("Are you sure? The machine asks because your mother has asked it to."), TEXT("The state says thank you. No, it does not.") };
	Menu.Purse = FString::Printf(TEXT("Account %s"), *UHasanWalletComponent::ToText(Wallet.GetAccount()));
	Menu.Rows.Reset();
	for (int32 Index = 0; Index < NumBankRows; ++Index)
	{
		const int32 There = Index <= BankHundredIn ? Wallet.GetCash() : Index <= BankFiveHundredOut ? Wallet.GetAccount() : Wallet.GetCash() + Wallet.GetAccount();
		FListRow Line;
		Line.Name = Names[Index];
		Line.State = UHasanWalletComponent::ToText(Francs[Index]);
		Line.Look = Francs[Index] == 0 ? EListLook::Grey : There < Francs[Index] ? EListLook::Red : EListLook::Normal;
		Menu.Rows.Add(Line);
	}
	Menu.Text = Answer ? Answer : Texts[Menu.Row];
}

void ACashMachine::Confirm(AHasanCharacter& Hasan)
{
	UHasanWalletComponent& Wallet = *Hasan.Wallet;
	bool bDone = false;
	switch (Menu.Row)
	{
	case BankAllIn:
		bDone = Wallet.PayIn(Wallet.GetCash());
		break;
	case BankHundredIn:
		bDone = Wallet.PayIn(100);
		break;
	case BankHundredOut:
		bDone = Wallet.Withdraw(100);
		break;
	case BankFiveHundredOut:
		bDone = Wallet.Withdraw(500);
		break;
	default:
		bDone = Wallet.GetUnpaid() > 0;
		Wallet.PayFines();
		break;
	}
	Answer = bDone ? TEXT("Brrrrt. Thank you. Would you like a pillar 3a with it?") : TEXT("Not possible. The machine makes a sound that everybody in the street understands.");
	UHasanWeaponsComponent::PlayAt(GetWorld(), bDone ? EGunSound::Pump : EGunSound::Buzz, GetActorLocation(), 0.45f);
	Describe(Hasan);
}
