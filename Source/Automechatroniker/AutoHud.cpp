// Grand Theft Automechatroniker

#include "AutoHud.h"
#include "HasanCharacter.h"
#include "HasanWeapons.h"
#include "Explosive.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

void AAutoHud::DrawHUD()
{
	Super::DrawHUD();
	if (Canvas && Map.Draw(*this, *Canvas))
	{
		return; // the big map covers everything
	}
	DrawWeapon();

	// The white of a flashbang goes away slowly at first, then faster
	if (Blinded > 0.f && Canvas)
	{
		const float White = FMath::Clamp(Blinded * 1.7f, 0.f, 1.f);
		DrawRect(FLinearColor(1.f, 1.f, 1.f, White), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
		Blinded = FMath::Max(0.f, Blinded - GetWorld()->GetDeltaSeconds() * 0.3f);
	}
}

void AAutoHud::DrawWeapon()
{
	const APlayerController* Player = GetOwningPlayerController();
	const AHasanCharacter* Hasan = Player ? Cast<AHasanCharacter>(Player->GetPawn()) : nullptr;
	const UHasanWeaponsComponent* Weapons = Hasan ? Hasan->Weapons.Get() : nullptr;
	if (!Weapons || !Canvas || !GEngine || !Weapons->HasGun())
	{
		return;
	}

	const float Width = Canvas->ClipX;
	const float Height = Canvas->ClipY;
	const float Unit = Height / 1080.f; // the same size on every screen
	const FLinearColor White(1.f, 1.f, 1.f, 0.95f);

	// ---- Name of the gun, bullets in it and in a full magazine ----
	const bool bEmpty = Weapons->HasMagazine() && Weapons->GetAmmo() == 0;
	const int32 Bombs = Weapons->IsSticky() ? AExplosive::CountStickies(GetWorld()) : 0;
	const FString Ammo = Bombs > 0 ? FString::Printf(TEXT("%d x G / D-pad down: boom"), Bombs)
		: !Weapons->HasMagazine() ? FString()
		: Weapons->IsReloading() ? FString(TEXT("...")) : FString::Printf(TEXT("%d / %d"), Weapons->GetAmmo(), Weapons->GetMagazine());
	DrawShadowed(Weapons->GetGunName(), White, Width - 40.f * Unit, Height - 118.f * Unit, 1.5f * Unit);
	DrawShadowed(Ammo, bEmpty ? FLinearColor(1.f, 0.22f, 0.12f) : FLinearColor(1.f, 0.78f, 0.2f), Width - 40.f * Unit, Height - 82.f * Unit, 2.1f * Unit);

	// ---- Crosshair: opens with the spread of the gun ----
	const float Raised = Weapons->GetRaised();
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

void AAutoHud::DrawShadowed(const FString& Text, const FLinearColor& Color, float X, float Y, float Scale)
{
	UFont* Font = GEngine->GetMediumFont();
	float TextWidth = 0.f;
	float TextHeight = 0.f;
	GetTextSize(Text, TextWidth, TextHeight, Font, Scale);
	DrawText(Text, FLinearColor(0.f, 0.f, 0.f, 0.8f), X - TextWidth + 2.f, Y + 2.f, Font, Scale);
	DrawText(Text, Color, X - TextWidth, Y, Font, Scale);
}
