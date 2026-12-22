// Grand Theft Automechatroniker

#include "HudMap.h"
#include "AutoMaterials.h"
#include "IslandMap.h"

#include "Camera/PlayerCameraManager.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "RenderUtils.h"
#include "TextureResource.h"

namespace
{
	// The part of the island on the picture, see Tools/Map/overview.py
	constexpr double PictureFrom = -640.0;
	constexpr double PictureSize = 7424.0;

	const FLinearColor PaperSea(FColor(88, 132, 160));
	const FLinearColor GarageYellow(1.f, 0.72f, 0.05f);

	/** Map metres (north is up) to the picture (0..1, down is up). */
	FVector2D PictureUV(const FVector2D& Map)
	{
		return FVector2D((Map.X - PictureFrom) / PictureSize, 1.0 - (Map.Y - PictureFrom) / PictureSize);
	}

	void DrawTriangle(UCanvas& Canvas, const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& Color)
	{
		FCanvasTriangleItem Item(A, B, C, GWhiteTexture);
		Item.SetColor(Color);
		Canvas.DrawItem(Item);
	}

	/** The player: an arrow with a dark outline. Angle: degrees clockwise from up. */
	void DrawArrow(UCanvas& Canvas, const FVector2D& Place, float Angle, float Size)
	{
		const double Turn = FMath::DegreesToRadians(Angle);
		const FVector2D Ahead(FMath::Sin(Turn), -FMath::Cos(Turn));
		const FVector2D Side(-Ahead.Y, Ahead.X);
		for (const bool bOutline : { true, false })
		{
			const double S = bOutline ? Size * 1.35 : Size;
			const FLinearColor Color = bOutline ? FLinearColor(0.f, 0.f, 0.f, 0.85f) : FLinearColor(1.f, 1.f, 1.f, 1.f);
			const FVector2D Tip = Place + Ahead * S;
			const FVector2D Notch = Place - Ahead * (S * 0.35);
			DrawTriangle(Canvas, Tip, Place - Ahead * (S * 0.8) + Side * (S * 0.72), Notch, Color);
			DrawTriangle(Canvas, Tip, Notch, Place - Ahead * (S * 0.8) - Side * (S * 0.72), Color);
		}
	}

	/** Align: 0 = X is the left end, 0.5 = the middle, 1 = the right end. */
	void DrawName(AHUD& Hud, const FString& Text, const FLinearColor& Color, float X, float Y, float Scale, float Align)
	{
		UFont* Font = GEngine->GetMediumFont();
		float Width = 0.f;
		float Height = 0.f;
		Hud.GetTextSize(Text, Width, Height, Font, Scale);
		const float Left = X - Width * Align;
		const float Shift = FMath::Max(1.f, Scale);
		Hud.DrawText(Text, FLinearColor(0.f, 0.f, 0.f, 0.85f * Color.A), Left + Shift, Y + Shift, Font, Scale);
		Hud.DrawText(Text, Color, Left, Y, Font, Scale);
	}

	void DrawGarage(AHUD& Hud, const FVector2D& Place, float Size)
	{
		const float X = static_cast<float>(Place.X), Y = static_cast<float>(Place.Y);
		Hud.DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.85f), X - Size * 0.6f, Y - Size * 0.6f, Size * 1.2f, Size * 1.2f);
		Hud.DrawRect(GarageYellow, X - Size * 0.45f, Y - Size * 0.45f, Size * 0.9f, Size * 0.9f);
	}
}

bool FHudMap::Draw(AHUD& Hud, UCanvas& Canvas)
{
	const APlayerController* Player = Hud.GetOwningPlayerController();
	const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	UWorld* World = Hud.GetWorld();
	if (!World || !Pawn || !GEngine)
	{
		return false;
	}
	if (!Island.IsValid())
	{
		for (TActorIterator<AIslandMap> It(World); It; ++It)
		{
			Island = *It;
			break;
		}
	}
	if (!Island.IsValid() || !Island->IsLoaded())
	{
		return false;
	}
	if (!bSearched)
	{
		bSearched = true;
		Picture = Island->GetOverview();
	}
	if (!Picture.IsValid() || !Picture->GetResource())
	{
		return false;
	}

	const FVector Place = Island->MapPosition(Pawn->GetActorLocation());
	const FVector2D Here(Place.X, Place.Y);
	const float MapYaw = static_cast<float>(Island->GetActorRotation().Yaw);
	const float PawnYaw = static_cast<float>(Pawn->GetActorRotation().Yaw) - MapYaw;
	const float CameraYaw = Player->PlayerCameraManager ? static_cast<float>(Player->PlayerCameraManager->GetCameraRotation().Yaw) - MapYaw : PawnYaw;

	// The keys are asked for here, so that they work on foot, in the car and while the game stands still
	const bool bToggle = Player->WasInputKeyJustPressed(EKeys::M) || Player->WasInputKeyJustPressed(EKeys::Gamepad_Special_Right);
	const bool bClose = bOpen && Player->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right);
	if (bToggle || bClose)
	{
		SetOpen(*World, !bOpen, Here);
	}

	if (bOpen)
	{
		DrawBigMap(Hud, Canvas, *Player, Here, PawnYaw);
		return true;
	}
	DrawMinimap(Hud, Canvas, *Pawn, Here, CameraYaw, PawnYaw);
	DrawPlace(Hud, Canvas);
	return false;
}

void FHudMap::SetOpen(UWorld& World, bool bNewOpen, const FVector2D& Here)
{
	bOpen = bNewOpen;
	UGameplayStatics::SetGamePaused(&World, bOpen);
	Zoom = 1.f;
	Center = Here;
}

void FHudMap::DrawMinimap(AHUD& Hud, UCanvas& Canvas, const APawn& Pawn, const FVector2D& Here, float CameraYaw, float PawnYaw)
{
	const float Unit = Canvas.ClipY / 1080.f;
	const float Width = 300.f * Unit, Height = 190.f * Unit;
	const float Left = 24.f * Unit, Top = Canvas.ClipY - 56.f * Unit - Height;
	const FVector2D Middle(Left + Width * 0.5f, Top + Height * 0.62f);  // more to see ahead than behind

	// The faster, the further you see
	const float Speed = static_cast<float>(Pawn.GetVelocity().Size2D()) * 0.036f; // km/h
	const float Wanted = FMath::GetMappedRangeValueClamped(FVector2f(15.f, 130.f), FVector2f(0.75f, 1.9f), Speed);
	MetersPerPixel = FMath::FInterpTo(MetersPerPixel, Wanted, FApp::GetDeltaTime(), 1.5f);
	const double Scale = MetersPerPixel / Unit;

	// Up on the minimap is where the camera looks. Unreal turns clockwise from east
	const double Yaw = FMath::DegreesToRadians(CameraYaw);
	const FVector2D Ahead(FMath::Cos(Yaw), -FMath::Sin(Yaw));
	const FVector2D Right(Ahead.Y, -Ahead.X);

	const float Frame = 3.f * Unit;
	Hud.DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.75f), Left - Frame, Top - Frame, Width + 2.f * Frame, Height + 2.f * Frame);

	const FVector2D Corners[4] = { FVector2D(Left, Top), FVector2D(Left + Width, Top), FVector2D(Left + Width, Top + Height), FVector2D(Left, Top + Height) };
	FVector2D UVs[4];
	bool bInside = true;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const FVector2D Off = Corners[Index] - Middle;
		UVs[Index] = PictureUV(Here + Right * (Off.X * Scale) - Ahead * (Off.Y * Scale));
		bInside &= UVs[Index].X > 0.0 && UVs[Index].X < 1.0 && UVs[Index].Y > 0.0 && UVs[Index].Y < 1.0;
	}
	if (bInside)
	{
		for (const int32 Second : { 1, 2 })
		{
			FCanvasTriangleItem Item(Corners[0], Corners[Second], Corners[Second + 1], UVs[0], UVs[Second], UVs[Second + 1], Picture->GetResource());
			Item.SetColor(FLinearColor::White);
			Canvas.DrawItem(Item);
		}
	}
	else
	{
		Hud.DrawRect(PaperSea, Left, Top, Width, Height); // far out at sea
	}

	// North and the garage stay at the edge when they are further away
	const auto OnMap = [&](const FVector2D& Way)
	{
		FVector2D Spot(FVector2D::DotProduct(Way, Right) / Scale, -FVector2D::DotProduct(Way, Ahead) / Scale);
		const double Edge = 11.0 * Unit;
		const double LimitX = Width * 0.5 - Edge;
		const double LimitY = Spot.Y < 0.0 ? Middle.Y - Top - Edge : Top + Height - Middle.Y - Edge;
		const double Over = FMath::Max3(FMath::Abs(Spot.X) / LimitX, FMath::Abs(Spot.Y) / LimitY, 1.0);
		return Middle + Spot / Over;
	};
	DrawGarage(Hud, OnMap(Island->GetGarage() - Here), 13.f * Unit);
	const FVector2D North = OnMap(FVector2D(0.0, 100000.0));
	DrawName(Hud, TEXT("N"), FLinearColor::White, static_cast<float>(North.X), static_cast<float>(North.Y) - 9.f * Unit, 1.1f * Unit, 0.5f);
	DrawArrow(Canvas, Middle, PawnYaw - CameraYaw, 10.f * Unit);
}

void FHudMap::DrawPlace(AHUD& Hud, UCanvas& Canvas)
{
	const float Unit = Canvas.ClipY / 1080.f;
	const float Left = 24.f * Unit;
	const float Bottom = Canvas.ClipY - (56.f + 190.f + 10.f) * Unit; // just above the minimap
	const FString& Road = Island->GetRoadName();
	DrawName(Hud, Island->GetPlaceName(), FLinearColor(1.f, 0.88f, 0.6f), Left, Bottom - (Road.IsEmpty() ? 28.f : 48.f) * Unit, 1.6f * Unit, 0.f);
	DrawName(Hud, Road, FLinearColor(1.f, 1.f, 1.f, 0.9f), Left, Bottom - 19.f * Unit, 1.f * Unit, 0.f);
}

void FHudMap::DrawBigMap(AHUD& Hud, UCanvas& Canvas, const APlayerController& Player, const FVector2D& Here, float PawnYaw)
{
	const float Unit = Canvas.ClipY / 1080.f;
	const float DeltaSeconds = FMath::Min(static_cast<float>(FApp::GetDeltaTime()), 0.1f);
	const auto Pressed = [&Player](const FKey& Key) { return Player.IsInputKeyDown(Key) ? 1.f : 0.f; };
	const auto Stick = [&Player](const FKey& Key)
	{
		const float Value = Player.GetInputAnalogKeyState(Key);
		return FMath::Abs(Value) > 0.2f ? Value : 0.f;
	};

	// Closer and further away
	float Closer = (Pressed(EKeys::E) - Pressed(EKeys::Q) + Stick(EKeys::Gamepad_RightTriggerAxis) - Stick(EKeys::Gamepad_LeftTriggerAxis)) * 1.8f * DeltaSeconds;
	Closer += Player.WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 0.25f : Player.WasInputKeyJustPressed(EKeys::MouseScrollDown) ? -0.25f : 0.f;
	Zoom = FMath::Clamp(Zoom * FMath::Exp(Closer), 1.f, 9.f);

	// Pixels per metre: at first the whole island fits on the screen
	const double Scale = Canvas.ClipY / PictureSize * Zoom;
	const double Pan = 900.0 * Unit / Scale * DeltaSeconds;
	Center.X += (Pressed(EKeys::D) + Pressed(EKeys::Right) - Pressed(EKeys::A) - Pressed(EKeys::Left) + Stick(EKeys::Gamepad_LeftX)) * Pan;
	Center.Y += (Pressed(EKeys::W) + Pressed(EKeys::Up) - Pressed(EKeys::S) - Pressed(EKeys::Down) + Stick(EKeys::Gamepad_LeftY)) * Pan;
	Center.X = FMath::Clamp(Center.X, PictureFrom, PictureFrom + PictureSize);
	Center.Y = FMath::Clamp(Center.Y, PictureFrom, PictureFrom + PictureSize);
	// Shown is what fits on the picture, but the wanted place stays: so zooming in goes to Hasan and not to the middle of the island
	const double HalfX = FMath::Min(Canvas.ClipX * 0.5 / Scale, PictureSize * 0.5);
	const double HalfY = FMath::Min(Canvas.ClipY * 0.5 / Scale, PictureSize * 0.5);
	const FVector2D Shown(FMath::Clamp(Center.X, PictureFrom + HalfX, PictureFrom + PictureSize - HalfX),
		FMath::Clamp(Center.Y, PictureFrom + HalfY, PictureFrom + PictureSize - HalfY));

	const auto OnScreen = [&](const FVector2D& Map)
	{
		return FVector2D(Canvas.ClipX * 0.5 + (Map.X - Shown.X) * Scale, Canvas.ClipY * 0.5 - (Map.Y - Shown.Y) * Scale);
	};

	Hud.DrawRect(PaperSea, 0.f, 0.f, Canvas.ClipX, Canvas.ClipY);
	FCanvasTileItem Tile(OnScreen(FVector2D(PictureFrom, PictureFrom + PictureSize)), Picture->GetResource(), FVector2D(PictureSize * Scale, PictureSize * Scale), FLinearColor::White);
	Tile.BlendMode = SE_BLEND_Opaque;
	Canvas.DrawItem(Tile);

	// Big places first; a name that would cover another one waits until you zoom in
	TArray<FBox2D> Used;
	const FVector2D Garage = OnScreen(Island->GetGarage());
	const FVector2D You = OnScreen(Here);
	const auto Label = [&](const FString& Text, const FVector2D& Spot, float TextScale, const FLinearColor& Color, bool bAlways)
	{
		float Width = 0.f, Height = 0.f;
		Hud.GetTextSize(Text, Width, Height, GEngine->GetMediumFont(), TextScale);
		const FVector2D Half(Width * 0.5 + 6.0 * Unit, Height * 0.5 + 2.0 * Unit);
		const FBox2D Box(Spot - Half, Spot + Half);
		if (!bAlways && Used.ContainsByPredicate([&Box](const FBox2D& Other) { return Box.Intersect(Other); }))
		{
			return;
		}
		Used.Add(Box);
		DrawName(Hud, Text, Color, static_cast<float>(Spot.X), static_cast<float>(Spot.Y) - Height * 0.5f, TextScale, 0.5f);
	};
	DrawGarage(Hud, Garage, 16.f * Unit);
	Label(TEXT("Garage B\u00fcnzli"), Garage + FVector2D(0.0, 22.0 * Unit), 1.2f * Unit, GarageYellow, true);
	for (const bool bCities : { true, false })
	{
		for (const FIslandPlace& Place : Island->GetPlaces())
		{
			const bool bCity = Place.Name.EndsWith(TEXT(" HB")) || Place.Name == TEXT("Luzern") || Place.Name == TEXT("Schlieren") || Place.Name == TEXT("Andermatt");
			if (bCity == bCities)
			{
				Label(bCity ? Place.Name.Replace(TEXT(" HB"), TEXT("")) : Place.Name, OnScreen(FVector2D(Place.X, Place.Y)), (bCity ? 2.f : 1.15f) * Unit, FLinearColor::White, false);
			}
		}
	}
	DrawArrow(Canvas, You, PawnYaw + 90.f, 17.f * Unit);

	Hud.DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), 0.f, Canvas.ClipY - 44.f * Unit, Canvas.ClipX, 44.f * Unit);
	DrawName(Hud, TEXT("Move: WASD / left stick     Zoom: mouse wheel, Q E / LT RT     Close: M / Menu, B"), FLinearColor::White, Canvas.ClipX * 0.5f, Canvas.ClipY - 34.f * Unit, 1.2f * Unit, 0.5f);
	DrawName(Hud, TEXT("\u00a9 OpenStreetMap contributors, Overture Maps Foundation"), FLinearColor(1.f, 1.f, 1.f, 0.7f), Canvas.ClipX - 14.f * Unit, 10.f * Unit, 0.9f * Unit, 1.f);
}
