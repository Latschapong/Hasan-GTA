// Grand Theft Automechatroniker

#include "PhoneScreen.h"
#include "AutoMaterials.h"
#include "AutoPlayerSettings.h"
#include "HasanBelly.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanDrunk.h"
#include "HasanSkills.h"
#include "HasanWallet.h"
#include "StuntRamp.h"
#include "TsueriLive.h"

#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/HUD.h"

namespace
{
	/** The phone on a screen with 1080 lines, and the part of it that shines */
	constexpr float PhoneWide = 366.f;
	constexpr float PhoneHigh = 748.f;
	constexpr float PhoneEdge = 12.f;
	constexpr float GlassWide = PhoneWide - 2.f * PhoneEdge;
	constexpr float GlassHigh = PhoneHigh - 2.f * PhoneEdge;
	constexpr float PhoneMargin = 16.f;
	constexpr float PhoneInside = GlassWide - 2.f * PhoneMargin;
	constexpr float HeaderHigh = 92.f;
	constexpr float FooterHigh = 40.f;
	constexpr float ClipHigh = 0.75f * GlassWide;

	constexpr int32 FramePixels = 1024;
	constexpr int32 DotPixels = 64;
	constexpr int32 PhotoPixels = 64;
	constexpr int32 MostWrapped = 60;

	const FLinearColor PhoneWhite(0.95f, 0.95f, 0.95f, 1.f);
	const FLinearColor PhoneGrey(0.36f, 0.37f, 0.4f, 1.f);
	const FLinearColor PhoneDark(0.008f, 0.009f, 0.012f, 1.f);
	const FLinearColor PhoneRow(0.03f, 0.033f, 0.042f, 1.f);
	const FLinearColor PhoneGold(1.f, 0.62f, 0.06f, 1.f);
	const FLinearColor PhoneRed(0.8f, 0.03f, 0.05f, 1.f);
	const FLinearColor PhoneBlue(0.02f, 0.13f, 0.42f, 1.f);

	/** 12431 -> 12'431 */
	FString ToSwissNumber(int32 Number)
	{
		return UHasanWalletComponent::ToText(Number).RightChop(4);
	}

	double FindSegmentDistance(const FVector2D& Point, const FVector2D& From, const FVector2D& To)
	{
		const FVector2D Way = To - From;
		const double Part = FMath::Clamp(FVector2D::DotProduct(Point - From, Way) / FMath::Max(1.0e-6, Way.SizeSquared()), 0.0, 1.0);
		return (Point - From - Way * Part).Size();
	}

	/** Below 0 = inside. Half: half of the size of a box with round corners */
	double FindRoundBox(const FVector2D& FromMiddle, const FVector2D& Half, double Round)
	{
		const FVector2D Over(FMath::Abs(FromMiddle.X) - Half.X + Round, FMath::Abs(FromMiddle.Y) - Half.Y + Round);
		return FVector2D(FMath::Max(Over.X, 0.0), FMath::Max(Over.Y, 0.0)).Size() + FMath::Min(FMath::Max(Over.X, Over.Y), 0.0) - Round;
	}

	/** The crack of a phone that has fallen out of a pocket a few times: lines from one point, joined by shorter ones */
	TArray<FVector2D> MakeCracks()
	{
		TArray<FVector2D> Ends;
		FRandomStream Random(1291);
		const FVector2D Middle(PhoneWide - 74.0, 196.0);
		constexpr int32 Rays = 9;
		constexpr int32 Steps = 5;
		FVector2D Last[Rays];
		for (int32 Ray = 0; Ray < Rays; ++Ray)
		{
			Last[Ray] = Middle;
		}
		for (int32 Number = 0; Number < Steps; ++Number)
		{
			FVector2D Next[Rays];
			for (int32 Ray = 0; Ray < Rays; ++Ray)
			{
				const double Angle = UE_TWO_PI * (Ray + Random.FRandRange(-0.28f, 0.28f)) / Rays;
				const double Length = (16.0 + 26.0 * Number) * Random.FRandRange(0.6f, 1.4f);
				Next[Ray] = Last[Ray] + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Length;
				// The long ones run down across the glass, the others end early
				if (Number < 2 || Ray % 3 != 0)
				{
					Ends.Add(Last[Ray]);
					Ends.Add(Next[Ray]);
				}
			}
			for (int32 Ray = 0; Ray < Rays && Number < 3; ++Ray)
			{
				if (Random.FRand() < 0.6f)
				{
					Ends.Add(Next[Ray]);
					Ends.Add(Next[(Ray + 1) % Rays]);
				}
			}
			for (int32 Ray = 0; Ray < Rays; ++Ray)
			{
				Last[Ray] = Next[Ray];
			}
		}
		return Ends;
	}

	struct FBlob
	{
		FVector2D Place;
		FVector2D Size;
		FVector Color;
	};

	/** A photo out of soft blobs: Kevin has never held a phone still */
	UTexture2D* MakeBlurredPhoto(const FVector& Above, const FVector& Below, TArrayView<const FBlob> Blobs)
	{
		TArray<FColor> Pixels;
		Pixels.SetNumUninitialized(PhotoPixels * PhotoPixels);
		FRandomStream Random(7);
		for (int32 Y = 0; Y < PhotoPixels; ++Y)
		{
			for (int32 X = 0; X < PhotoPixels; ++X)
			{
				const FVector2D Point((X + 0.5) / PhotoPixels, (Y + 0.5) / PhotoPixels);
				FVector Color = FMath::Lerp(Above, Below, FMath::SmoothStep(0.25, 0.75, Point.Y));
				for (const FBlob& Blob : Blobs)
				{
					const FVector2D Away((Point.X - Blob.Place.X) / Blob.Size.X, (Point.Y - Blob.Place.Y) / Blob.Size.Y);
					Color = FMath::Lerp(Color, Blob.Color, FMath::SmoothStep(0.0, 1.0, 1.35 - Away.Size()));
				}
				const double Grain = Random.FRandRange(-9.f, 9.f);
				const auto ToByte = [Grain](double Value) { return static_cast<uint8>(FMath::Clamp(Value + Grain, 0.0, 255.0)); };
				Pixels[Y * PhotoPixels + X] = FColor(ToByte(Color.X), ToByte(Color.Y), ToByte(Color.Z), 255);
			}
		}
		return AutoMaterials::MakePicture(MoveTemp(Pixels), PhotoPixels);
	}
}

void FPhoneScreen::MakePictures()
{
	bHasPictures = true;

	// ---- The phone itself ----
	TArray<FColor> Pixels;
	Pixels.SetNumUninitialized(FramePixels * FramePixels);
	const FVector2D ToPhone(PhoneWide / FramePixels, PhoneHigh / FramePixels);
	const FVector2D Half(0.5 * PhoneWide, 0.5 * PhoneHigh);
	for (int32 Y = 0; Y < FramePixels; ++Y)
	{
		for (int32 X = 0; X < FramePixels; ++X)
		{
			const FVector2D Point((X + 0.5) * ToPhone.X, (Y + 0.5) * ToPhone.Y);
			const double Outside = FindRoundBox(Point - Half, Half, 40.0);
			const double Glass = FindRoundBox(Point - Half, Half - FVector2D(PhoneEdge, PhoneEdge), 30.0);
			const double Camera = (Point - FVector2D(Half.X, PhoneEdge + 17.0)).Size() - 6.5;
			const double Cover = FMath::Clamp(0.5 - Outside, 0.0, 1.0) * FMath::Max(FMath::Clamp(Glass + 0.5, 0.0, 1.0), FMath::Clamp(0.5 - Camera, 0.0, 1.0));
			// A thin rim that catches the light
			const uint8 Shade = Outside > -2.6 ? 92 : 9;
			Pixels[Y * FramePixels + X] = FColor(Shade, Shade, static_cast<uint8>(Shade + 3), static_cast<uint8>(255.0 * Cover));
		}
	}
	const TArray<FVector2D> Cracks = MakeCracks();
	for (int32 Index = 0; Index + 1 < Cracks.Num(); Index += 2)
	{
		const FVector2D& From = Cracks[Index];
		const FVector2D& To = Cracks[Index + 1];
		const int32 X0 = FMath::Clamp(FMath::FloorToInt32((FMath::Min(From.X, To.X) - 3.0) / ToPhone.X), 0, FramePixels);
		const int32 X1 = FMath::Clamp(FMath::CeilToInt32((FMath::Max(From.X, To.X) + 3.0) / ToPhone.X), 0, FramePixels);
		const int32 Y0 = FMath::Clamp(FMath::FloorToInt32((FMath::Min(From.Y, To.Y) - 3.0) / ToPhone.Y), 0, FramePixels);
		const int32 Y1 = FMath::Clamp(FMath::CeilToInt32((FMath::Max(From.Y, To.Y) + 3.0) / ToPhone.Y), 0, FramePixels);
		for (int32 Y = Y0; Y < Y1; ++Y)
		{
			for (int32 X = X0; X < X1; ++X)
			{
				const FVector2D Point((X + 0.5) * ToPhone.X, (Y + 0.5) * ToPhone.Y);
				FColor& Pixel = Pixels[Y * FramePixels + X];
				if (Pixel.A > 0 && Pixel.R < 20)
				{
					continue; // only the glass is broken
				}
				const double Light = FMath::Clamp(1.1 - FindSegmentDistance(Point, From, To), 0.0, 1.0);
				const uint8 Alpha = static_cast<uint8>(135.0 * Light);
				if (Alpha > Pixel.A)
				{
					Pixel = FColor(214, 224, 235, Alpha);
				}
			}
		}
	}
	Frame.Reset(AutoMaterials::MakePicture(MoveTemp(Pixels), FramePixels));

	Pixels.SetNumUninitialized(DotPixels * DotPixels);
	for (int32 Y = 0; Y < DotPixels; ++Y)
	{
		for (int32 X = 0; X < DotPixels; ++X)
		{
			const double Out = FVector2D(X + 0.5 - 0.5 * DotPixels, Y + 0.5 - 0.5 * DotPixels).Size();
			Pixels[Y * DotPixels + X] = FColor(255, 255, 255, static_cast<uint8>(255.0 * FMath::Clamp(0.5 * DotPixels - 0.5 - Out, 0.0, 1.0)));
		}
	}
	Dot.Reset(AutoMaterials::MakePicture(MoveTemp(Pixels), DotPixels));

	// ---- Kevin's photos ----
	const FBlob Thumb[] = {
		{ FVector2D(0.4, 0.62), FVector2D(0.09, 0.05), FVector(38.0, 34.0, 32.0) },
		{ FVector2D(0.47, 0.6), FVector2D(0.03, 0.03), FVector(210.0, 206.0, 200.0) },
		{ FVector2D(0.98, 0.72), FVector2D(0.4, 0.46), FVector(214.0, 140.0, 112.0) },
	};
	Photos[0].Reset(MakeBlurredPhoto(FVector(52.0, 60.0, 78.0), FVector(54.0, 70.0, 40.0), MakeArrayView(Thumb)));
	const FBlob Fire[] = {
		{ FVector2D(0.52, 0.74), FVector2D(0.16, 0.2), FVector(28.0, 44.0, 34.0) },
		{ FVector2D(0.5, 0.42), FVector2D(0.2, 0.26), FVector(238.0, 104.0, 22.0) },
		{ FVector2D(0.52, 0.48), FVector2D(0.09, 0.15), FVector(255.0, 226.0, 130.0) },
		{ FVector2D(0.42, 0.12), FVector2D(0.34, 0.14), FVector(52.0, 46.0, 46.0) },
	};
	Photos[1].Reset(MakeBlurredPhoto(FVector(20.0, 22.0, 36.0), FVector(48.0, 44.0, 46.0), MakeArrayView(Fire)));
	const FBlob Selfie[] = {
		{ FVector2D(0.42, 0.62), FVector2D(0.42, 0.52), FVector(222.0, 160.0, 130.0) },
		{ FVector2D(0.42, 0.06), FVector2D(0.44, 0.16), FVector(120.0, 82.0, 40.0) },
		{ FVector2D(0.24, 0.4), FVector2D(0.07, 0.04), FVector(40.0, 34.0, 36.0) },
		{ FVector2D(0.6, 0.38), FVector2D(0.07, 0.04), FVector(40.0, 34.0, 36.0) },
		{ FVector2D(0.42, 0.84), FVector2D(0.16, 0.05), FVector(120.0, 40.0, 44.0) },
	};
	Photos[2].Reset(MakeBlurredPhoto(FVector(150.0, 176.0, 206.0), FVector(120.0, 124.0, 120.0), MakeArrayView(Selfie)));
	const FBlob Goat[] = {
		{ FVector2D(0.5, 0.86), FVector2D(0.7, 0.24), FVector(172.0, 44.0, 40.0) },
		{ FVector2D(0.56, 0.5), FVector2D(0.15, 0.09), FVector(238.0, 234.0, 224.0) },
		{ FVector2D(0.38, 0.4), FVector2D(0.06, 0.06), FVector(232.0, 226.0, 214.0) },
		{ FVector2D(0.48, 0.63), FVector2D(0.02, 0.08), FVector(214.0, 206.0, 196.0) },
		{ FVector2D(0.65, 0.63), FVector2D(0.02, 0.08), FVector(214.0, 206.0, 196.0) },
	};
	Photos[3].Reset(MakeBlurredPhoto(FVector(120.0, 160.0, 204.0), FVector(168.0, 188.0, 206.0), MakeArrayView(Goat)));
}

// ---------------------------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------------------------

void FPhoneScreen::Write(const FString& Text, const FLinearColor& Color, float X, float Y, float Size, EAlign Align)
{
	if (Text.IsEmpty())
	{
		return;
	}
	const float Scale = Size * Unit / FontHeight;
	const float Shift = Align == EAlign::Left ? 0.f : (Align == EAlign::Middle ? 0.5f : 1.f) * Measure(Text, Size);
	Hud->DrawText(Text, Color, (X - Shift) * Unit, Y * Unit, Font, Scale);
}

float FPhoneScreen::Measure(const FString& Text, float Size)
{
	float TextWidth = 0.f;
	float TextHeight = 0.f;
	Hud->GetTextSize(Text, TextWidth, TextHeight, Font, Size * Unit / FontHeight);
	return TextWidth / Unit;
}

const TArray<FString>& FPhoneScreen::Wrap(const FString& Text, float Width, float Size)
{
	const FWrapped* Known = Wrapped.FindByPredicate([&](const FWrapped& Each) { return Each.Width == Width && Each.Size == Size && Each.Text == Text; });
	if (Known)
	{
		return Known->Lines;
	}
	FWrapped New;
	New.Text = Text;
	New.Width = Width;
	New.Size = Size;
	TArray<FString> Words;
	Text.ParseIntoArray(Words, TEXT(" "));
	FString Line;
	for (const FString& Word : Words)
	{
		const FString Longer = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
		if (!Line.IsEmpty() && Measure(Longer, Size) > Width)
		{
			New.Lines.Add(Line);
			Line = Word;
		}
		else
		{
			Line = Longer;
		}
	}
	if (!Line.IsEmpty())
	{
		New.Lines.Add(Line);
	}
	if (Wrapped.Num() < MostWrapped)
	{
		Wrapped.Add(MoveTemp(New));
		return Wrapped.Last().Lines;
	}
	NextWrapped = (NextWrapped + 1) % MostWrapped;
	Wrapped[NextWrapped] = MoveTemp(New);
	return Wrapped[NextWrapped].Lines;
}

FString FPhoneScreen::Shorten(const FString& Text, float Width, float Size)
{
	const TArray<FString>& Lines = Wrap(Text, Width - Measure(TEXT("..."), Size), Size);
	return Lines.Num() < 2 ? Text : Lines[0] + TEXT("...");
}

void FPhoneScreen::Picture(const TStrongObjectPtr<UTexture2D>& What, float X, float Y, float Width, float Height, const FLinearColor& Color)
{
	if (What.IsValid())
	{
		Hud->DrawTexture(What.Get(), X * Unit, Y * Unit, Width * Unit, Height * Unit, 0.f, 0.f, 1.f, 1.f, Color, BLEND_Translucent);
	}
}

void FPhoneScreen::Box(const FLinearColor& Color, float X, float Y, float Width, float Height)
{
	Hud->DrawRect(Color, X * Unit, Y * Unit, Width * Unit, Height * Unit);
}

void FPhoneScreen::DrawFace(EContact Who, float X, float Y, float Size)
{
	Picture(Dot, X, Y, Size, Size, PhoneLines::GetColor(Who));
	const FString Name = PhoneLines::GetName(Who);
	Write(Name.Left(1), PhoneWhite, X + 0.5f * Size, Y + 0.17f * Size, 0.6f * Size, EAlign::Middle);
}

void FPhoneScreen::DrawBadge(int32 Num, float X, float Y)
{
	if (Num > 0)
	{
		Picture(Dot, X - 13.f, Y - 13.f, 26.f, 26.f, PhoneRed);
		Write(Num > 9 ? FString(TEXT("9+")) : FString::Printf(TEXT("%d"), Num), PhoneWhite, X, Y - 10.f, 18.f, EAlign::Middle);
	}
}

void FPhoneScreen::DrawButton(const TCHAR* Text, float Y, bool bChosen)
{
	Box(bChosen ? PhoneGold : PhoneRow, Left + PhoneMargin, Y, PhoneInside, 46.f);
	Write(Text, bChosen ? PhoneDark : PhoneWhite, Left + 0.5f * GlassWide, Y + 11.f, 21.f, EAlign::Middle);
}

void FPhoneScreen::DrawHeader(const FString& Title, const FLinearColor& Color)
{
	Box(Color, Left, Top, GlassWide, HeaderHigh);
	Write(Title, PhoneWhite, Left + PhoneMargin, Top + 48.f, 27.f);
}

void FPhoneScreen::DrawFooter(const TCHAR* Text)
{
	Box(PhoneDark, Left, Top + GlassHigh - FooterHigh, GlassWide, FooterHigh);
	Write(Text, PhoneGrey, Left + 0.5f * GlassWide, Top + GlassHigh - 34.f, 16.f, EAlign::Middle);
}

void FPhoneScreen::DrawAppIcon(EPhoneApp App, float X, float Y)
{
	constexpr float Size = 52.f;
	const FLinearColor Colors[] = { PhoneRow, FLinearColor(0.02f, 0.35f, 0.1f), PhoneRow, PhoneRed, PhoneRed, FLinearColor(0.32f, 0.42f, 0.2f), PhoneBlue, FLinearColor(0.16f, 0.16f, 0.19f), FLinearColor(0.09f, 0.1f, 0.12f), FLinearColor(0.42f, 0.13f, 0.01f), FLinearColor(0.01f, 0.3f, 0.3f) };
	Box(Colors[static_cast<int32>(App)], X, Y, Size, Size);
	switch (App)
	{
	case EPhoneApp::Messages:
		// A speech bubble
		Box(PhoneWhite, X + 10.f, Y + 12.f, 32.f, 21.f);
		Box(PhoneWhite, X + 15.f, Y + 33.f, 8.f, 7.f);
		break;

	case EPhoneApp::Live:
		Picture(Dot, X + 11.f, Y + 11.f, 30.f, 30.f, PhoneWhite);
		Picture(Dot, X + 18.f, Y + 18.f, 16.f, 16.f, PhoneRed);
		break;

	case EPhoneApp::Map:
		// Two streets and where he is
		Box(PhoneWhite, X + 17.f, Y, 6.f, Size);
		Box(PhoneWhite, X, Y + 31.f, Size, 6.f);
		Picture(Dot, X + 27.f, Y + 9.f, 16.f, 16.f, PhoneRed);
		break;

	case EPhoneApp::Bank:
		Write(TEXT("CHF"), PhoneWhite, X + 0.5f * Size, Y + 14.f, 23.f, EAlign::Middle);
		break;

	case EPhoneApp::Settings:
		// Three sliders
		for (int32 Slider = 0; Slider < 3; ++Slider)
		{
			const float Knob = Slider == 1 ? 27.f : 13.f + 3.f * Slider;
			Box(PhoneGrey, X + 9.f, Y + 14.f + 11.f * Slider, 34.f, 3.f);
			Picture(Dot, X + Knob, Y + 10.5f + 11.f * Slider, 10.f, 10.f, PhoneWhite);
		}
		break;

	case EPhoneApp::Fit:
		// Dumbbell
		Box(PhoneWhite, X + 14.f, Y + 24.f, 24.f, 5.f);
		Box(PhoneWhite, X + 10.f, Y + 14.f, 7.f, 25.f);
		Box(PhoneWhite, X + 35.f, Y + 14.f, 7.f, 25.f);
		Box(PhoneWhite, X + 5.f, Y + 19.f, 4.f, 15.f);
		Box(PhoneWhite, X + 43.f, Y + 19.f, 4.f, 15.f);
		break;

	case EPhoneApp::CarCheck:
		// A car from the side
		Box(PhoneWhite, X + 8.f, Y + 24.f, 36.f, 11.f);
		Box(PhoneWhite, X + 15.f, Y + 15.f, 20.f, 9.f);
		Box(Colors[9], X + 18.f, Y + 17.f, 6.f, 6.f);
		Box(Colors[9], X + 26.f, Y + 17.f, 6.f, 6.f);
		Picture(Dot, X + 11.f, Y + 29.f, 11.f, 11.f, PhoneDark);
		Picture(Dot, X + 30.f, Y + 29.f, 11.f, 11.f, PhoneDark);
		break;

	default:
		// A floppy disk. Kids think it is a vending machine
		Box(PhoneWhite, X + 11.f, Y + 11.f, 30.f, 30.f);
		Box(Colors[7], X + 18.f, Y + 11.f, 16.f, 10.f);
		Box(Colors[7], X + 16.f, Y + 27.f, 20.f, 14.f);
		break;
	}
}

// ---------------------------------------------------------------------------------------------
// The picture
// ---------------------------------------------------------------------------------------------

void FPhoneScreen::Draw(AHUD& NewHud, const AHasanCharacter& Hasan, bool bOnFoot, UFont* NewFont, float NewFontHeight, float NewUnit, float NewWide)
{
	if (!NewFont || NewFontHeight <= 0.f)
	{
		return;
	}
	if (!bHasPictures)
	{
		MakePictures();
	}
	if (Unit != NewUnit)
	{
		Wrapped.Reset(); // another window, other widths
		NextWrapped = 0;
	}
	Hud = &NewHud;
	Font = NewFont;
	FontHeight = NewFontHeight;
	Unit = NewUnit;
	Wide = NewWide;
	Now = Hud->GetWorld()->GetRealTimeSeconds();

	DrawLiveTag(Hasan);
	DrawNews(*Hasan.Phone, bOnFoot);
	if (Hasan.Phone->GetShown() > 0.f)
	{
		DrawPhone(Hasan);
	}
	Hud = nullptr;
}

void FPhoneScreen::DrawLiveTag(const AHasanCharacter& Hasan)
{
	if (!Hasan.Live->IsStreamed() || Hasan.GetDownTime() >= 0.f)
	{
		return;
	}
	const FString Text = FString::Printf(TEXT("%s watch you on Tsüri Live"), *ToSwissNumber(Hasan.Live->GetViewers()));
	const float Right = Wide - 240.f;
	const float Width = Measure(Text, 23.f);
	Box(FLinearColor(0.f, 0.f, 0.f, 0.55f), Right - Width - 76.f, 86.f, Width + 86.f, 34.f);
	Box(FLinearColor(PhoneRed.R, PhoneRed.G, PhoneRed.B, FMath::Fmod(Now, 1.2f) < 0.8f ? 1.f : 0.5f), Right - Width - 70.f, 91.f, 58.f, 24.f);
	Write(TEXT("LIVE"), PhoneWhite, Right - Width - 41.f, 93.f, 20.f, EAlign::Middle);
	Write(Text, PhoneWhite, Right, 91.f, 23.f, EAlign::Right);
}

void FPhoneScreen::DrawNews(const UHasanPhoneComponent& Phone, bool bOnFoot)
{
	EContact Who = EContact::Mama;
	float Shown = 0.f;
	const FPhoneMessage* Message = Phone.IsOpen() ? nullptr : Phone.GetNews(Who, Shown);
	if (!Message)
	{
		return;
	}
	constexpr float Width = 430.f;
	const float Height = bOnFoot ? 112.f : 88.f;
	const float X = Wide - (Width + 36.f) * Shown;
	const float Y = 1080.f - 60.f - Height;
	Box(FLinearColor(0.008f, 0.009f, 0.012f, 0.86f), X, Y, Width, Height);
	Box(PhoneLines::GetColor(Who), X, Y, 5.f, Height);
	DrawFace(Who, X + 18.f, Y + 16.f, 54.f);
	Write(PhoneLines::GetName(Who), PhoneWhite, X + 86.f, Y + 12.f, 25.f);
	Write(Message->Hour, PhoneGrey, X + Width - 14.f, Y + 15.f, 18.f, EAlign::Right);
	const FString Text = Message->Voice > 0 ? FString::Printf(TEXT("Voice note, %d:%02d"), Message->Voice / 60, Message->Voice % 60) : Shorten(Message->Text, Width - 104.f, 21.f);
	Write(Text, FLinearColor(0.75f, 0.75f, 0.76f, 1.f), X + 86.f, Y + 44.f, 21.f);
	if (bOnFoot)
	{
		Write(TEXT("Arrow up / D-pad up: read it"), PhoneGold, X + 86.f, Y + 78.f, 18.f);
	}
}

void FPhoneScreen::DrawPhone(const AHasanCharacter& Hasan)
{
	const UHasanPhoneComponent& Phone = *Hasan.Phone;
	const float Shown = FMath::SmoothStep(0.f, 1.f, Phone.GetShown());
	const float X = Wide - PhoneWide - 70.f;
	const float Y = 1080.f - (PhoneHigh + 34.f) * Shown;
	Left = X + PhoneEdge;
	Top = Y + PhoneEdge;
	Box(PhoneDark, Left, Top, GlassWide, GlassHigh);
	switch (Phone.GetApp())
	{
	case EPhoneApp::Home:
		DrawHome(Hasan);
		break;
	case EPhoneApp::Messages:
		DrawList(Phone);
		break;
	case EPhoneApp::Chat:
		DrawChat(Phone);
		break;
	case EPhoneApp::Live:
		DrawFeed(Hasan);
		break;
	case EPhoneApp::Stream:
		DrawStream(Hasan);
		break;
	case EPhoneApp::Map:
		DrawMap(Hasan);
		break;
	case EPhoneApp::Bank:
		DrawBank(Hasan);
		break;
	case EPhoneApp::Save:
		DrawSave(Phone);
		break;
	case EPhoneApp::Settings:
		DrawSettings(Phone);
		break;
	case EPhoneApp::CarCheck:
		DrawCarCheck(Phone);
		break;
	case EPhoneApp::Fit:
		DrawFit(Hasan);
		break;
	}
	// Time, and the battery of somebody who never charges it
	Write(UHasanPhoneComponent::GetHourText(Hud->GetWorld()), PhoneWhite, Left + 26.f, Top + 9.f, 19.f);
	Write(TEXT("11 %"), PhoneRed, Left + GlassWide - 26.f, Top + 9.f, 19.f, EAlign::Right);
	Picture(Frame, X, Y, PhoneWide, PhoneHigh, FLinearColor::White);
}

void FPhoneScreen::DrawHome(const AHasanCharacter& Hasan)
{
	const UHasanPhoneComponent& Phone = *Hasan.Phone;
	const float Middle = Left + 0.5f * GlassWide;
	Box(FLinearColor(0.012f, 0.03f, 0.055f, 1.f), Left, Top, GlassWide, 200.f);
	Write(UHasanPhoneComponent::GetHourText(Hud->GetWorld()), PhoneWhite, Middle, Top + 58.f, 74.f, EAlign::Middle);
	Write(UHasanPhoneComponent::FindPlaceName(Hud->GetWorld(), Hasan.GetActorLocation()), FLinearColor(0.7f, 0.72f, 0.75f, 1.f), Middle, Top + 144.f, 22.f, EAlign::Middle);

	const TCHAR* const Names[] = { TEXT(""), TEXT("Messages"), TEXT(""), TEXT("Tsüri Live"), TEXT(""), TEXT("Map"), TEXT("SchickGäld"), TEXT("Save the game"), TEXT("Settings"), TEXT("OccasionCheck"), TEXT("HasanFit") };
	constexpr float RowHigh = 58.f;
	for (int32 Index = 0; Index < UHasanPhoneComponent::NumHomeRows; ++Index)
	{
		const EPhoneApp App = UHasanPhoneComponent::GetHomeApp(Index);
		const float Y = Top + 208.f + RowHigh * Index;
		const bool bChosen = Index == Phone.GetRow();
		Box(bChosen ? PhoneGold : PhoneRow, Left + 10.f, Y, GlassWide - 20.f, RowHigh - 4.f);
		DrawAppIcon(App, Left + 18.f, Y + 1.f);
		Write(Names[static_cast<int32>(App)], bChosen ? PhoneDark : PhoneWhite, Left + 88.f, Y + 12.f, 26.f);
		DrawBadge(App == EPhoneApp::Messages ? Phone.CountUnread() : App == EPhoneApp::Live ? Hasan.Live->GetNumNew() : 0, Left + GlassWide - 40.f, Y + 26.f);
	}
	DrawFooter(TEXT("A / click: open     B / right click: away"));
}

void FPhoneScreen::DrawList(const UHasanPhoneComponent& Phone)
{
	constexpr float RowHigh = 84.f;
	for (int32 Index = 0; Index < PhoneLines::NumContacts; ++Index)
	{
		const EContact Who = static_cast<EContact>(Index);
		const FPhoneChat& Chat = Phone.GetChat(Who);
		const float Y = Top + HeaderHigh + 8.f + RowHigh * Index;
		const bool bChosen = Index == Phone.GetRow();
		if (bChosen)
		{
			Box(FLinearColor(0.09f, 0.095f, 0.115f, 1.f), Left, Y, GlassWide, RowHigh - 4.f);
			Box(PhoneGold, Left, Y, 5.f, RowHigh - 4.f);
		}
		DrawFace(Who, Left + 18.f, Y + 17.f, 54.f);
		const bool bFamily = Who == EContact::Mama && Phone.IsFamilyIn();
		Write(bFamily ? TEXT("Family Ademi (44)") : PhoneLines::GetName(Who), PhoneWhite, Left + 86.f, Y + 15.f, 24.f);
		if (Chat.Messages.Num() > 0)
		{
			const FPhoneMessage& Last = Chat.Messages.Last();
			const FString Text = Last.bMine ? TEXT("You: ") + Last.Text : Last.Voice > 0 ? FString(TEXT("Voice note")) : Last.Text;
			Write(Shorten(Text, GlassWide - 130.f, 19.f), Chat.Unread > 0 ? PhoneWhite : PhoneGrey, Left + 86.f, Y + 47.f, 19.f);
		}
		DrawBadge(Chat.Unread, Left + GlassWide - 26.f, Y + 30.f);
	}
	DrawHeader(TEXT("Messages"), FLinearColor(0.012f, 0.09f, 0.035f, 1.f));
	DrawFooter(TEXT("A / click: open     B / right click: back"));
}

float FPhoneScreen::DrawMessage(const FPhoneMessage& Message, float Bottom, float Highest)
{
	constexpr float Size = 20.f;
	constexpr float LineHigh = 24.f;
	constexpr float Widest = 262.f;
	constexpr float PhotoSize = 196.f;
	const TArray<FString> Lines = Wrap(Message.Text, Widest - 24.f, Size);
	const bool bPhoto = Message.Photo != EKevinPhoto::None;
	const float Voice = Message.Voice > 0 ? 42.f : 0.f;
	const float Height = LineHigh * Lines.Num() + 36.f + Voice + (bPhoto ? PhotoSize + 8.f : 0.f);
	const float Y = Bottom - Height;
	if (Y < Highest)
	{
		return Y;
	}
	float Width = bPhoto || Voice > 0.f ? PhotoSize + 24.f : 74.f;
	for (const FString& Line : Lines)
	{
		Width = FMath::Max(Width, Measure(Line, Size) + 24.f);
	}
	const float X = Message.bMine ? Left + GlassWide - 12.f - Width : Left + 12.f;
	Box(Message.bMine ? FLinearColor(0.015f, 0.11f, 0.045f, 1.f) : FLinearColor(0.045f, 0.048f, 0.06f, 1.f), X, Y, Width, Height - 6.f);
	float Inside = Y + 7.f;
	if (Voice > 0.f)
	{
		// The button to play it, and what her voice looks like: loud
		Picture(Dot, X + 10.f, Inside + 2.f, 30.f, 30.f, PhoneGold);
		Box(PhoneDark, X + 20.f, Inside + 10.f, 4.f, 14.f);
		Box(PhoneDark, X + 27.f, Inside + 10.f, 4.f, 14.f);
		for (int32 Bar = 0; Bar < 24; ++Bar)
		{
			const float Loud = 0.45f + 0.55f * FMath::Abs(FMath::Sin(Bar * 1.7f + Message.Voice) * FMath::Sin(Bar * 0.45f + 0.3f * Message.Voice));
			Box(PhoneWhite, X + 50.f + 5.f * Bar, Inside + 17.f - 13.f * Loud, 3.f, 26.f * Loud);
		}
		Write(FString::Printf(TEXT("%d:%02d"), Message.Voice / 60, Message.Voice % 60), PhoneGrey, X + 176.f, Inside + 8.f, 17.f);
		Inside += Voice;
	}
	if (bPhoto)
	{
		Picture(Photos[FMath::Clamp(static_cast<int32>(Message.Photo) - 1, 0, 3)], X + 12.f, Inside + 2.f, PhotoSize, PhotoSize, FLinearColor::White);
		Inside += PhotoSize + 8.f;
	}
	for (const FString& Line : Lines)
	{
		Write(Line, PhoneWhite, X + 12.f, Inside, Size);
		Inside += LineHigh;
	}
	Write(Message.Hour, PhoneGrey, X + Width - 9.f, Inside, 15.f, EAlign::Right);
	return Y;
}

void FPhoneScreen::DrawChat(const UHasanPhoneComponent& Phone)
{
	const EContact Who = Phone.GetPartner();
	const FPhoneChat& Chat = Phone.GetChat(Who);
	TArray<const FPhoneReply*> Replies;
	Phone.GetReplies(Who, Replies);
	float Bottom = Top + GlassHigh - FooterHigh - 8.f - 52.f * Replies.Num();
	for (int32 Index = 0; Index < Replies.Num(); ++Index)
	{
		DrawButton(Replies[Index]->Text, Bottom + 2.f + 52.f * Index, Index == Phone.GetRow());
	}
	Bottom -= 6.f;
	const float Highest = Top + HeaderHigh + 6.f;
	for (int32 Index = Chat.Messages.Num() - 1; Index >= 0 && Bottom > Highest; --Index)
	{
		Bottom = DrawMessage(Chat.Messages[Index], Bottom, Highest);
	}
	const bool bFamily = Who == EContact::Mama && Phone.IsFamilyIn();
	const FLinearColor Color = PhoneLines::GetColor(Who);
	DrawHeader(bFamily ? TEXT("Family Ademi (44)") : PhoneLines::GetName(Who), FLinearColor(0.35f * Color.R, 0.35f * Color.G, 0.35f * Color.B, 1.f));
	DrawFooter(Replies.Num() > 0 ? TEXT("A / click: answer     B / right click: back") : TEXT("B / right click: back"));
}

float FPhoneScreen::DrawComment(const FLiveComment& Comment, float Y, float Lowest)
{
	const TArray<FString> Lines = Wrap(Comment.Text, PhoneInside, 18.f);
	const float Height = 20.f + 21.f * Lines.Num() + 5.f;
	if (Y + Height > Lowest)
	{
		return Lowest;
	}
	Write(Comment.User, PhoneGold, Left + PhoneMargin, Y, 16.f);
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		Write(Lines[Index], FLinearColor(0.78f, 0.78f, 0.8f, 1.f), Left + PhoneMargin, Y + 19.f + 21.f * Index, 18.f);
	}
	return Y + Height;
}

void FPhoneScreen::DrawFeed(const AHasanCharacter& Hasan)
{
	const int32 Index = Hasan.Phone->GetRow();
	const FLivePost* Post = Hasan.Live->GetPost(Index);
	DrawHeader(TEXT("Tsüri Live"), FLinearColor(0.28f, 0.012f, 0.02f, 1.f));
	Write(FString::Printf(TEXT("%d / %d"), Post ? Index + 1 : 0, Hasan.Live->CountPosts()), PhoneWhite, Left + GlassWide - PhoneMargin, Top + 54.f, 20.f, EAlign::Right);
	float Y = Top + HeaderHigh;
	if (Post)
	{
		if (Post->Clip.Num() > 0)
		{
			// Again and again, as they do
			const int32 Number = FMath::FloorToInt32(Now * UTsueriLiveComponent::ClipPace) % (Post->Clip.Num() + 3);
			UTexture* Shot = Post->Clip[FMath::Min(Number, Post->Clip.Num() - 1)].Get();
			Hud->DrawTexture(Shot, Left * Unit, Y * Unit, GlassWide * Unit, ClipHigh * Unit, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Opaque);
			Y += ClipHigh;
			Box(PhoneGrey, Left, Y - 4.f, GlassWide, 4.f);
			Box(PhoneRed, Left, Y - 4.f, GlassWide * FMath::Min(1.f, static_cast<float>(Number + 1) / Post->Clip.Num()), 4.f);
		}
		Y += 10.f;
		Write(Post->User, PhoneWhite, Left + PhoneMargin, Y, 21.f);
		Write(FString::Printf(TEXT("%s, %s"), *Post->Place, *Post->Hour), PhoneGrey, Left + GlassWide - PhoneMargin, Y + 3.f, 17.f, EAlign::Right);
		Y += 28.f;
		const TArray<FString> Lines = Wrap(Post->Text, PhoneInside, 21.f);
		for (const FString& Line : Lines)
		{
			Write(Line, PhoneWhite, Left + PhoneMargin, Y, 21.f);
			Y += 25.f;
		}
		Write(FString::Printf(TEXT("%s likes"), *ToSwissNumber(Post->GetLikes())), FLinearColor(0.9f, 0.25f, 0.28f, 1.f), Left + PhoneMargin, Y + 2.f, 18.f);
		Y += 28.f;
		Box(PhoneRow, Left + PhoneMargin, Y, PhoneInside, 2.f);
		Y += 8.f;
		const float Lowest = Top + GlassHigh - FooterHigh;
		for (int32 Number = 0; Number < Post->GetNumComments() && Y < Lowest; ++Number)
		{
			Y = DrawComment(Post->Comments[Number], Y, Lowest);
		}
	}
	DrawFooter(TEXT("Up / down: next post     B / right click: back"));
}

void FPhoneScreen::DrawStream(const AHasanCharacter& Hasan)
{
	const UTsueriLiveComponent& Live = *Hasan.Live;
	DrawHeader(TEXT("Tsüri Live"), FLinearColor(0.28f, 0.012f, 0.02f, 1.f));
	Box(PhoneRed, Left + GlassWide - PhoneMargin - 56.f, Top + 51.f, 56.f, 26.f);
	Write(TEXT("LIVE"), PhoneWhite, Left + GlassWide - PhoneMargin - 28.f, Top + 54.f, 20.f, EAlign::Middle);
	float Y = Top + HeaderHigh;
	if (UTexture* Shot = Live.GetStreamPicture())
	{
		Hud->DrawTexture(Shot, Left * Unit, Y * Unit, GlassWide * Unit, ClipHigh * Unit, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Opaque);
	}
	Y += ClipHigh + 10.f;
	Write(Live.GetStreamer(), PhoneWhite, Left + PhoneMargin, Y, 21.f);
	Write(FString::Printf(TEXT("%s watching"), *ToSwissNumber(Live.GetViewers())), PhoneGrey, Left + GlassWide - PhoneMargin, Y + 2.f, 18.f, EAlign::Right);
	Y += 28.f;
	Write(TEXT("As long as they see you, the police know where you are."), PhoneGold, Left + PhoneMargin, Y, 14.5f);
	Y += 24.f;
	const float Lowest = Top + GlassHigh - FooterHigh;
	for (int32 Index = Live.GetStreamChat().Num() - 1; Index >= 0 && Y < Lowest; --Index)
	{
		Y = DrawComment(Live.GetStreamChat()[Index], Y, Lowest);
	}
	DrawFooter(TEXT("A / click: all posts     B / right click: back"));
}

void FPhoneScreen::DrawMap(const AHasanCharacter& Hasan)
{
	const float Y = Top + HeaderHigh;
	const float Height = GlassHigh - HeaderHigh - FooterHigh;
	const FBox2D Area(FVector2D(Left * Unit, Y * Unit), FVector2D((Left + GlassWide) * Unit, (Y + Height) * Unit));
	const FPhoneMapDrawer& Drawer = UHasanPhoneComponent::GetMapDrawer();
	if (!Drawer || !Drawer(*Hud, Area, Hasan.Phone->GetMapWidth()))
	{
		Write(TEXT("No reception"), PhoneWhite, Left + 0.5f * GlassWide, Y + 0.42f * Height, 26.f, EAlign::Middle);
		Write(TEXT("Try it at the window."), PhoneGrey, Left + 0.5f * GlassWide, Y + 0.42f * Height + 36.f, 19.f, EAlign::Middle);
	}
	DrawHeader(UHasanPhoneComponent::FindPlaceName(Hud->GetWorld(), Hasan.GetActorLocation()), FLinearColor(0.05f, 0.08f, 0.025f, 1.f));
	DrawFooter(TEXT("Up / down: zoom     B / right click: back"));
}

void FPhoneScreen::DrawBank(const AHasanCharacter& Hasan)
{
	const UHasanWalletComponent& Wallet = *Hasan.Wallet;
	DrawHeader(TEXT("SchickGäld"), PhoneBlue);
	const float X = Left + PhoneMargin;
	float Y = Top + HeaderHigh + 24.f;
	Write(TEXT("Wage account"), PhoneGrey, X, Y, 19.f);
	Write(UHasanWalletComponent::ToText(Wallet.GetAccount()), PhoneWhite, X, Y + 22.f, 44.f);
	Y += 92.f;
	Write(TEXT("In your pocket"), PhoneGrey, X, Y, 19.f);
	Write(UHasanWalletComponent::ToText(Wallet.GetCash()), PhoneWhite, X, Y + 22.f, 30.f);
	Y += 76.f;
	Write(TEXT("Open fines"), PhoneGrey, X, Y, 19.f);
	Write(UHasanWalletComponent::ToText(Wallet.GetUnpaid()), Wallet.GetUnpaid() > 0 ? PhoneRed : PhoneWhite, X, Y + 22.f, 30.f);
	Y += 84.f;
	DrawButton(TEXT("Pay the open fines"), Y, true);
	Y += 64.f;
	const TArray<FString> Lines = Wrap(Hasan.Phone->GetAnswer(), PhoneInside, 21.f);
	for (const FString& Line : Lines)
	{
		Write(Line, PhoneGold, X, Y, 21.f);
		Y += 26.f;
	}
	DrawFooter(TEXT("A / click: pay     B / right click: back"));
}

void FPhoneScreen::DrawSave(const UHasanPhoneComponent& Phone)
{
	DrawHeader(TEXT("Save the game"), FLinearColor(0.05f, 0.05f, 0.06f, 1.f));
	float Y = Top + HeaderHigh + 24.f;
	const TArray<FString> Lines = Wrap(TEXT("Hasan also saves by himself every few minutes, when nobody is after him."), PhoneInside, 21.f);
	for (const FString& Line : Lines)
	{
		Write(Line, PhoneGrey, Left + PhoneMargin, Y, 21.f);
		Y += 26.f;
	}
	Y += 18.f;
	DrawButton(TEXT("Save now"), Y, true);
	Write(Phone.GetAnswer(), PhoneGold, Left + 0.5f * GlassWide, Y + 66.f, 21.f, EAlign::Middle);
	DrawFooter(TEXT("A / click: save     B / right click: back"));
}

void FPhoneScreen::DrawSettings(const UHasanPhoneComponent& Phone)
{
	const UAutoPlayerSettings& Settings = *UAutoPlayerSettings::Get();
	DrawHeader(TEXT("Settings"), FLinearColor(0.05f, 0.05f, 0.06f, 1.f));
	constexpr float RowHigh = 51.f;
	float Y = Top + HeaderHigh + 6.f;
	for (int32 Index = 0; Index < UAutoPlayerSettings::NumSettings; ++Index, Y += RowHigh)
	{
		const ESetting Which = static_cast<ESetting>(Index);
		const bool bChosen = Index == Phone.GetRow();
		Box(bChosen ? PhoneGold : PhoneRow, Left + 10.f, Y, GlassWide - 20.f, RowHigh - 5.f);
		Write(UAutoPlayerSettings::GetTitle(Which), bChosen ? PhoneDark : PhoneWhite, Left + 22.f, Y + 11.f, 22.f);
		Write(Settings.GetChoice(Which), bChosen ? PhoneDark : FLinearColor(0.6f, 0.62f, 0.66f, 1.f), Left + GlassWide - 22.f, Y + 12.f, 20.f, EAlign::Right);
	}
	Y += 8.f;
	const TArray<FString> Lines = Wrap(Settings.GetHelp(static_cast<ESetting>(FMath::Min(Phone.GetRow(), UAutoPlayerSettings::NumSettings - 1))), PhoneInside, 19.f);
	for (const FString& Line : Lines)
	{
		Write(Line, PhoneGrey, Left + PhoneMargin, Y, 19.f);
		Y += 23.f;
	}
	if (static_cast<ESetting>(Phone.GetRow()) == ESetting::Colours)
	{
		// How it looks
		const EInk Inks[] = { EInk::Good, EInk::Bad, EInk::Mark, EInk::Breath };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			Box(Settings.GetInk(Inks[Index]), Left + PhoneMargin + 78.f * Index, Top + GlassHigh - FooterHigh - 24.f, 72.f, 14.f);
		}
	}
	DrawFooter(TEXT("A / click: change     B / right click: back"));
}

void FPhoneScreen::DrawFit(const AHasanCharacter& Hasan)
{
	const UHasanSkillsComponent& Skills = *Hasan.Skills;
	const bool bNumbers = Hasan.Phone->GetRow() == 1;
	DrawHeader(TEXT("HasanFit"), FLinearColor(0.005f, 0.12f, 0.12f, 1.f));
	const float X = Left + PhoneMargin;
	float Y = Top + HeaderHigh + 16.f;
	if (!bNumbers)
	{
		const auto DrawBar = [&](const TCHAR* Name, float Part, const FLinearColor& Color)
		{
			Write(Name, PhoneWhite, X, Y, 22.f);
			Write(FString::Printf(TEXT("%d"), FMath::RoundToInt32(100.f * Part)), PhoneGrey, X + PhoneInside, Y, 22.f, EAlign::Right);
			Box(PhoneRow, X, Y + 29.f, PhoneInside, 14.f);
			Box(Color, X, Y + 29.f, FMath::Max(4.f, PhoneInside * Part), 14.f);
			Y += 62.f;
		};
		for (int32 Index = 0; Index < UHasanSkillsComponent::NumSkills; ++Index)
		{
			const ESkill Skill = static_cast<ESkill>(Index);
			DrawBar(UHasanSkillsComponent::GetName(Skill), Skills.Get(Skill), FLinearColor(0.02f, 0.55f, 0.5f, 1.f));
		}
		DrawBar(TEXT("Belly"), Hasan.Belly->GetBelly(), PhoneGold);
		const float Beers = Hasan.Drunk->GetBeers();
		const float Fat = Hasan.Belly->GetBelly();
		const TCHAR* const Advice = Beers > 1.5f ? TEXT("Heart rate: techno. Please sit down. Not in a car.")
			: Fat > 0.6f ? TEXT("Tip of the day: the kebab stand is also closed sometimes. Use that time.")
			: Skills.Get(ESkill::Stamina) > 0.6f ? TEXT("You ran more than 80 % of all apprentices. Mostly away from something.")
			: TEXT("Tip of the day: running away from the police counts as cardio.");
		for (const FString& Line : Wrap(Advice, PhoneInside, 19.f))
		{
			Write(Line, PhoneGrey, X, Y + 4.f, 19.f);
			Y += 23.f;
		}
		DrawFooter(TEXT("Up / down: the numbers     B / right click: back"));
		return;
	}

	const auto Get = [&Skills](EHasanCount What) { return Skills.GetCount(What); };
	const auto ToKm = [](double Metres) { return FString::Printf(TEXT("%.1f km"), Metres / 1000.0); };
	const auto ToNumber = [](double Number) { return ToSwissNumber(FMath::RoundToInt32(Number)); };
	int32 NumRamps = 0;
	const int32 NumDone = AStuntRamp::CountDone(Hasan.GetWorld(), NumRamps);
	const TPair<const TCHAR*, FString> Rows[] = {
		{ TEXT("Driven"), ToKm(Get(EHasanCount::MetresDriven)) },
		{ TEXT("Fastest"), FString::Printf(TEXT("%d km/h"), FMath::RoundToInt32(Get(EHasanCount::TopSpeed))) },
		{ TEXT("Parachute jumps"), FString::Printf(TEXT("%d"), FMath::RoundToInt32(Get(EHasanCount::ChuteJumps))) },
		{ TEXT("Good deeds"), ToNumber(Get(EHasanCount::GoodDeeds)) },
		{ TEXT("Longest jump"), FString::Printf(TEXT("%d m  (%d of %d ramps)"), FMath::RoundToInt32(Get(EHasanCount::LongestJump)), NumDone, NumRamps) },
		{ TEXT("On foot"), ToKm(Get(EHasanCount::MetresWalked)) },
		{ TEXT("Pedalled"), ToKm(Get(EHasanCount::MetresPedalled)) },
		{ TEXT("Swum"), ToKm(Get(EHasanCount::MetresSwum)) },
		{ TEXT("Cars \"borrowed\""), ToNumber(Get(EHasanCount::CarsStolen)) },
		{ TEXT("Windows broken"), ToNumber(Get(EHasanCount::Windows)) },
		{ TEXT("Bins knocked over"), ToNumber(Get(EHasanCount::Bins)) },
		{ TEXT("Bullets, hits"), ToNumber(Get(EHasanCount::Bullets)) + TEXT(", ") + ToNumber(Get(EHasanCount::Hits)) },
		{ TEXT("People who won't get up"), ToNumber(Get(EHasanCount::KnockedDown)) },
		{ TEXT("Kebabs and other meals"), ToNumber(Get(EHasanCount::Kebabs)) },
		{ TEXT("Beers"), ToNumber(Get(EHasanCount::Beers)) },
		{ TEXT("Fell on his face"), ToNumber(Get(EHasanCount::Falls)) },
		{ TEXT("Knocked out"), ToNumber(Get(EHasanCount::Knockouts)) },
		{ TEXT("Arrested"), ToNumber(Get(EHasanCount::Arrests)) },
		{ TEXT("Got away"), ToNumber(Get(EHasanCount::Escapes)) },
		{ TEXT("Money made"), UHasanWalletComponent::ToText(FMath::RoundToInt32(Get(EHasanCount::CashEarned))) },
		{ TEXT("Fines not paid"), UHasanWalletComponent::ToText(Hasan.Wallet->GetUnpaid()) } };
	for (const TPair<const TCHAR*, FString>& Row : Rows)
	{
		Write(Row.Key, PhoneGrey, X, Y, 20.f);
		Write(Row.Value, PhoneWhite, X + PhoneInside, Y, 20.f, EAlign::Right);
		Y += 27.f;
	}
	DrawFooter(TEXT("Up / down: the bars     B / right click: back"));
}

void FPhoneScreen::DrawFact(const TCHAR* Name, const FString& Value, const FLinearColor& Color, float Y)
{
	Box(PhoneRow, Left + PhoneMargin, Y + 31.f, PhoneInside, 2.f);
	Write(Name, PhoneGrey, Left + PhoneMargin, Y + 4.f, 20.f);
	Write(Value, Color, Left + GlassWide - PhoneMargin, Y + 3.f, 21.f, EAlign::Right);
}

void FPhoneScreen::DrawCarCheck(const UHasanPhoneComponent& Phone)
{
	const FLinearColor Orange(0.16f, 0.05f, 0.005f, 1.f);
	const AHasanCar* Car = Phone.GetChecked();
	float Y = Top + HeaderHigh + 18.f;
	DrawHeader(TEXT("OccasionCheck"), Orange);
	DrawFooter(TEXT("B / right click: back"));
	if (!Car)
	{
		const TArray<FString> Lines = Wrap(TEXT("Point the phone at a car. The app tells you what the seller does not."), PhoneInside, 22.f);
		for (const FString& Line : Lines)
		{
			Write(Line, PhoneGrey, Left + PhoneMargin, Y, 22.f);
			Y += 28.f;
		}
		return;
	}

	// ---- Four corners around the car itself ----
	const float Part = Phone.GetCheckPart();
	const FVector Middle = Hud->Project(Car->GetActorLocation());
	const FVector Above = Hud->Project(Car->GetActorLocation() + FVector(0.0, 0.0, 130.0));
	if (Middle.Z > 0.0 && Above.Z > 0.0)
	{
		const float Half = FMath::Clamp(1.5f * static_cast<float>(FMath::Abs(Middle.Y - Above.Y)) / Unit, 40.f, 420.f) * (1.35f - 0.35f * Part);
		const float X0 = static_cast<float>(Middle.X) / Unit;
		const float Y0 = static_cast<float>(Middle.Y) / Unit;
		const float Arm = 0.22f * Half;
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			const float SideX = Corner % 2 == 0 ? -1.f : 1.f;
			const float SideY = Corner < 2 ? -0.62f : 0.62f;
			const float CornerX = X0 + SideX * Half;
			const float CornerY = Y0 + SideY * Half;
			Box(PhoneGold, SideX < 0.f ? CornerX : CornerX - Arm, CornerY, Arm, 3.f);
			Box(PhoneGold, CornerX, SideY < 0.f ? CornerY : CornerY - Arm, 3.f, Arm);
		}
	}
	if (Part < 1.f)
	{
		Write(TEXT("Reading the car ..."), PhoneWhite, Left + PhoneMargin, Y, 22.f);
		Box(PhoneRow, Left + PhoneMargin, Y + 38.f, PhoneInside, 10.f);
		Box(PhoneGold, Left + PhoneMargin, Y + 38.f, PhoneInside * Part, 10.f);
		return;
	}

	const UAutoPlayerSettings& Settings = *UAutoPlayerSettings::Get();
	const FLinearColor Good = FLinearColor::White * 0.25f + Settings.GetInk(EInk::Good);
	const FLinearColor Bad = Settings.GetInk(EInk::Bad);
	const FCarFacts Facts = Car->GetFacts();
	Write(TEXT("Göppel R"), PhoneWhite, Left + PhoneMargin, Y - 6.f, 34.f);
	Write(FString::Printf(TEXT("%d, %s, %s km"), Facts.Year, Car->GetPaintName(), *ToSwissNumber(Facts.Kilometres)), PhoneGrey, Left + PhoneMargin, Y + 34.f, 20.f);
	Y += 74.f;
	Write(Facts.Value > 0 ? UHasanWalletComponent::ToText(Facts.Value) : FString(TEXT("Belongs to the police")), PhoneGold, Left + PhoneMargin, Y, Facts.Value > 0 ? 40.f : 27.f);
	Y += 58.f;
	const bool bWreck = Car->IsWrecked();
	DrawFact(TEXT("Body"), bWreck ? TEXT("scrap") : Facts.Damage > 0.6f ? TEXT("very bent") : Facts.Damage > 0.25f ? TEXT("bent") : Facts.Damage > 0.04f ? TEXT("scratched") : TEXT("good"), Facts.Damage > 0.25f ? Bad : Good, Y);
	DrawFact(TEXT("Tyres"), Facts.FlatTyres > 0 ? FString::Printf(TEXT("%d of 4 flat"), Facts.FlatTyres) : FString(TEXT("good")), Facts.FlatTyres > 0 ? Bad : Good, Y + 38.f);
	const TCHAR* const Locks[] = { TEXT("open"), TEXT("locked, old glass"), TEXT("locked, slim tool"), Phone.HasCloner() ? TEXT("locked, key cloned") : TEXT("needs a key cloner") };
	const bool bLocked = Facts.Lock != ECarLock::Open;
	DrawFact(TEXT("Doors"), Locks[static_cast<int32>(Facts.Lock)], bLocked ? Bad : Good, Y + 76.f);
	DrawFact(TEXT("Alarm"), Facts.bAlarm ? TEXT("yes, a loud one") : TEXT("no"), Facts.bAlarm ? Bad : Good, Y + 114.f);
	DrawFact(TEXT("Tracker"), Facts.bTracker ? TEXT("yes, Edi pays less") : TEXT("no"), Facts.bTracker ? Bad : Good, Y + 152.f);
	Y += 206.f;

	const TCHAR* Verdict = Car->IsOwnedByHasan() ? TEXT("Yours. The app offers its condolences.")
		: Facts.Value == 0 ? TEXT("Put the phone away. Slowly.")
		: bWreck ? TEXT("Edi: \"I pay you if you take it away.\"")
		: Facts.Kilometres > 300000 ? TEXT("The odometer has been to the moon. Almost.")
		: Facts.Kilometres < 100000 ? TEXT("Only driven to church. By a pensioner. In second gear.")
		: TEXT("Well looked after. By somebody else than Garage Bünzli.");
	const TArray<FString> Lines = Wrap(Verdict, PhoneInside, 20.f);
	for (const FString& Line : Lines)
	{
		Write(Line, PhoneGrey, Left + PhoneMargin, Y, 20.f);
		Y += 25.f;
	}
}
