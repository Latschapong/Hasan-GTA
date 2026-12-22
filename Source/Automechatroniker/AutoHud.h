// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Map/HudMap.h"
#include "AutoHud.generated.h"

/** What is drawn over the picture: the crosshair and the ammunition. */
UCLASS()
class AUTOMECHATRONIKER_API AAutoHud : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	/** A flashbang: 1 = he sees nothing for a while */
	void Blind(float Strength) { Blinded = FMath::Max(Blinded, FMath::Clamp(Strength, 0.f, 1.f)); }

private:
	void DrawWeapon();
	void DrawShadowed(const FString& Text, const FLinearColor& Color, float X, float Y, float Scale);

	float Blinded = 0.f;
	FHudMap Map;
};
