// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ListMenu.h"
#include "CashMachine.generated.h"

class AHasanCharacter;
class UBoxComponent;
class UProceduralMeshComponent;

/** Pays out, takes money in, and has an opinion about it. What is on the account cannot be lost or stolen, but the bank asks where so much of it comes from. */
UCLASS()
class AUTOMECHATRONIKER_API ACashMachine : public AActor
{
	GENERATED_BODY()

public:
	ACashMachine();

	virtual void Tick(float DeltaSeconds) override;

	/** Ground: below the middle of its front. Yaw: where the screen looks. Needs 1.3 x 1 m behind that */
	static ACashMachine* Put(UWorld* World, const FVector& Ground, float Yaw);

	/** Where the customer stands, on the ground */
	FVector GetCustomerPlace() const { return GetActorTransform().TransformPosition(FVector(48.0, 0.0, 0.0)); }
	bool IsOpen() const { return bOpen; }

private:
	bool IsHere(const AHasanCharacter& Hasan) const;
	void Open(AHasanCharacter& Hasan);
	void Close(AHasanCharacter& Hasan);
	void Describe(const AHasanCharacter& Hasan);
	void Confirm(AHasanCharacter& Hasan);

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Machine;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UBoxComponent> Wall;

	FListMenu Menu;
	bool bOpen = false;
	TWeakObjectPtr<AHasanCharacter> Customer;
	/** What it says after the last button, or null */
	const TCHAR* Answer = nullptr;
};
