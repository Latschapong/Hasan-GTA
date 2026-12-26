// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EdiDeals.generated.h"

class ACarWash;
class AHasanCar;
class AHasanCharacter;
class AMate;
class AMissions;

/** What Edi pays for a car, and why. All in francs. */
struct FEdiOffer
{
	int32 Francs = 0;
	/** What he takes off for dents and flat tyres, and for the tracker */
	int32 Dents = 0;
	int32 Tracker = 0;
	/** What he puts on top because it is on his list */
	int32 Wish = 0;
	/** Which line of the list, or INDEX_NONE */
	int32 WishIndex = INDEX_NONE;
};

/**
 * Cousin Edi buys cars, and never asks whose they are. He has a list of three that he can sell at once: for these he pays a good deal more.
 * Dents cost, trackers cost, and whoever brings five cars in one evening ruins the prices.
 */
UCLASS()
class AUTOMECHATRONIKER_API AEdiDeals : public AActor
{
	GENERATED_BODY()

public:
	AEdiDeals();

	virtual void Tick(float DeltaSeconds) override;

	static AEdiDeals* Put(ACarWash* Wash);
	static AEdiDeals* Find(const UWorld* World);

	/** The list, in his own words */
	FString GetList() const;
	/** Edi knows it changes, so this number does too: 0, 1, 2 ... */
	int32 GetListNumber() const { return Sold; }
	FEdiOffer MakeOffer(const AHasanCar& Car) const;
	/** Where to bring this car. False: he does not want it, for example because it is Hasan's own */
	bool WantsCar(const AHasanCar& Car, FVector& OutPlace) const;

	static constexpr int32 NumWishes = 3;

protected:
	virtual void BeginPlay() override;

private:
	/** The car that stands in front of him, or null */
	AHasanCar* FindCar() const;
	/** Is Hasan near enough to talk about it, on his own feet, and is nothing else going on? */
	bool CanTalk(const AHasanCharacter& Hasan) const;
	bool FitsWish(const AHasanCar& Car, int32 Wish) const;
	void NewWish(int32 Index);
	void UpdateEdi(const AHasanCharacter& Hasan, float DeltaSeconds);
	void ShowCar(AHasanCar* Car);
	void Sell(AHasanCar* Car, const FEdiOffer& Offer);
	FVector At(double X, double Y, double Z) const;

	TWeakObjectPtr<ACarWash> Wash;
	TWeakObjectPtr<AMissions> Missions;
	TWeakObjectPtr<AMate> Edi;
	/** Sold, but still in the picture */
	TWeakObjectPtr<AHasanCar> Bought;
	/** Seconds until he is back, after somebody has hurt him */
	float AwayTime = 0.f;
	bool bGreeted = false;
	bool bTold = false;
	int32 Topic = 0;

	/** Numbers in the table of all wishes */
	int32 Wishes[NumWishes] = { 0, 3, 6 };
	int32 Sold = 0;
	/** What he says next about televisions and the like */
	int32 GoodsLine = 0;
	/** Too many cars in a short time: every one lowers the price, and it recovers slowly */
	float Flood = 0.f;
};
