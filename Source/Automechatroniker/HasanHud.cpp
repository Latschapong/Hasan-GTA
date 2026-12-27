// Grand Theft Automechatroniker

#include "HasanHud.h"
#include "HasanChute.h"
#include "HasanVelo.h"
#include "Haul.h"
#include "AutoMaterials.h"
#include "AutoModel.h"
#include "AutoPlayerSettings.h"
#include "Explosive.h"
#include "HasanBodyComponent.h"
#include "CarRadio.h"
#include "Citizen.h"
#include "CarNitrous.h"
#include "HasanCar.h"
#include "HasanCharacter.h"
#include "HasanHealth.h"
#include "HasanInstinct.h"
#include "HasanSwim.h"
#include "HasanMelee.h"
#include "HasanWallet.h"
#include "ListMenu.h"
#include "LootBag.h"
#include "Helicopter.h"
#include "Mission.h"
#include "Police.h"
#include "SprayCloud.h"
#include "StreetPeople.h"
#include "UsePlace.h"

#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"

namespace
{
	constexpr int32 HudIconSize = 256;
	constexpr int32 HudPieceSize = 512;
	constexpr int32 HudEdgesSize = 64;
	constexpr int32 HudStarSize = 96;
	/** The wheel on a screen with 1080 lines: outer radius, and the inner one as a part of it */
	constexpr float HudWheelRadius = 318.f;
	constexpr float HudWheelHole = 0.54f;

	const FLinearColor HudWhite(1.f, 1.f, 1.f, 0.95f);
	const FLinearColor HudDark(0.006f, 0.006f, 0.008f, 0.95f);
	/** What the settings say, asked again for every picture */
	FLinearColor HudGold(1.f, 0.62f, 0.06f, 1.f);
	FLinearColor HudRed(0.85f, 0.05f, 0.03f, 1.f);

	/** The model from its right side, in shades of grey: +X to the right, +Z up. */
	TArray<FColor> DrawSideView(const FAutoModel& Model, const TFunctionRef<bool(const FVector&)>& Wanted)
	{
		constexpr int32 Fine = 2;
		constexpr int32 Size = HudIconSize * Fine;
		TArray<float> Shades;
		TArray<double> Depths;
		Shades.Init(-1.f, Size * Size);
		Depths.Init(-1.0e9, Size * Size);

		const auto PointOf = [&Model](int32 Vertex)
		{
			return FVector(Model.Positions[3 * Vertex], Model.Positions[3 * Vertex + 1], Model.Positions[3 * Vertex + 2]) * Model.Scale;
		};
		FBox Bounds(ForceInit);
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const FVector Middle = Bounds.IsValid ? Bounds.GetCenter() : FVector::ZeroVector;
			const FVector Extent = Bounds.IsValid ? Bounds.GetExtent() : FVector::OneVector;
			const double PixelsPerCm = 0.47 * Size / FMath::Max(Extent.X, Extent.Z);
			for (int32 Section = 0; Section < Model.NumSections; ++Section)
			{
				const FAutoModelSection& Part = Model.Sections[Section];
				const FLinearColor Color = AutoModels::ToLinear(Part.Color);
				const float Light = 0.62f + 0.38f * FMath::Sqrt(FMath::Clamp((Color.R + Color.G + Color.B) / 1.5f, 0.f, 1.f));
				for (int32 Index = Part.FirstIndex; Index < Part.FirstIndex + Part.NumIndices; Index += 3)
				{
					FVector Corner[3];
					bool bWanted = true;
					for (int32 Side = 0; Side < 3; ++Side)
					{
						Corner[Side] = PointOf(Part.FirstVertex + Model.Indices[Index + Side]);
						bWanted &= Wanted(Corner[Side]);
					}
					if (!bWanted)
					{
						continue;
					}
					if (Pass == 0)
					{
						Bounds += Corner[0];
						Bounds += Corner[1];
						Bounds += Corner[2];
						continue;
					}
					FVector2D Dot[3];
					for (int32 Side = 0; Side < 3; ++Side)
					{
						Dot[Side] = FVector2D(0.5 * Size + (Corner[Side].X - Middle.X) * PixelsPerCm, 0.5 * Size - (Corner[Side].Z - Middle.Z) * PixelsPerCm);
					}
					const double Area = (Dot[1].X - Dot[0].X) * (Dot[2].Y - Dot[0].Y) - (Dot[2].X - Dot[0].X) * (Dot[1].Y - Dot[0].Y);
					if (FMath::Abs(Area) < 1.0e-6)
					{
						continue;
					}
					const FVector Across = FVector::CrossProduct(Corner[1] - Corner[0], Corner[2] - Corner[0]).GetSafeNormal();
					const float Shade = 1.18f * Light * (0.62f + 0.26f * static_cast<float>(FMath::Abs(Across.Y)) + 0.12f * static_cast<float>(FMath::Abs(Across.Z)));
					const int32 Left = FMath::Max(0, FMath::FloorToInt32(FMath::Min(Dot[0].X, FMath::Min(Dot[1].X, Dot[2].X))));
					const int32 Right = FMath::Min(Size - 1, FMath::FloorToInt32(FMath::Max(Dot[0].X, FMath::Max(Dot[1].X, Dot[2].X))) + 1);
					const int32 Top = FMath::Max(0, FMath::FloorToInt32(FMath::Min(Dot[0].Y, FMath::Min(Dot[1].Y, Dot[2].Y))));
					const int32 Bottom = FMath::Min(Size - 1, FMath::FloorToInt32(FMath::Max(Dot[0].Y, FMath::Max(Dot[1].Y, Dot[2].Y))) + 1);
					for (int32 Y = Top; Y <= Bottom; ++Y)
					{
						for (int32 X = Left; X <= Right; ++X)
						{
							const FVector2D Here(X + 0.5, Y + 0.5);
							const double B = ((Here.X - Dot[0].X) * (Dot[2].Y - Dot[0].Y) - (Dot[2].X - Dot[0].X) * (Here.Y - Dot[0].Y)) / Area;
							const double C = ((Dot[1].X - Dot[0].X) * (Here.Y - Dot[0].Y) - (Here.X - Dot[0].X) * (Dot[1].Y - Dot[0].Y)) / Area;
							const double A = 1.0 - B - C;
							const double Depth = A * Corner[0].Y + B * Corner[1].Y + C * Corner[2].Y;
							if (A >= -0.001 && B >= -0.001 && C >= -0.001 && Depth > Depths[Y * Size + X])
							{
								Depths[Y * Size + X] = Depth;
								Shades[Y * Size + X] = Shade;
							}
						}
					}
				}
			}
		}

		// Four fine pixels make one smooth one
		TArray<FColor> Pixels;
		Pixels.SetNumUninitialized(HudIconSize * HudIconSize);
		for (int32 Y = 0; Y < HudIconSize; ++Y)
		{
			for (int32 X = 0; X < HudIconSize; ++X)
			{
				float Sum = 0.f;
				int32 Full = 0;
				for (int32 Dot = 0; Dot < Fine * Fine; ++Dot)
				{
					const float Shade = Shades[(Y * Fine + Dot / Fine) * Size + X * Fine + Dot % Fine];
					Sum += FMath::Max(0.f, Shade);
					Full += Shade >= 0.f ? 1 : 0;
				}
				const uint8 Grey = static_cast<uint8>(FMath::Clamp(Full > 0 ? 255.f * Sum / Full : 200.f, 0.f, 255.f));
				Pixels[Y * HudIconSize + X] = FColor(Grey, Grey, Grey, static_cast<uint8>(255 * Full / (Fine * Fine)));
			}
		}
		return Pixels;
	}
}

void FHasanHud::MakePictures()
{
	bHasPictures = true;
	for (int32 Slot = 0; Slot < UHasanWeaponsComponent::NumSlots; ++Slot)
	{
		// Empty hands: his own right hand
		Icons[Slot].Reset(AutoMaterials::MakePicture(Slot > 0
			? DrawSideView(AutoModels::Weapon(Slot - 1), [](const FVector&) { return true; })
			: DrawSideView(UHasanBodyComponent::GetModel(), [](const FVector& Point) { return Point.Y > 20.0 && Point.Z < 86.0 && Point.Z > 55.0; }), HudIconSize));
	}

	// ---- One piece of the wheel, with a small gap to the next one and smooth edges ----
	TArray<FColor> Pixels;
	Pixels.SetNumUninitialized(HudPieceSize * HudPieceSize);
	constexpr double Half = 0.5 * HudPieceSize;
	const double HalfAngle = UE_PI / UHasanWeaponsComponent::NumSlots;
	const FVector2D Edge(FMath::Cos(HalfAngle), FMath::Sin(HalfAngle));
	for (int32 Y = 0; Y < HudPieceSize; ++Y)
	{
		for (int32 X = 0; X < HudPieceSize; ++X)
		{
			const double Side = FMath::Abs(X + 0.5 - Half);
			const double Down = Y + 0.5 - Half;
			const double Out = FMath::Sqrt(Side * Side + Down * Down);
			// Distance to the straight edge, the inner and the outer circle, in pixels: + = inside
			const double Inside = FMath::Min(Down * Edge.Y - Side * Edge.X - 1.6, FMath::Min(Half - 1.0 - Out, Out - HudWheelHole * Half));
			Pixels[Y * HudPieceSize + X] = FColor(255, 255, 255, Down > 0.0 ? static_cast<uint8>(255.0 * FMath::Clamp(Inside + 0.5, 0.0, 1.0)) : 0);
		}
	}
	Piece.Reset(AutoMaterials::MakePicture(MoveTemp(Pixels), HudPieceSize));

	// ---- A star: distance to the nearest of its ten sides ----
	for (int32 Kind = 0; Kind < 2; ++Kind)
	{
		Pixels.SetNumUninitialized(HudStarSize * HudStarSize);
		for (int32 Y = 0; Y < HudStarSize; ++Y)
		{
			for (int32 X = 0; X < HudStarSize; ++X)
			{
				const FVector2D Point(X + 0.5 - 0.5 * HudStarSize, 0.53 * HudStarSize - Y - 0.5);
				// All tips are the same: turn and mirror the point into the half tip that points up
				const double Fifth = UE_TWO_PI / 5.0;
				double Angle = FMath::Atan2(Point.X, Point.Y);
				Angle = FMath::Abs(Angle - Fifth * FMath::RoundToDouble(Angle / Fifth));
				const FVector2D Folded = FVector2D(FMath::Sin(Angle), FMath::Cos(Angle)) * Point.Size();
				const FVector2D Tip(0.0, 0.49 * HudStarSize);
				const FVector2D Notch = FVector2D(FMath::Sin(0.5 * Fifth), FMath::Cos(0.5 * Fifth)) * (0.215 * HudStarSize);
				const FVector2D Side = (Notch - Tip).GetSafeNormal();
				const double Inside = (Folded.X - Tip.X) * Side.Y - (Folded.Y - Tip.Y) * Side.X;
				const double Filled = FMath::Clamp(Inside + 0.5, 0.0, 1.0);
				const double Hole = FMath::Clamp(Inside - 6.5, 0.0, 1.0);
				Pixels[Y * HudStarSize + X] = FColor(255, 255, 255, static_cast<uint8>(255.0 * (Kind == 0 ? Filled : Filled - Hole)));
			}
		}
		Star[Kind].Reset(AutoMaterials::MakePicture(MoveTemp(Pixels), HudStarSize));
	}

	Pixels.SetNumUninitialized(HudEdgesSize * HudEdgesSize);
	for (int32 Y = 0; Y < HudEdgesSize; ++Y)
	{
		for (int32 X = 0; X < HudEdgesSize; ++X)
		{
			const FVector2D Away((X + 0.5) / (0.5 * HudEdgesSize) - 1.0, (Y + 0.5) / (0.5 * HudEdgesSize) - 1.0);
			const double Strength = FMath::Clamp((Away.Size() - 0.45) / 0.95, 0.0, 1.0);
			Pixels[Y * HudEdgesSize + X] = FColor(255, 255, 255, static_cast<uint8>(255.0 * Strength * Strength));
		}
	}
	Edges.Reset(AutoMaterials::MakePicture(MoveTemp(Pixels), HudEdgesSize));
}

// ---------------------------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------------------------

void FHasanHud::Write(const FString& Text, const FLinearColor& Color, float X, float Y, float Size, EAlign Align, bool bShadow)
{
	if (!Font || FontHeight <= 0.f || Text.IsEmpty())
	{
		return;
	}
	const float Scale = Size * Unit / FontHeight;
	float TextWidth = 0.f;
	float TextHeight = 0.f;
	Hud->GetTextSize(Text, TextWidth, TextHeight, Font, Scale);
	const float Left = X * Unit - (Align == EAlign::Left ? 0.f : Align == EAlign::Middle ? 0.5f * TextWidth : TextWidth);
	const float Shadow = FMath::Max(1.f, 0.06f * Size * Unit);
	if (bShadow)
	{
		Hud->DrawText(Text, FLinearColor(0.f, 0.f, 0.f, 0.75f * Color.A), Left + Shadow, Y * Unit + Shadow, Font, Scale);
	}
	Hud->DrawText(Text, Color, Left, Y * Unit, Font, Scale);
}

void FHasanHud::Picture(const TStrongObjectPtr<UTexture2D>& What, float X, float Y, float Width, float Height, const FLinearColor& Color, float Turn)
{
	if (What.IsValid())
	{
		Hud->DrawTexture(What.Get(), X * Unit, Y * Unit, Width * Unit, Height * Unit, 0.f, 0.f, 1.f, 1.f, Color, BLEND_Translucent, 1.f, false, Turn, FVector2D(0.5, 0.5));
	}
}

void FHasanHud::Box(const FLinearColor& Color, float X, float Y, float Width, float Height)
{
	Hud->DrawRect(Color, X * Unit, Y * Unit, Width * Unit, Height * Unit);
}

// ---------------------------------------------------------------------------------------------
// The picture
// ---------------------------------------------------------------------------------------------

void FHasanHud::Draw(AHUD& NewHud, const AHasanCharacter& Hasan, bool bOnFoot, float Width, float Height)
{
	if (!bHasPictures)
	{
		MakePictures();
	}
	HudGold = UAutoPlayerSettings::Get()->GetInk(EInk::Mark);
	HudRed = UAutoPlayerSettings::Get()->GetInk(EInk::Bad);
	Hud = &NewHud;
	Unit = Height / 1080.f; // the same size on every screen
	Wide = Width / Unit;
	High = 1080.f;
	Font = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/RobotoDistanceField.RobotoDistanceField"));
	Font = Font ? Font : GEngine ? GEngine->GetLargeFont() : nullptr;
	float LetterWidth = 0.f;
	FontHeight = 0.f;
	Hud->GetTextSize(TEXT("Hg"), LetterWidth, FontHeight, Font, 1.f);

	const AMissions* Missions = AMissions::Find(Hud->GetWorld());
	if (Missions && Missions->IsInScene() && Missions->GetFade() < 1.f)
	{
		// Now one only watches
		MissionScreen.Draw(*Hud, *Missions, Font, FontHeight, Unit, Wide, false);
		Hud = nullptr;
		return;
	}
	const FListMenu* Menu = FListMenu::GetShown(Hud->GetWorld());
	if (Menu && Menu->bList && Menu->bAlone)
	{
		Menu->Draw(*Hud, Font, FontHeight, Unit, Wide);
		if (Missions)
		{
			MissionScreen.Draw(*Hud, *Missions, Font, FontHeight, Unit, Wide, false);
		}
		Hud = nullptr;
		return;
	}
	DrawInstinct(Hasan);
	DrawTalk(Hasan);
	DrawHealth(Hasan);
	DrawStars(Hasan);
	if (bOnFoot)
	{
		DrawGun(*Hasan.Weapons);
		if (Hasan.GetOpenTrunk())
		{
			DrawTrunk(Hasan);
		}
		if (Hasan.Weapons->IsWheelOpen())
		{
			DrawWheel(*Hasan.Weapons);
		}
	}
	else
	{
		if (Hasan.Weapons->IsShootingFromCar())
		{
			DrawGun(*Hasan.Weapons);
		}
		DrawRadio(Hasan);
	}
	DrawNotes(Hasan);
	DrawMoney(Hasan, bOnFoot);
	DrawLetter(Hasan);
	PhoneScreen.Draw(*Hud, Hasan, bOnFoot, Font, FontHeight, Unit, Wide);
	if (Missions)
	{
		MissionScreen.Draw(*Hud, *Missions, Font, FontHeight, Unit, Wide, Hasan.Phone->IsOpen());
	}
	DrawKnockout(Hasan);
	if (Menu)
	{
		Menu->Draw(*Hud, Font, FontHeight, Unit, Wide);
	}
	Hud = nullptr;
}

void FHasanHud::DrawTalk(const AHasanCharacter& Hasan)
{
	const AStreetPeople* People = AStreetPeople::Find(Hud->GetWorld());
	if (!People)
	{
		return;
	}
	for (const TObjectPtr<ACitizen>& Somebody : People->GetPeople())
	{
		if (!IsValid(Somebody.Get()))
		{
			continue;
		}
		const FVector Head = Somebody->Body->GetHeadPlace() + FVector(0.0, 0.0, 34.0);
		if (Somebody->GetCallPart() > 0.f)
		{
			// Has the police on the phone: how long there is left to stop it. To be seen from far away
			const FVector Over = Hud->Project(Head);
			if (Over.Z > 0.0)
			{
				const float X = static_cast<float>(Over.X) / Unit;
				const float Y = static_cast<float>(Over.Y) / Unit;
				Write(TEXT("117"), HudRed, X, Y - 74.f, 26.f, EAlign::Middle);
				Box(FLinearColor(0.f, 0.f, 0.f, 0.65f), X - 37.f, Y - 45.f, 74.f, 10.f);
				Box(HudRed, X - 35.f, Y - 43.f, 70.f * Somebody->GetCallPart(), 6.f);
			}
		}
		if (Somebody->IsMarked())
		{
			// Has something of his: a small arrow, wherever they run
			const FVector Over = Hud->Project(Head);
			if (Over.Z > 0.0)
			{
				const float X = static_cast<float>(Over.X) / Unit;
				const float Y = static_cast<float>(Over.Y) / Unit - 52.f;
				for (int32 Row = 0; Row < 6; ++Row)
				{
					Box(HudRed, X - 12.f + 2.f * Row, Y + 3.f * Row, 24.f - 4.f * Row, 3.f);
				}
			}
		}
		if (!Somebody->GetLine() || Somebody->GetLineTime() <= 0.f)
		{
			continue;
		}
		const double Far = (Head - People->GetHasanPlace()).Size();
		const FVector Screen = Far < 2600.0 ? Hud->Project(Head) : FVector::ZeroVector;
		if (Screen.Z <= 0.0)
		{
			continue; // too far away, or behind the camera
		}
		const float Shown = FMath::Clamp(Somebody->GetLineTime() * 3.f, 0.f, 1.f) * static_cast<float>(FMath::Clamp((2600.0 - Far) / 600.0, 0.0, 1.0));
		const float Size = static_cast<float>(FMath::Clamp(31.0 - Far / 190.0, 19.0, 29.0)) * FMath::Max(1.f, UAutoPlayerSettings::Get()->GetSubtitles());
		Write(Somebody->GetLine(), FLinearColor(1.f, 1.f, 1.f, Shown), static_cast<float>(Screen.X) / Unit, FMath::Clamp(static_cast<float>(Screen.Y) / Unit - Size, 12.f, High - 60.f), Size, EAlign::Middle);
	}
}

void FHasanHud::DrawHealth(const AHasanCharacter& Hasan)
{
	const UHasanHealthComponent& Health = *Hasan.Health;
	const float Part = Health.GetPart();

	// The edges of the picture get red when something hurts, and stay a little red when there is not much left
	const float Red = FMath::Max(0.6f * Health.GetPain(), 0.45f * FMath::Clamp(1.f - Part / 0.3f, 0.f, 1.f));
	if (Red > 0.01f)
	{
		Picture(Edges, 0.f, 0.f, Wide, High, FLinearColor(0.7f, 0.f, 0.f, Red));
	}

	// Bottom left, right below the place of the little map
	constexpr float Left = 24.f;
	constexpr float Length = 300.f;
	constexpr float Thick = 12.f;
	const float Top = High - 48.f;
	// With a vest his own bar makes room for the one of the vest
	const float Own = Health.HasVest() ? 0.64f * Length : Length;
	Box(FLinearColor(0.f, 0.f, 0.f, 0.55f), Left - 3.f, Top - 3.f, Length + 6.f, Thick + 6.f);
	Box(FLinearColor(0.75f, 0.72f, 0.68f, 0.9f), Left, Top, Own * Health.GetPartBefore(), Thick);
	Box(Part > 0.3f ? UAutoPlayerSettings::Get()->GetInk(EInk::Good) : HudRed, Left, Top, Own * Part, Thick);
	// Up to the half it comes back by itself
	Box(FLinearColor(0.f, 0.f, 0.f, 0.5f), Left + 0.5f * Own - 1.f, Top, 2.f, Thick);
	if (Health.HasVest())
	{
		Box(FLinearColor(0.f, 0.f, 0.f, 0.6f), Left + Own, Top - 3.f, 6.f, Thick + 6.f);
		Box(FLinearColor(0.42f, 0.5f, 0.6f, 0.95f), Left + Own + 6.f, Top, (Length - Own - 6.f) * Health.GetVest(), Thick);
	}

	// Stamina: grey while he is out of breath
	constexpr float Thin = 8.f;
	const float Below = Top + Thick + 6.f;
	Box(FLinearColor(0.f, 0.f, 0.f, 0.55f), Left - 3.f, Below - 3.f, Length + 6.f, Thin + 6.f);
	const AHasanCar* Car = Cast<AHasanCar>(Hasan.GetAttachParentActor());
	if (Car && Car->Nitrous->IsFitted())
	{
		// He sits: there is room for what is left in the bottle. Grey while it is too little for another burst
		Box(Car->Nitrous->IsEmpty() ? FLinearColor(0.3f, 0.3f, 0.3f, 0.9f) : FLinearColor(0.55f, 0.36f, 1.f, 0.95f), Left, Below, Length * Car->Nitrous->GetTank(), Thin);
	}
	else
	{
		Box(Health.IsExhausted() ? FLinearColor(0.3f, 0.3f, 0.3f, 0.9f) : UAutoPlayerSettings::Get()->GetInk(EInk::Breath), Left, Below, Length * Health.GetStamina(), Thin);
	}

	// The instinct: thinner still, and only as long as it is not full
	const float Left2 = Hasan.Instinct->GetPart();
	constexpr float Hair = 5.f;
	const float Lowest = Below + Thin + 5.f;
	const float Air = Hasan.Swim->GetAir();
	if (Air < 1.f)
	{
		// His breath, in the same place: slow motion does not help him now. It blinks when it runs out
		const bool bBlinks = Air < 0.2f && FMath::Frac(Hasan.GetWorld()->GetTimeSeconds() * 2.5f) < 0.4f;
		Box(FLinearColor(0.f, 0.f, 0.f, 0.55f), Left - 3.f, Lowest - 2.f, Length + 6.f, Hair + 4.f);
		Box(bBlinks ? HudRed : FLinearColor(0.42f, 0.8f, 1.f, 0.95f), Left, Lowest, Length * FMath::Max(Air, bBlinks ? 0.03f : 0.f), Hair);
	}
	else if (Left2 < 1.f || Hasan.Instinct->IsOn())
	{
		Box(FLinearColor(0.f, 0.f, 0.f, 0.55f), Left - 3.f, Lowest - 2.f, Length + 6.f, Hair + 4.f);
		Box(FLinearColor(HudGold.R, HudGold.G, HudGold.B, Hasan.Instinct->IsOn() ? 1.f : 0.6f), Left, Lowest, Length * Left2, Hair);
	}
}

void FHasanHud::Mark(const FVector& Place, double Size, const FLinearColor& Color)
{
	const FVector Middle = Hud->Project(Place);
	const APlayerController* Player = Hud->GetOwningPlayerController();
	if (Middle.Z <= 0.0 || !Player || !Player->PlayerCameraManager)
	{
		return;
	}
	// As big on the screen as it is there
	const FVector Side = Hud->Project(Place + Player->PlayerCameraManager->GetCameraRotation().RotateVector(FVector(0.0, Size, 0.0)));
	const float Half = FMath::Clamp(static_cast<float>(FMath::Abs(Side.X - Middle.X)) / Unit, 7.f, 90.f);
	const float X = static_cast<float>(Middle.X) / Unit;
	const float Y = static_cast<float>(Middle.Y) / Unit;
	const float Long = Half * 0.55f;
	for (const float Across : { -1.f, 1.f })
	{
		for (const float Up : { -1.f, 1.f })
		{
			const float CornerX = X + Across * Half;
			const float CornerY = Y + Up * Half;
			Box(Color, Across < 0.f ? CornerX : CornerX - Long, CornerY - 1.5f, Long, 3.f);
			Box(Color, CornerX - 1.5f, Up < 0.f ? CornerY : CornerY - Long, 3.f, Long);
		}
	}
}

void FHasanHud::DrawInstinct(const AHasanCharacter& Hasan)
{
	const float Shown = Hasan.Instinct->GetShown();
	const APlayerController* Player = Hud->GetOwningPlayerController();
	if (Shown <= 0.f || !Player || !Player->PlayerCameraManager)
	{
		return;
	}
	Picture(Edges, 0.f, 0.f, Wide, High, FLinearColor(0.75f, 0.42f, 0.04f, 0.5f * Shown));

	const FVector Eye = Player->PlayerCameraManager->GetCameraLocation();
	const FVector Look = Player->PlayerCameraManager->GetCameraRotation().Vector();
	UWorld* World = Hud->GetWorld();
	const auto IsInSight = [&](const FVector& Place, double Reach)
	{
		const FVector Way = Place - Eye;
		if (Way.SizeSquared() > Reach * Reach || FVector::DotProduct(Way.GetSafeNormal(), Look) < 0.6)
		{
			return false;
		}
		FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(Instinct), /*bTraceComplex*/ false);
		FHitResult Hit;
		return !World->LineTraceSingleByObjectType(Hit, Eye, Place, FCollisionObjectQueryParams(ECC_WorldStatic), TraceParams);
	};
	const FLinearColor Red(1.f, 0.09f, 0.03f, 0.95f * Shown);
	const FLinearColor Gold(HudGold.R, HudGold.G, HudGold.B, 0.95f * Shown);

	// People: the head
	if (const AStreetPeople* People = AStreetPeople::Find(World))
	{
		for (const TObjectPtr<ACitizen>& Somebody : People->GetPeople())
		{
			if (IsValid(Somebody.Get()) && !Somebody->IsDead() && IsInSight(Somebody->Body->GetHeadPlace(), 6000.0))
			{
				Mark(Somebody->Body->GetHeadPlace(), 17.0, Red);
			}
		}
	}
	// Cars: the tank behind the rear wheel, and the tyres of those that drive
	for (TActorIterator<AHasanCar> It(World); It; ++It)
	{
		const AHasanCar* Car = *It;
		if (Car->IsDrivenBy(&Hasan) || Car->IsWrecked() || !IsInSight(Car->GetActorLocation(), Car->IsDriven() ? 7000.0 : 2500.0))
		{
			continue;
		}
		const double Side = Car->GetActorTransform().InverseTransformPosition(Eye).Y < 0.0 ? -1.0 : 1.0;
		Mark(Car->GetActorTransform().TransformPosition(FVector(-165.0, 76.0 * Side, 0.0)), 14.0, Red);
		for (int32 Wheel = 0; Wheel < 4 && Car->IsDriven(); ++Wheel)
		{
			const FVector Hub = Car->WheelHubs[Wheel]->GetComponentLocation();
			if (Car->GetActorTransform().InverseTransformPosition(Hub).Y * Side > 0.0 && Car->GetFlat(Wheel) <= 0.f)
			{
				Mark(Hub, 30.0, Gold);
			}
		}
	}
	// The helicopter: the engine under the rotor
	for (TActorIterator<AHelicopter> It(World); It; ++It)
	{
		const FVector Engine = It->GetActorTransform().TransformPosition(FVector(-40.0, 0.0, 105.0));
		if (It->IsFlying() && IsInSight(Engine, 9000.0))
		{
			Mark(Engine, 60.0, Red);
		}
	}
}

void FHasanHud::DrawGun(const UHasanWeaponsComponent& Weapons)
{
	if (!Weapons.HasGun() || Weapons.IsWheelOpen())
	{
		return;
	}
	const int32 Bombs = Weapons.IsSticky() ? AExplosive::CountStickies(Hud->GetWorld()) : 0;
	const bool bEmpty = Weapons.HasMagazine() && Weapons.GetAmmo() == 0;
	const FString Ammo = Bombs > 0 ? FString::Printf(TEXT("%d x G / D-pad down: boom"), Bombs)
		: !Weapons.HasMagazine() ? FString()
		: Weapons.IsHoldingSpray() ? FString::Printf(TEXT("%s, %d %%"), ASprayCloud::GetInk(Weapons.GetSprayInk()).Name, FMath::CeilToInt32(100.f * Weapons.GetAmmo() / Weapons.GetMagazine()))
		: Weapons.IsReloading() ? FString(TEXT("...")) : FString::Printf(TEXT("%d / %d"), Weapons.GetAmmo(), Weapons.GetMagazine());
	const int32 Held = Weapons.GetHeldSlot();
	// With a dark edge, because the sky and the walls behind it can be bright too
	for (const FVector2D& Side : { FVector2D(-2.0, 0.0), FVector2D(2.0, 0.0), FVector2D(0.0, -2.0), FVector2D(0.0, 2.0), FVector2D(3.0, 3.0) })
	{
		Picture(Icons[Held], Wide - 166.f + static_cast<float>(Side.X), 14.f + static_cast<float>(Side.Y), 132.f, 132.f, FLinearColor(0.f, 0.f, 0.f, 0.6f));
	}
	Picture(Icons[Held], Wide - 166.f, 14.f, 132.f, 132.f, HudWhite);
	Write(Weapons.GetGunName(), HudWhite, Wide - 36.f, 134.f, 27.f, EAlign::Right);
	Write(Ammo, bEmpty ? HudRed : HudGold, Wide - 36.f, 164.f, 34.f, EAlign::Right);
}

void FHasanHud::DrawWheel(const UHasanWeaponsComponent& Weapons)
{
	const float Open = FMath::Clamp(Weapons.GetWheelTime() / 0.12f, 0.f, 1.f);
	Box(FLinearColor(0.f, 0.f, 0.f, 0.38f * Open), 0.f, 0.f, Wide, High);

	const float X = 0.5f * Wide;
	const float Y = 0.5f * High;
	const float Radius = HudWheelRadius * (0.9f + 0.1f * Open);
	const int32 Pointed = Weapons.GetWheelSlot();
	for (int32 Index = 0; Index < UHasanWeaponsComponent::NumSlots; ++Index)
	{
		const int32 Slot = UHasanWeaponsComponent::GetWheelOrder(Index);
		const bool bPointed = Slot == Pointed;
		const bool bCarried = Weapons.IsCarried(Slot);
		const float Angle = 360.f / UHasanWeaponsComponent::NumSlots * Index;
		Picture(Piece, X - Radius, Y - Radius, 2.f * Radius, 2.f * Radius,
			bPointed ? FLinearColor(HudGold.R, HudGold.G, HudGold.B, 0.82f * Open) : FLinearColor(0.01f, 0.012f, 0.016f, 0.72f * Open), Angle);

		const float Turn = FMath::DegreesToRadians(Angle);
		const float Out = 0.5f * (1.f + HudWheelHole) * Radius;
		const float IconX = X - FMath::Sin(Turn) * Out;
		const float IconY = Y + FMath::Cos(Turn) * Out;
		const float Size = UHasanWeaponsComponent::IsLong(Slot) ? 126.f : Slot == 2 ? 106.f : 78.f;
		// Dark on yellow, white on dark
		const FLinearColor Ink = bPointed ? HudDark : HudWhite;
		Picture(Icons[Slot], IconX - 0.5f * Size, IconY - 0.5f * Size, Size, Size, FLinearColor(Ink.R, Ink.G, Ink.B, (bCarried ? 1.f : bPointed ? 0.4f : 0.22f) * Open));
		if (!bCarried)
		{
			Write(Weapons.GetPlace(Slot) == EWeaponPlace::InTrunk ? TEXT("in the trunk") : TEXT("not yours"), FLinearColor(Ink.R, Ink.G, Ink.B, 0.85f * Open), IconX, IconY + 20.f, 19.f, EAlign::Middle, !bPointed);
		}
	}

	// ---- In the middle: what it is, and whether other people see it ----
	Write(UHasanWeaponsComponent::GetName(Pointed), HudWhite, X, Y - 52.f, 38.f, EAlign::Middle);
	if (UHasanWeaponsComponent::HasMagazineOf(Pointed))
	{
		Write(Pointed == UHasanWeaponsComponent::SpraySlot
			? FString::Printf(TEXT("%s, %d %%"), ASprayCloud::GetInk(Weapons.GetSprayInk()).Name, FMath::CeilToInt32(100.f * Weapons.GetAmmoOf(Pointed) / Weapons.GetMagazineOf(Pointed)))
			: FString::Printf(TEXT("%d / %d"), Weapons.GetAmmoOf(Pointed), Weapons.GetMagazineOf(Pointed)), HudGold, X, Y - 10.f, 32.f, EAlign::Middle);
	}
	const TCHAR* Note = Pointed == 0 ? TEXT("small ones go under the hoodie")
		: !Weapons.IsOwned(Pointed) ? TEXT("Cousin Edi sells it")
		: !Weapons.IsCarried(Pointed) ? TEXT("get it from your car")
		: UHasanWeaponsComponent::IsLong(Pointed) ? TEXT("everybody can see it") : TEXT("fits under the hoodie");
	Write(Note, FLinearColor(1.f, 1.f, 1.f, 0.7f), X, Y + 32.f, 22.f, EAlign::Middle);
}

void FHasanHud::DrawTrunk(const AHasanCharacter& Hasan)
{
	const UHasanWeaponsComponent& Weapons = *Hasan.Weapons;
	constexpr float PanelWidth = 640.f;
	constexpr float Row = 74.f;
	constexpr int32 Rows = AHasanCharacter::VestRow;
	const float Left = Wide - PanelWidth - 70.f;
	const float Top = 0.5f * (High - Row * Rows) - 20.f;
	const float Middle = Left + 0.5f * PanelWidth;

	Box(FLinearColor(0.01f, 0.012f, 0.016f, 0.78f), Left, Top - 74.f, PanelWidth, Row * Rows + 144.f);
	Box(HudGold, Left, Top - 74.f, PanelWidth, 4.f);
	Write(TEXT("On Hasan"), HudWhite, Left + 0.25f * PanelWidth, Top - 56.f, 32.f, EAlign::Middle);
	Write(TEXT("In the trunk"), HudWhite, Left + 0.75f * PanelWidth, Top - 56.f, 32.f, EAlign::Middle);
	Box(FLinearColor(1.f, 1.f, 1.f, 0.18f), Middle - 1.f, Top - 10.f, 2.f, Row * Rows);

	for (int32 Slot = 1; Slot < Rows; ++Slot)
	{
		const EWeaponPlace Place = Weapons.GetPlace(Slot);
		if (Place == EWeaponPlace::None)
		{
			continue;
		}
		const float Y = Top + Row * (Slot - 1);
		const float X = Place == EWeaponPlace::InTrunk ? Middle : Left;
		if (Slot == Hasan.GetTrunkSlot())
		{
			Box(FLinearColor(1.f, 1.f, 1.f, 0.07f), Left, Y - 4.f, PanelWidth, Row - 4.f);
			Box(FLinearColor(HudGold.R, HudGold.G, HudGold.B, 0.8f), X + 6.f, Y - 4.f, 0.5f * PanelWidth - 12.f, Row - 4.f);
		}
		const bool bChosen = Slot == Hasan.GetTrunkSlot();
		const FLinearColor Ink = bChosen ? HudDark : HudWhite;
		const float Size = UHasanWeaponsComponent::IsLong(Slot) || Slot == 2 ? 92.f : 60.f;
		Picture(Icons[Slot], X + 60.f - 0.5f * Size, Y + 31.f - 0.5f * Size, Size, Size, Ink);
		Write(UHasanWeaponsComponent::GetName(Slot), Ink, X + 114.f, Y + 6.f, 26.f, EAlign::Left, !bChosen);
		if (UHasanWeaponsComponent::IsLong(Slot))
		{
			Write(TEXT("long gun"), FLinearColor(Ink.R, Ink.G, Ink.B, 0.7f), X + 114.f, Y + 35.f, 18.f, EAlign::Left, !bChosen);
		}
	}

	// ---- The vest: worn on the left, a new one on the right ----
	{
		const UHasanHealthComponent& Health = *Hasan.Health;
		const bool bChosen = Hasan.GetTrunkSlot() == Rows;
		const float Y = Top + Row * (Rows - 1);
		if (bChosen)
		{
			Box(FLinearColor(1.f, 1.f, 1.f, 0.07f), Left, Y - 4.f, PanelWidth, Row - 4.f);
			Box(FLinearColor(HudGold.R, HudGold.G, HudGold.B, 0.8f), (Health.GetVest() >= 1.f ? Left : Middle) + 6.f, Y - 4.f, 0.5f * PanelWidth - 12.f, Row - 4.f);
		}
		const auto DrawVest = [&](float X, const TCHAR* Text, bool bBright)
		{
			const FLinearColor Ink = bBright ? HudDark : HudWhite;
			// Two shoulders, the front, and the pockets on it
			Box(Ink, X + 44.f, Y + 4.f, 9.f, 16.f);
			Box(Ink, X + 67.f, Y + 4.f, 9.f, 16.f);
			Box(Ink, X + 40.f, Y + 18.f, 40.f, 38.f);
			Box(bBright ? HudGold : HudDark, X + 45.f, Y + 36.f, 13.f, 13.f);
			Box(bBright ? HudGold : HudDark, X + 62.f, Y + 36.f, 13.f, 13.f);
			Write(TEXT("Vest"), Ink, X + 114.f, Y + 6.f, 26.f, EAlign::Left, !bBright);
			Write(Text, FLinearColor(Ink.R, Ink.G, Ink.B, 0.7f), X + 114.f, Y + 35.f, 18.f, EAlign::Left, !bBright);
		};
		if (Health.HasVest())
		{
			DrawVest(Left, *FString::Printf(TEXT("%d %% left"), FMath::CeilToInt32(100.f * Health.GetVest())), bChosen && Health.GetVest() >= 1.f);
		}
		if (Health.GetVest() < 1.f)
		{
			DrawVest(Middle, TEXT("new"), bChosen);
		}
	}

	const float Below = Top + Row * Rows + 4.f;
	const int32 Long = Weapons.CountLongGuns();
	Write(FString::Printf(TEXT("Long guns on Hasan: %d of %d"), Long, UHasanWeaponsComponent::MaxLongGuns), Long >= UHasanWeaponsComponent::MaxLongGuns ? HudGold : HudWhite, Left + 20.f, Below, 23.f, EAlign::Left);
	Write(TEXT("Up / down: choose    A / Space: move it    B / E: close"), FLinearColor(1.f, 1.f, 1.f, 0.7f), Left + 20.f, Below + 32.f, 20.f, EAlign::Left);
}

void FHasanHud::DrawRadio(const AHasanCharacter& Hasan)
{
	const UCarRadioComponent& Radio = *Hasan.Radio;
	const float Shown = FMath::Clamp(Radio.GetShowTime() / 0.5f, 0.f, 1.f);
	if (Shown > 0.f)
	{
		Write(Radio.GetTitle(), FLinearColor(HudGold.R, HudGold.G, HudGold.B, Shown), 0.5f * Wide, 46.f, 46.f, EAlign::Middle);
		Write(Radio.GetSong(), FLinearColor(1.f, 1.f, 1.f, 0.9f * Shown), 0.5f * Wide, 100.f, 27.f, EAlign::Middle);
	}
}

void FHasanHud::DrawNotes(const AHasanCharacter& Hasan)
{
	const UHasanWeaponsComponent& Weapons = *Hasan.Weapons;
	const float Y = High - 150.f;
	if (Weapons.GetNoticeTime() > 0.f)
	{
		Write(Weapons.GetNotice(), FLinearColor(1.f, 1.f, 1.f, FMath::Clamp(Weapons.GetNoticeTime() / 0.4f, 0.f, 1.f)), 0.5f * Wide, Y, 30.f, EAlign::Middle);
	}
	else if (Hasan.Chute->IsFlying())
	{
		Write(Hasan.Chute->GetHint(), HudWhite, 0.5f * Wide, Y, 34.f, EAlign::Middle);
	}
	else if (Hasan.Haul->GetHint() && !Weapons.IsWheelOpen())
	{
		float Part = -1.f;
		const FString Here = UsePlaces::FindHint(Hasan, Part);
		Write(Here.IsEmpty() ? FString(Hasan.Haul->GetHint()) : Here, HudWhite, 0.5f * Wide, Y, 30.f, EAlign::Middle);
	}
	else if (!Hasan.Velo->GetHint().IsEmpty() && !Weapons.IsWheelOpen())
	{
		Write(Hasan.Velo->GetHint(), HudWhite, 0.5f * Wide, Y, 30.f, EAlign::Middle);
	}
	else if (Hasan.IsAtTrunk() && !Weapons.IsWheelOpen())
	{
		Write(TEXT("E / D-pad right: open the trunk"), HudWhite, 0.5f * Wide, Y, 30.f, EAlign::Middle);
	}
	else if (Hasan.Melee->GetHint() && !Weapons.IsWheelOpen())
	{
		Write(Hasan.Melee->GetHint(), HudWhite, 0.5f * Wide, Y, 30.f, EAlign::Middle);
	}
	else if (!Weapons.IsWheelOpen())
	{
		float Part = -1.f;
		Write(UsePlaces::FindHint(Hasan, Part), HudWhite, 0.5f * Wide, Y, 30.f, EAlign::Middle);
		if (Part >= 0.f)
		{
			Box(FLinearColor(0.f, 0.f, 0.f, 0.6f), 0.5f * Wide - 122.f, Y + 44.f, 244.f, 14.f);
			Box(HudGold, 0.5f * Wide - 119.f, Y + 47.f, 238.f * FMath::Min(1.f, Part), 8.f);
		}
	}
}

void FHasanHud::DrawMoney(const AHasanCharacter& Hasan, bool bOnFoot)
{
	const UHasanWalletComponent& Wallet = *Hasan.Wallet;
	const bool bWheel = bOnFoot && Hasan.Weapons->IsWheelOpen();
	const float Shown = bWheel ? 1.f : FMath::Clamp(Wallet.GetShowTime() / 0.5f, 0.f, 1.f);
	// Below the weapon, if one is shown there
	const bool bGun = !bWheel && Hasan.Weapons->HasGun() && (bOnFoot || Hasan.Weapons->IsShootingFromCar());
	float Y = bGun ? 212.f : 30.f;
	if (Hasan.Bag->GetValue() > 0)
	{
		// As long as he carries it
		Write(FString::Printf(TEXT("Bag: %s"), *UHasanWalletComponent::ToText(Hasan.Bag->GetValue())), HudGold, Wide - 36.f, Y, 29.f, EAlign::Right);
		Y += 40.f;
	}
	if (Shown <= 0.f)
	{
		return;
	}
	const FLinearColor Green(0.16f, 0.62f, 0.2f, Shown);
	const FLinearColor Red(HudRed.R, HudRed.G, HudRed.B, Shown);
	Write(UHasanWalletComponent::ToText(Wallet.GetCash()), Green, Wide - 36.f, Y, 38.f, EAlign::Right);
	Write(FString::Printf(TEXT("Account: %s"), *UHasanWalletComponent::ToText(Wallet.GetAccount())), FLinearColor(1.f, 1.f, 1.f, 0.85f * Shown), Wide - 36.f, Y + 42.f, 23.f, EAlign::Right);
	float Below = Y + 70.f;
	const int32 Change = Wallet.GetChange();
	if (Change != 0)
	{
		Write(FString::Printf(TEXT("%s %s"), Change > 0 ? TEXT("+") : TEXT("-"), *UHasanWalletComponent::ToText(FMath::Abs(Change))), Change > 0 ? Green : Red, Wide - 36.f, Below, 27.f, EAlign::Right);
		Below += 32.f;
	}
	if (Wallet.GetUnpaid() > 0)
	{
		Write(FString::Printf(TEXT("Open fines: %s"), *UHasanWalletComponent::ToText(Wallet.GetUnpaid())), Red, Wide - 36.f, Below, 23.f, EAlign::Right);
	}
}

void FHasanHud::DrawLetter(const AHasanCharacter& Hasan)
{
	float Shown = 0.f;
	const FOfficialLetter* Letter = Hasan.Wallet->GetLetter(Shown);
	if (!Letter)
	{
		return;
	}
	// It comes in from the right
	UTexture* Photo = Letter->Photo.Get();
	constexpr float Width = 500.f;
	constexpr float Margin = 28.f;
	constexpr float PhotoWidth = Width - 2.f * Margin;
	constexpr float PhotoHeight = 0.625f * PhotoWidth;
	const float Height = 172.f + 27.f * Letter->Lines.Num() + (Photo ? PhotoHeight + 18.f : 0.f);
	const float Left = Wide - (Width + 36.f) * Shown;
	const float Top = 0.5f * (High - Height);
	const FLinearColor Ink(0.012f, 0.012f, 0.016f, 1.f);
	Box(FLinearColor(0.f, 0.f, 0.f, 0.45f), Left + 7.f, Top + 9.f, Width, Height);
	Box(FLinearColor(0.84f, 0.83f, 0.78f, 1.f), Left, Top, Width, Height);
	// Blue, like everything from this canton
	Box(FLinearColor(0.02f, 0.13f, 0.42f, 1.f), Left, Top, Width, 8.f);

	const float Edge = Left + Margin;
	Write(Letter->Sender, FLinearColor(0.12f, 0.12f, 0.13f, 1.f), Edge, Top + 24.f, 21.f, EAlign::Left, false);
	Write(Letter->Title, Ink, Edge, Top + 52.f, 37.f, EAlign::Left, false);
	float Y = Top + 108.f;
	if (Photo)
	{
		Box(Ink, Edge - 2.f, Y - 2.f, PhotoWidth + 4.f, PhotoHeight + 4.f);
		Hud->DrawTexture(Photo, Edge * Unit, Y * Unit, PhotoWidth * Unit, PhotoHeight * Unit, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Opaque);
		Y += PhotoHeight + 18.f;
	}
	for (const FString& Line : Letter->Lines)
	{
		Write(Line, Ink, Edge, Y, 24.f, EAlign::Left, false);
		Y += 27.f;
	}
	Box(FLinearColor(0.3f, 0.3f, 0.3f, 1.f), Edge, Y + 8.f, PhotoWidth, 2.f);
	Write(Letter->Result, Letter->bUnpaid ? FLinearColor(0.6f, 0.02f, 0.02f, 1.f) : Ink, Edge, Y + 20.f, 24.f, EAlign::Left, false);
}

void FHasanHud::DrawStars(const AHasanCharacter& Hasan)
{
	const APolice* Police = APolice::Find(Hud->GetWorld());
	if (!Police || Police->GetStars() == 0 || Hasan.GetDownTime() > 3.f)
	{
		return;
	}
	const float Now = Hud->GetWorld()->GetRealTimeSeconds();
	// Full: they see him. Hollow and blinking: they search, faster when they are about to give up
	const bool bSeen = Police->IsSeen();
	const float Beat = FMath::Lerp(1.6f, 4.f, Police->GetEscapePart());
	const bool bBright = bSeen || FMath::Fmod(Now * Beat, 1.f) < 0.55f;
	constexpr float Size = 44.f;
	constexpr int32 Most = 6;
	const float Left = Wide - 200.f - Most * (Size + 4.f);
	for (int32 Index = 0; Index < Most; ++Index)
	{
		// From the right to the left, like in San Andreas
		const float X = Left + (Most - 1 - Index) * (Size + 4.f);
		const bool bEarned = Index < Police->GetStars();
		Picture(Star[0], X - 2.f, 30.f, Size + 4.f, Size + 4.f, FLinearColor(0.f, 0.f, 0.f, bEarned ? 0.65f : 0.3f));
		if (bEarned)
		{
			Picture(Star[bSeen ? 0 : 1], X, 32.f, Size, Size, bBright ? HudGold : FLinearColor(HudWhite.R, HudWhite.G, HudWhite.B, 0.35f));
		}
	}
	if (Police->GetArrestPart() > 0.02f && Hasan.GetDownTime() < 0.f)
	{
		Write(TEXT("They are arresting you!"), HudRed, 0.5f * Wide, High - 250.f, 34.f, EAlign::Middle);
		Box(FLinearColor(0.f, 0.f, 0.f, 0.6f), 0.5f * Wide - 122.f, High - 206.f, 244.f, 14.f);
		Box(HudRed, 0.5f * Wide - 119.f, High - 203.f, 238.f * Police->GetArrestPart(), 8.f);
	}
}

void FHasanHud::DrawKnockout(const AHasanCharacter& Hasan)
{
	const float Down = Hasan.GetDownTime();
	const float Black = Down >= 0.f ? FMath::Clamp((Down - 3.1f) / 0.9f, 0.f, 1.f) : FMath::Clamp(Hasan.GetWakingUp(), 0.f, 1.f);
	if (Black > 0.f)
	{
		Box(FLinearColor(0.f, 0.f, 0.f, Black), 0.f, 0.f, Wide, High);
	}
	if (Down > 0.9f)
	{
		const float Shown = FMath::Clamp((Down - 0.9f) / 0.5f, 0.f, 1.f);
		Box(FLinearColor(0.f, 0.f, 0.f, 0.5f * Shown), 0.f, 0.5f * High - 92.f, Wide, 184.f);
		Write(Hasan.WasArrested() ? TEXT("VERHAFTET") : TEXT("FEIERABEND"), FLinearColor(HudRed.R, HudRed.G, HudRed.B, Shown), 0.5f * Wide, 0.5f * High - 70.f, 130.f, EAlign::Middle);
	}
}
