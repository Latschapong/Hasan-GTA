// Grand Theft Automechatroniker

#include "AutoHud.h"
#include "HasanCharacter.h"
#include "HasanMelee.h"
#include "HasanWeapons.h"

#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

void AAutoHud::DrawHUD()
{
	Super::DrawHUD();
	if (Canvas && Map.Draw(*this, *Canvas))
	{
		return; // the big map covers everything
	}
	DrawCrosshair();

	const APlayerController* Player = GetOwningPlayerController();
	const TActorIterator<AHasanCharacter> Hasan(GetWorld());
	if (Player && Canvas && Hasan)
	{
		HasanHud.Draw(*this, **Hasan, Player->GetPawn() == *Hasan, Canvas->ClipX, Canvas->ClipY);
	}

	// The white of a flashbang goes away slowly at first, then faster
	if (Blinded > 0.f && Canvas)
	{
		const float White = FMath::Clamp(Blinded * 1.7f, 0.f, 1.f);
		DrawRect(FLinearColor(1.f, 1.f, 1.f, White), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
		Blinded = FMath::Max(0.f, Blinded - GetWorld()->GetDeltaSeconds() * 0.3f);
	}
}

void AAutoHud::DrawCrosshair()
{
	const APlayerController* Player = GetOwningPlayerController();
	const TActorIterator<AHasanCharacter> Anybody(GetWorld());
	const AHasanCharacter* Hasan = Player && Anybody ? *Anybody : nullptr;
	if (Hasan && Player->GetPawn() != Hasan && !Hasan->Weapons->IsShootingFromCar())
	{
		return;
	}
	const UHasanWeaponsComponent* Weapons = Hasan ? Hasan->Weapons.Get() : nullptr;
	if (!Weapons || !Canvas || (!Weapons->HasFirearm() && !Weapons->IsHoldingSpray() && !Hasan->Melee->HasThing()) || Weapons->IsWheelOpen())
	{
		return;
	}

	const float Width = Canvas->ClipX;
	const float Height = Canvas->ClipY;
	const float Unit = Height / 1080.f; // the same size on every screen

	// ---- Crosshair: opens with the spread of the gun ----
	const float Raised = Hasan->Melee->HasThing() ? 0.8f : Weapons->GetRaised();
	if (Raised < 0.4f)
	{
		return;
	}
	const float X = Width * 0.5f;
	const float Y = Height * 0.5f;
	const float HalfView = FMath::DegreesToRadians(FMath::Max(10.f, Player->PlayerCameraManager ? Player->PlayerCameraManager->GetFOVAngle() : 75.f) * 0.5f);
	const float Gap = FMath::Max(5.f * Unit, FMath::DegreesToRadians(Weapons->GetSpread()) / FMath::Tan(HalfView) * Width * 0.5f);
	const float Length = 11.f * Unit;
	const float Thick = FMath::Max(1.5f, 2.f * Unit);
	const FVector2D Ways[] = { FVector2D(1.0, 0.0), FVector2D(-1.0, 0.0), FVector2D(0.0, 1.0), FVector2D(0.0, -1.0) };
	for (const FVector2D& Way : Ways)
	{
		const float FromX = X + static_cast<float>(Way.X) * Gap;
		const float FromY = Y + static_cast<float>(Way.Y) * Gap;
		const float ToX = X + static_cast<float>(Way.X) * (Gap + Length);
		const float ToY = Y + static_cast<float>(Way.Y) * (Gap + Length);
		DrawLine(FromX, FromY, ToX, ToY, FLinearColor(0.f, 0.f, 0.f, 0.5f * Raised), Thick + 2.f);
		DrawLine(FromX, FromY, ToX, ToY, FLinearColor(1.f, 1.f, 1.f, 0.9f * Raised), Thick);
	}
	DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.9f * Raised), X - Thick * 0.5f, Y - Thick * 0.5f, Thick, Thick);
}
