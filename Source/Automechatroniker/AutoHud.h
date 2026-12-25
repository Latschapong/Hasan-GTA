// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "HasanHud.h"
#include "Map/HudMap.h"
#include "AutoHud.generated.h"

/** What is drawn over the picture: everything about Hasan, the crosshair and the white of a flashbang. */
UCLASS()
class AUTOMECHATRONIKER_API AAutoHud : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	/** A flashbang: 1 = he sees nothing for a while */
	void Blind(float Strength) { Blinded = FMath::Max(Blinded, FMath::Clamp(Strength, 0.f, 1.f)); }

	/** The big map and the waypoint */
	FHudMap& GetMap() { return Map; }
	/** Only while the HUD is being drawn, see FHudMap::DrawInto. */
	bool DrawMapInto(const FBox2D& Area, float MetersWide) { return Canvas && Map.DrawInto(*this, *Canvas, Area, MetersWide); }

private:
	void DrawCrosshair();

	/** Health, weapons, trunk */
	FHasanHud HasanHud;
	float Blinded = 0.f;
	FHudMap Map;
};
