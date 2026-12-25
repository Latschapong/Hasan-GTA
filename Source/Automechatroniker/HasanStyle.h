// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HasanLook.h"
#include "ListMenu.h"
#include "HasanStyle.generated.h"

class ACameraActor;
class AHasanCharacter;

enum class EStyleRoom : uint8
{
	/** In front of his own clothes line, with a razor */
	Home,
	Shop,
	Barber
};

/**
 * What Hasan wears and how his hair looks, what he owns, and the mirror in front of which he changes it: up and down for the piece, left and right for
 * the next one, and he has it on at once. Only what has been paid stays on. His beard grows by itself: after a few days everybody can see it.
 */
UCLASS()
class AUTOMECHATRONIKER_API UHasanStyleComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHasanStyleComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** What he really wears, with the beard as long as it is by now */
	FHasanLook GetLook() const;
	void Wear(EWear Kind, int32 Index);
	bool IsOwned(EWear Kind, int32 Index) const { return (Owned[static_cast<int32>(Kind)] >> Index & 1) != 0; }
	void Give(EWear Kind, int32 Index) { Owned[static_cast<int32>(Kind)] |= 1 << Index; }
	/** Something else about him has changed: his belly */
	void Refresh() { Show(); }
	/** Days since somebody has last touched his beard */
	float GetBeardDays() const { return BeardDays; }

	/** He stands (or sits) here and looks at the mirror, which hangs so far in front of him (cm) */
	void Open(EStyleRoom NewRoom, const FVector& Ground, float Yaw, float Mirror, const TCHAR* Title);
	void Close();
	/** Afterwards he stands there, because where he is now is a chair. Counts until he closes it */
	void LeaveTo(const FVector& Ground, float Yaw);
	bool IsOpen() const { return bOpen; }
	/** What somebody beside the mirror says. Stays for a few seconds */
	void SetSaid(const TCHAR* Words);
	/** What he has paid since he has opened it */
	int32 GetPaid() const { return Paid; }
	/** Goes up with everything that he has bought: somebody can say something about it */
	int32 GetNumBought() const { return NumBought; }

protected:
	virtual void BeginPlay() override;

private:
	/** 0 = shaved, 3 = a forest. Nobody can glue on more than there is */
	static int32 GetHairiness(int32 Beard);
	/** May he have that at all, here and now? */
	bool IsPossible(EWear Kind, int32 Index) const;
	/** In this room: is it something to choose from? */
	bool IsOffered(EWear Kind, int32 Index) const;
	int32 GetPrice(EWear Kind, int32 Index) const;
	void StepRow(int32 Way);
	void StepItem(int32 Way);
	void Confirm();
	void Describe();
	/** Puts on what the list shows now */
	void Show();
	void UpdateCamera(float DeltaTime);
	void TellMama();

	UPROPERTY(Transient)
	TObjectPtr<AHasanCharacter> Hasan;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;

	FHasanLook Worn;
	/** One bit for each thing */
	int32 Owned[static_cast<int32>(EWear::Num)] = {};
	float BeardDays = 0.f;
	double LastHour = -1.0;
	/** The beard that is on the model */
	int32 ShownBeard = 0;

	bool bOpen = false;
	EStyleRoom Room = EStyleRoom::Home;
	FListMenu Menu;
	TArray<EWear> Kinds;
	/** The one that he tries on in the chosen row */
	int32 Tried = 0;
	FHasanLook Before;
	FVector Stand = FVector::ZeroVector;
	float StandYaw = 0.f;
	float MirrorFar = 0.f;
	float OpenTime = 0.f;
	float SaidTime = 0.f;
	bool bLeaves = false;
	FVector LeaveGround = FVector::ZeroVector;
	float LeaveYaw = 0.f;
	/** What the camera looks at: height, and the size of the picture (degrees) */
	float LookHeight = 100.f;
	float LookLens = 40.f;
	int32 Paid = 0;
	int32 NumBought = 0;
};
