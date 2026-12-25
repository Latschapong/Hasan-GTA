// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "ListMenu.h"
#include "ShopHouse.h"
#include "Bank.generated.h"

class AHasanCharacter;
class AMate;
class UBoxComponent;
class UPointLightComponent;
class UProceduralMeshComponent;

/**
 * The bank. At the counter he can pay in his notes, take some out, or get a small loan with large interest.
 * Whoever points a gun at somebody here gets a bag from the till, and after that the vault: the time lock takes a while and calls the police, a bomb is
 * faster and burns part of the money. The guard is paid badly, and decides by himself whether that is worth it.
 * At night it is closed and nobody is there. Then it takes one bomb for the door and one for the vault.
 */
UCLASS()
class AUTOMECHATRONIKER_API ABank : public AShopHouse
{
	GENERATED_BODY()

public:
	ABank();

	/** Needs a flat place of 11.6 x 12.8 m. Yaw: where the door looks */
	static ABank* Put(UWorld* World, const FVector& Ground, float Yaw);

	/** Something explodes. The vault opens if it is near enough, and so does the glass door */
	void TakeBlast(const FVector& Location, float Power);

	enum class ERaid : uint8
	{
		/** A normal day */
		None,
		HandsUp,
		/** Puts the notes from the till into the bag */
		Fills,
		/** The bag is on the counter */
		Ready,
		/** They have done what he wanted, and hope that he goes */
		Over
	};
	ERaid GetRaid() const { return Raid; }
	bool IsVaultOpen() const { return bVaultOpen; }
	bool IsOpenNow() const;

protected:
	virtual void BeginPlay() override;
	virtual void Live(AHasanCharacter& Hasan, float DeltaSeconds) override;
	virtual bool IsDoorFree(const AHasanCharacter& Hasan) const override;
	virtual void Greet() override;

private:
	enum class EGuard : uint8
	{
		Watches,
		/** 24 francs an hour are not enough for this */
		GivesUp,
		Fights
	};

	void Reopen();
	void UpdateStaff(const AHasanCharacter& Hasan, float DeltaSeconds);
	void SendHome();
	void SetRaid(ERaid NewRaid);
	void StartRaid(const AHasanCharacter& Hasan, bool bShot);
	void UpdateRaid(AHasanCharacter& Hasan, float DeltaSeconds);
	void UpdateGuard(const AHasanCharacter& Hasan, float DeltaSeconds);
	void UpdateAlarm(const AHasanCharacter& Hasan, float DeltaSeconds);
	void UpdateVault(float DeltaSeconds);
	void UpdateGrab(AHasanCharacter& Hasan, float DeltaSeconds);
	/** Seconds until the police know about it. bLoud: everybody hears it */
	void CallPolice(float Seconds, bool bLoud);
	void OpenVault(float Burnt);
	/** The trolley beside him that is not empty yet, or -1 */
	int32 FindPile(const FVector& Local) const;
	bool IsBehindCounter(const FVector& Local) const;

	FString FindHint(const AHasanCharacter& Hasan) const;
	bool Use(AHasanCharacter& Hasan);

	void OpenList(AHasanCharacter& Hasan);
	void DescribeList(const AHasanCharacter& Hasan);
	void Choose(AHasanCharacter& Hasan);

	static constexpr int32 NumPiles = 4;

	/** Everything that swings with the door of the vault */
	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> VaultDoor;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> VaultWheel;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> Piles[NumPiles];

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UProceduralMeshComponent> BagOnCounter;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPointLightComponent> StaffLamp;

	UPROPERTY(VisibleAnywhere, Category = "Look")
	TObjectPtr<UPointLightComponent> VaultLamp;

	/** In the round hole while it is closed */
	UPROPERTY(Transient)
	TObjectPtr<UBoxComponent> VaultWall;

	/** The open door in front of the wall */
	UPROPERTY(Transient)
	TObjectPtr<UBoxComponent> OpenDoorWall;

	TWeakObjectPtr<AMate> Guard;
	TArray<TWeakObjectPtr<AMate>> Customers;

	ERaid Raid = ERaid::None;
	float RaidTime = 0.f;
	/** The hand of the teller finds the button below the counter if nobody looks */
	bool bBrave = false;
	float Filled = 0.f;
	float HurryTime = 0.f;
	float FearNow = 0.f;
	float SinceAimed = 0.f;
	/** Seconds that he has walked around here with a gun in his hand, or behind the counter */
	float SuspectTime = 0.f;
	int32 LastSlot = 0;
	int32 LastAmmo = 0;
	/** Of everybody here together */
	float StaffHealth = 0.f;
	int32 TillFrancs = 0;
	int32 TillMarked = 0;

	EGuard GuardMood = EGuard::Watches;
	float GuardTime = 0.f;
	float ShotPause = 0.f;

	/** Below 0 = nobody has called them */
	float CallTime = -1.f;
	/** They come once, not again and again */
	bool bCalled = false;
	float RingTime = 0.f;
	float RingPause = 0.f;
	/** Until everything is new again (s) */
	float ClosedTime = 0.f;
	bool bDoorBroken = false;

	/** Seconds that the time lock still needs, below 0 = nobody has asked it */
	float TimeLock = -1.f;
	bool bVaultOpen = false;
	float VaultSwing = 0.f;
	int32 PileFrancs[NumPiles] = {};
	int32 Grabbing = -1;
	float GrabTime = 0.f;

	FListMenu Menu;
	bool bListOpen = false;
};
