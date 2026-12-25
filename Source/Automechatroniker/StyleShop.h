// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "ShopHouse.h"
#include "StyleShop.generated.h"

enum class EStyleShop : uint8
{
	/** Modehaus Zwirn */
	Clothes,
	/** Coiffeur Chopf ab */
	Barber
};

/** Where Hasan buys something to wear and tries it on in front of the mirror, or sits down and gets another head. Whoever works there has an opinion about it. */
UCLASS()
class AUTOMECHATRONIKER_API AStyleShop : public AShopHouse
{
	GENERATED_BODY()

public:
	/** Needs a flat place of 11.6 x 12.8 m. Yaw: where the door looks */
	static AStyleShop* Put(UWorld* World, const FVector& Ground, float Yaw, EStyleShop Kind);

	EStyleShop GetKind() const { return Kind; }

	/** Is he in front of the mirror right now? */
	bool IsBusy() const { return bBusy; }

protected:
	virtual void Live(AHasanCharacter& Hasan, float DeltaSeconds) override;
	virtual void Greet() override;

private:
	/** Everything that depends on the kind */
	void Furnish();
	FString FindHint(const AHasanCharacter& Hasan) const;
	bool Use(AHasanCharacter& Hasan);
	void UpdateMirror(AHasanCharacter& Hasan, float DeltaSeconds);
	void SendBack();

	EStyleShop Kind = EStyleShop::Clothes;
	bool bBusy = false;
	/** How much he had bought when somebody last said something about it */
	int32 SeenBought = 0;
	/** Seconds until they say something without being asked */
	float ChatPause = 0.f;
	bool bThreatened = false;
};
