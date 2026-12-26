// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Mission.h"

class ACarWash;
class AMate;
class ATiefgarage;
class UProceduralMeshComponent;

/**
 * "Tiefgarage Nachtschicht": Hasan and Kevin take the wheels and the exhaust tip from a white Goeppel R in the garage where Hasan lives.
 * Quietly, and nobody notices. Or loudly: then Frau Hufschmid phones the police, and later she comes with the rifle of her late husband.
 */
class FMissionNightShift : public FMission
{
public:
	virtual const TCHAR* GetName() const override { return TEXT("NightShift"); }
	virtual const TCHAR* GetTitle() const override { return TEXT("Tiefgarage Nachtschicht"); }
	virtual int32 GetNumParts() const override { return NumParts; }
	virtual bool FindStart(UWorld& World, FVector& OutPlace) const override;
	virtual void Enter(int32 Part, bool bFresh) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void HearBang(const FVector& Place) override;
	virtual void CleanUp(bool bPassed) override;

private:
	enum EPart : int32
	{
		/** The plan, and the way to number 14 */
		TheWay,
		/** Four wheels and an exhaust tip */
		TheWheels,
		/** Away from the police */
		TheEscape,
		/** To Edi */
		TheMoney,
		NumParts
	};

	enum class EGrinder : uint8
	{
		NotYet,
		/** Kevin walks there with it */
		Coming,
		/** Has started it. One can still take it away from him */
		Starting,
		/** Hasan has it now */
		Taken,
		Done
	};

	// ---- Parts of Goeppel R: 0 to 3 its wheels, 4 the exhaust tip ----
	static constexpr int32 NumPieces = 5;
	static constexpr int32 Tip = 4;

	void MakeCourtesyCar(const FVector& Ground, float Yaw);
	void MakeTarget(int32 PiecesGone);
	AMate* MakeMate(int32 Kind, ESpeaker Who, const FVector& Ground, float Yaw, int32 Gun = 0);
	/** Kevin is there and well */
	void NeedKevin(const FVector& Ground, float Yaw);
	void Remove(TWeakObjectPtr<AMate>& Somebody);
	void ForgetHer();
	void MakeAway(TWeakObjectPtr<AHasanCar>& Car);

	void PlayTheWay();
	void PlayThePhone();
	void PlayTheEscape();
	void PlayTheMoney();

	void TickTheWay(float DeltaSeconds);
	void TickTheWheels(float DeltaSeconds);
	void TickTheEscape(float DeltaSeconds);
	void TickTheMoney(float DeltaSeconds);
	/** Returns false if the mission is over because of something that happened to them */
	bool CheckEverybody(float DeltaSeconds);
	void Unscrew(float DeltaSeconds);
	void TakeOff(int32 Piece);
	/** Kevin brings the wheels to the car. */
	void UpdateKevinsWork(float DeltaSeconds);
	void AddNoise(float Amount);
	/** What the two talk about in the car, and what comes in between */
	void RideAlong(float DeltaSeconds);
	/** Both sit in the courtesy car */
	bool IsOnTheWay() const;
	FString GetWorkHint(const AHasanCharacter& Hasan) const;
	bool UseWork(AHasanCharacter& Hasan);

	/** Where one stands to work on it, on the ground */
	FVector GetWorkPlace(int32 Piece) const;
	/** Where the piece is */
	FVector GetPiecePlace(int32 Piece) const;
	int32 FindPieceHere(const AHasanCharacter& Hasan) const;
	int32 CountGone() const;
	TArray<FVector> MakeWay(const FVector& From, const FVector& To) const;
	/** In front of the garage of Herr Buenzli: like the start place, but on the ground */
	FTransform GetYard() const;

	int32 NowPart = TheWay;
	TWeakObjectPtr<ATiefgarage> Hall;
	TWeakObjectPtr<ACarWash> Wash;
	TWeakObjectPtr<AHasanCar> Courtesy;
	TWeakObjectPtr<AHasanCar> Target;
	TWeakObjectPtr<AHasanCar> Patrol;
	TWeakObjectPtr<AMate> Kevin;
	TWeakObjectPtr<AMate> Boss;
	TWeakObjectPtr<AMate> Neighbour;
	TWeakObjectPtr<AMate> Braendli;
	TWeakObjectPtr<AMate> Cousin;

	float Progress[NumPieces] = {};
	bool bGone[NumPieces] = {};
	/** The wheels on the floor, waiting for Kevin */
	TWeakObjectPtr<UProceduralMeshComponent> OnFloor[Tip];
	TArray<int32> ToFetch;
	int32 Fetching = -1;
	bool bFetched = false;
	int32 InTrunk = 0;
	EGrinder Grinder = EGrinder::NotYet;
	float GrinderTime = 0.f;
	int32 WorksOn = -1;
	float NutPause = 0.f;
	/** Seconds until the nut squeaks, and how long it does that already (below 0 = it does not) */
	float SqueakPause = 2.f;
	float SqueakTime = -1.f;
	bool bSqueaked = false;
	float Noise = 0.f;
	/** Frau Hufschmid has phoned */
	bool bLoud = false;
	float PoliceIn = -1.f;
	bool bLitBefore = false;

	/** Until Kevin is lost, until he says something about standing still, and until she shoots again */
	float KevinAway = 0.f;
	float StandingStill = 0.f;
	float ShotPause = 0.f;
	float PartTime = 0.f;
	int32 TalkStep = 0;
	int32 Pay = 400;
	bool bThrown = false;
	int32 ShotsDone = 0;
};
