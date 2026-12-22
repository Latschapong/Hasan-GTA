// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "AutoHud.generated.h"

/** What is drawn over the picture: the crosshair and the ammunition. */
UCLASS()
class AUTOMECHATRONIKER_API AAutoHud : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawShadowed(const FString& Text, const FLinearColor& Color, float X, float Y, float Scale);
};
