// Grand Theft Automechatroniker

#include "MissionScreen.h"
#include "AutoPlayerSettings.h"
#include "HasanCharacter.h"
#include "Mission.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"

namespace
{
	const FLinearColor MissionWhite(0.95f, 0.95f, 0.95f, 1.f);
	/** What the settings say, asked again for every picture */
	FLinearColor MissionGold(1.f, 0.62f, 0.06f, 1.f);
	FLinearColor MissionRed(0.85f, 0.05f, 0.03f, 1.f);
	const FLinearColor MissionGrey(0.55f, 0.55f, 0.55f, 1.f);
	constexpr float ScreenHigh = 1080.f;
	/** One black bar of a scene */
	constexpr float BarHigh = 122.f;

	FLinearColor Fainter(const FLinearColor& Color, float Alpha)
	{
		return FLinearColor(Color.R, Color.G, Color.B, Color.A * Alpha);
	}
}

float FMissionScreen::Measure(const FString& Text, float Size)
{
	float TextWidth = 0.f;
	float TextHeight = 0.f;
	Hud->GetTextSize(Text, TextWidth, TextHeight, Font, Size * Unit / FontHeight);
	return TextWidth / Unit;
}

void FMissionScreen::WriteLine(const FString& Text, const FLinearColor& Color, float Left, float Y, float Size)
{
	const float Scale = Size * Unit / FontHeight;
	const float Shade = FMath::Max(1.5f, 0.06f * Size);
	Hud->DrawText(Text, FLinearColor(0.f, 0.f, 0.f, 0.85f * Color.A), (Left + Shade) * Unit, (Y + Shade) * Unit, Font, Scale);
	Hud->DrawText(Text, Color, Left * Unit, Y * Unit, Font, Scale);
}

int32 FMissionScreen::Write(const FString& Text, const FLinearColor& Color, float X, float Y, float Size, float MaxWidth)
{
	TArray<FString> Words;
	Text.ParseIntoArray(Words, TEXT(" "));
	int32 NumLines = 0;
	FString Line;
	const auto Put = [&]()
	{
		WriteLine(Line, Color, X - 0.5f * Measure(Line, Size), Y + 1.22f * Size * NumLines, Size);
		++NumLines;
	};
	for (const FString& Word : Words)
	{
		const FString Longer = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
		if (!Line.IsEmpty() && Measure(Longer, Size) > MaxWidth)
		{
			Put();
			Line = Word;
		}
		else
		{
			Line = Longer;
		}
	}
	if (!Line.IsEmpty())
	{
		Put();
	}
	return NumLines;
}

void FMissionScreen::Box(const FLinearColor& Color, float X, float Y, float Width, float Height)
{
	Hud->DrawRect(Color, X * Unit, Y * Unit, Width * Unit, Height * Unit);
}

void FMissionScreen::Draw(AHUD& NewHud, const AMissions& Missions, UFont* NewFont, float NewFontHeight, float NewUnit, float NewWide, bool bPhone)
{
	MissionGold = UAutoPlayerSettings::Get()->GetInk(EInk::Mark);
	MissionRed = UAutoPlayerSettings::Get()->GetInk(EInk::Bad);
	Hud = &NewHud;
	Font = NewFont;
	FontHeight = FMath::Max(1.f, NewFontHeight);
	Unit = NewUnit;
	Wide = NewWide;
	Middle = 0.5f * Wide;

	const bool bFailed = Missions.GetPhase() == EMissionPhase::Failed;
	if (!Missions.IsInScene() && !bFailed)
	{
		if (!bPhone)
		{
			DrawMarkers(Missions);
		}
		DrawGoal(Missions);
		DrawNoise(Missions);
	}
	const float Bar = BarHigh * FMath::SmoothStep(0.f, 1.f, Missions.GetBars());
	if (Bar > 0.f)
	{
		Box(FLinearColor::Black, 0.f, 0.f, Wide, Bar);
		Box(FLinearColor::Black, 0.f, ScreenHigh - Bar, Wide, Bar + 1.f);
	}
	if (Missions.GetFade() > 0.f)
	{
		Box(FLinearColor(0.f, 0.f, 0.f, Missions.GetFade()), 0.f, 0.f, Wide, ScreenHigh + 1.f);
	}
	DrawTalk(Missions);
	DrawChoice(Missions);
	if (bFailed)
	{
		DrawFailed(Missions);
	}
	DrawPassed(Missions);
	Hud = nullptr;
}

void FMissionScreen::DrawMarkers(const AMissions& Missions)
{
	TArray<FMissionMarker> Markers;
	Missions.GetMarkers(Markers);
	const AHasanCharacter* Hasan = Missions.GetHasan();
	const APlayerController* Player = Hud->GetOwningPlayerController();
	if (!Hasan || !Player || !Player->PlayerCameraManager)
	{
		return;
	}
	const float Beat = 5.f * FMath::Sin(4.f * Hud->GetWorld()->GetTimeSeconds());
	for (const FMissionMarker& Marker : Markers)
	{
		const double Metres = (Marker.Place - Hasan->GetActorLocation()).Size() / 100.0;
		if (Marker.bStart && Metres > (Marker.bJob ? 14.0 : 60.0))
		{
			continue; // the map shows it
		}
		const FVector Screen = Hud->Project(Marker.Place + FVector(0.0, 0.0, 210.0));
		float X = static_cast<float>(Screen.X) / Unit;
		float Y = static_cast<float>(Screen.Y) / Unit;
		const FVector Way = Player->PlayerCameraManager->GetCameraRotation().UnrotateVector(Marker.Place - Player->PlayerCameraManager->GetCameraLocation());
		const bool bBehind = Screen.Z <= 0.0 || Way.X <= 0.0;
		if (bBehind)
		{
			if (Marker.bStart)
			{
				continue;
			}
			// Behind him: at the side where he has to turn
			X = Way.Y > 0.0 ? Wide : 0.f;
			Y = 0.55f * ScreenHigh;
		}
		X = FMath::Clamp(X, 70.f, Wide - 70.f);
		Y = FMath::Clamp(Y, 150.f, ScreenHigh - 260.f) + Beat;
		// An arrow that points down
		constexpr int32 Rows = 11;
		for (int32 Row = -1; Row <= Rows; ++Row)
		{
			const float Half = 17.f * (1.f - static_cast<float>(FMath::Max(0, Row)) / Rows);
			Box(FLinearColor(0.f, 0.f, 0.f, 0.7f), X - Half - 3.f, Y + 2.2f * Row, 2.f * Half + 6.f, 2.4f);
		}
		for (int32 Row = 0; Row < Rows - 1; ++Row)
		{
			const float Half = 17.f * (1.f - static_cast<float>(Row) / Rows);
			Box(MissionGold, X - Half, Y + 2.2f * Row, 2.f * Half, 2.4f);
		}
		if (Marker.bStart)
		{
			Write(Marker.Name, MissionGold, X, Y - 38.f, 24.f);
		}
		else if (Metres > 6.0)
		{
			const FString Far = Metres < 1000.0 ? FString::Printf(TEXT("%d m"), FMath::RoundToInt32(Metres)) : FString::Printf(TEXT("%.1f km"), Metres / 1000.0);
			Write(Far, MissionWhite, X, Y - 34.f, 22.f);
		}
	}
}

void FMissionScreen::DrawGoal(const AMissions& Missions)
{
	if (Missions.GetGoal().IsEmpty() || Missions.GetPhase() != EMissionPhase::Running)
	{
		return;
	}
	const float New = Missions.GetGoalNew();
	const float Shine = FMath::Clamp(3.f * New, 0.f, 1.f);
	const FLinearColor Color = FMath::Lerp(MissionWhite, MissionGold, Shine);
	const int32 NumLines = Write(Missions.GetGoal(), Color, Middle, 40.f, 28.f + 4.f * Shine, 860.f);
	if (Missions.GetClock() >= 0.f)
	{
		const int32 Seconds = FMath::CeilToInt32(Missions.GetClock());
		Write(FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60), Seconds <= 10 ? MissionRed : MissionWhite, Middle, 56.f + 38.f * NumLines, 40.f);
	}
}

void FMissionScreen::DrawNoise(const AMissions& Missions)
{
	const float Loud = Missions.GetNoise();
	if (Loud < 0.f)
	{
		return;
	}
	// Twenty bars, like on a mixing desk
	constexpr int32 Bars = 20;
	constexpr float BarWide = 13.f;
	const float Left = Middle - 0.5f * Bars * BarWide;
	const float Top = 128.f;
	Box(FLinearColor(0.f, 0.f, 0.f, 0.55f), Left - 8.f, Top - 6.f, Bars * BarWide + 14.f, 36.f);
	FLinearColor Good = UAutoPlayerSettings::Get()->GetInk(EInk::Good) * 1.4f;
	Good.A = 1.f;
	for (int32 Index = 0; Index < Bars; ++Index)
	{
		const float At = static_cast<float>(Index) / Bars;
		const bool bOn = Loud > At;
		const FLinearColor Color = At < 0.55f ? Good : At < 0.8f ? MissionGold : MissionRed;
		Box(Fainter(Color, bOn ? 1.f : 0.16f), Left + Index * BarWide, Top, BarWide - 3.f, 24.f);
	}
	static const TCHAR* const Hers[] = { TEXT("Frau Hufschmid is asleep"), TEXT("Frau Hufschmid turns over"), TEXT("Frau Hufschmid is looking for her glasses") };
	const TCHAR* const* Words = Missions.GetNoiseWords() ? Missions.GetNoiseWords() : Hers;
	Write(Words[Loud < 0.55f ? 0 : Loud < 0.8f ? 1 : 2], Loud < 0.8f ? MissionWhite : MissionRed, Middle, Top + 36.f, 21.f);
}

void FMissionScreen::DrawTalk(const AMissions& Missions)
{
	const FTalkLine* Line = Missions.Talk.GetLine();
	if (Missions.IsSkipAsked() && Missions.IsInScene())
	{
		Write(TEXT("Again: skip"), MissionGrey, Wide - 130.f, 46.f, 24.f);
	}
	const float Larger = UAutoPlayerSettings::Get()->GetSubtitles();
	if (!Line || Larger <= 0.f || Missions.GetFade() > 0.6f)
	{
		return;
	}
	const bool bScene = Missions.IsInScene();
	const float Size = 30.f * Larger;
	const float MaxWidth = (bScene ? 1240.f : 900.f) * Larger;
	const float Lines = Measure(Line->Text, Size) > MaxWidth ? 2.f : 1.f;
	// In the lower bar, or above the hints
	const float Y = bScene ? FMath::Min(ScreenHigh - BarHigh + 34.f - 4.f * Lines, ScreenHigh - 14.f - 1.22f * Size * Lines) : ScreenHigh - 208.f - 1.23f * Size * Lines;
	Write(FMissionTalk::GetName(Line->Who), FMissionTalk::GetColor(Line->Who), Middle, Y - 27.f * Larger, 21.f * Larger);
	Write(Line->Text, MissionWhite, Middle, Y, Size, MaxWidth);
}

void FMissionScreen::DrawChoice(const AMissions& Missions)
{
	const FString* Options = Missions.GetOptions();
	if (!Options)
	{
		return;
	}
	for (int32 Row = 0; Row < 2; ++Row)
	{
		const bool bThis = Missions.GetChoice() == Row;
		const float Y = ScreenHigh - BarHigh - 170.f + 68.f * Row;
		Box(bThis ? Fainter(MissionGold, 0.92f) : FLinearColor(0.f, 0.f, 0.f, 0.72f), Middle - 420.f, Y, 840.f, 58.f);
		const FLinearColor Color = bThis ? FLinearColor(0.02f, 0.02f, 0.02f, 1.f) : MissionWhite;
		const float Scale = 27.f * Unit / FontHeight;
		Hud->DrawText(Options[Row], Color, (Middle - 0.5f * Measure(Options[Row], 27.f)) * Unit, (Y + 13.f) * Unit, Font, Scale);
	}
	Write(TEXT("Up / down, then Enter or A"), MissionGrey, Middle, ScreenHigh - 56.f, 22.f);
}

void FMissionScreen::DrawFailed(const AMissions& Missions)
{
	const AHasanCharacter* Hasan = Missions.GetHasan();
	if (!Hasan || Hasan->GetDownTime() >= 0.f)
	{
		return; // he is still on the ground
	}
	Box(FLinearColor(0.f, 0.f, 0.f, 0.72f), 0.f, 0.f, Wide, ScreenHigh + 1.f);
	Write(TEXT("UFTRAG VERSEMMLET"), MissionRed, Middle, 270.f, 92.f);
	Write(Missions.GetReason(), MissionWhite, Middle, 395.f, 34.f);
	TArray<FString> Rows;
	Rows.Add(TEXT("Again from here"));
	if (Missions.MaySkipPart())
	{
		Rows.Add(TEXT("Skip this part (nobody will know)"));
	}
	Rows.Add(TEXT("Leave it for today"));
	for (int32 Row = 0; Row < Rows.Num(); ++Row)
	{
		const bool bThis = Missions.GetChoice() == Row;
		Write(Rows[Row], bThis ? MissionGold : MissionGrey, Middle, 530.f + 62.f * Row, bThis ? 40.f : 34.f);
	}
	Write(TEXT("Up / down, then Enter or A"), MissionGrey, Middle, ScreenHigh - 120.f, 22.f);
}

void FMissionScreen::DrawPassed(const AMissions& Missions)
{
	const float Loud = Missions.GetShoutPart();
	if (Loud > 0.f)
	{
		Write(Missions.GetShout(), Fainter(MissionGold, FMath::Min(1.f, 3.f * Loud)), Middle, 300.f + 40.f * Loud, 130.f + 70.f * Loud);
	}
	const float Time = Missions.GetPassedTime();
	if (Time < 0.f)
	{
		return;
	}
	const float Shown = FMath::Clamp(FMath::Min(Time / 0.4f, (7.f - Time) / 1.f), 0.f, 1.f);
	const float Rise = 24.f * (1.f - FMath::Clamp(Time / 0.4f, 0.f, 1.f));
	Box(FLinearColor(0.f, 0.f, 0.f, 0.45f * Shown), 0.f, 300.f, Wide, 250.f);
	Write(Missions.GetPassedHead(), Fainter(MissionGold, Shown), Middle, 318.f + Rise, 96.f);
	Write(Missions.GetPassedTitle(), Fainter(MissionWhite, Shown), Middle, 432.f + Rise, 34.f);
	Write(Missions.GetPassedText(), Fainter(FLinearColor(0.2f, 0.85f, 0.3f, 1.f), Shown), Middle, 482.f + Rise, 38.f);
}
