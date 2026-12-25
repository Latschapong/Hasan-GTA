// Grand Theft Automechatroniker

#include "HasanHud.h"
#include "AutoMaterials.h"
#include "AutoModel.h"
#include "Explosive.h"
#include "HasanBodyComponent.h"
#include "CarRadio.h"
#include "Citizen.h"
#include "HasanCharacter.h"
#include "HasanHealth.h"
#include "HasanMelee.h"
#include "StreetPeople.h"

#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "GameFramework/HUD.h"

namespace
{
	constexpr int32 HudIconSize = 256;
	constexpr int32 HudPieceSize = 512;
	constexpr int32 HudEdgesSize = 64;
	/** The wheel on a screen with 1080 lines: outer radius, and the inner one as a part of it */
	constexpr float HudWheelRadius = 318.f;
	constexpr float HudWheelHole = 0.54f;

	const FLinearColor HudWhite(1.f, 1.f, 1.f, 0.95f);
	const FLinearColor HudDark(0.006f, 0.006f, 0.008f, 0.95f);
	const FLinearColor HudGold(1.f, 0.62f, 0.06f, 1.f);
	const FLinearColor HudRed(0.85f, 0.05f, 0.03f, 1.f);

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
	Hud = &NewHud;
	Unit = Height / 1080.f; // the same size on every screen
	Wide = Width / Unit;
	High = 1080.f;
	Font = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/RobotoDistanceField.RobotoDistanceField"));
	Font = Font ? Font : GEngine ? GEngine->GetLargeFont() : nullptr;
	float LetterWidth = 0.f;
	FontHeight = 0.f;
	Hud->GetTextSize(TEXT("Hg"), LetterWidth, FontHeight, Font, 1.f);

	DrawTalk(Hasan);
	DrawHealth(Hasan);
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
	DrawKnockout(Hasan);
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
		if (!IsValid(Somebody.Get()) || !Somebody->GetLine() || Somebody->GetLineTime() <= 0.f)
		{
			continue;
		}
		const FVector Head = Somebody->Body->GetHeadPlace() + FVector(0.0, 0.0, 34.0);
		const double Far = (Head - People->GetHasanPlace()).Size();
		const FVector Screen = Far < 2600.0 ? Hud->Project(Head) : FVector::ZeroVector;
		if (Screen.Z <= 0.0)
		{
			continue; // too far away, or behind the camera
		}
		const float Shown = FMath::Clamp(Somebody->GetLineTime() * 3.f, 0.f, 1.f) * static_cast<float>(FMath::Clamp((2600.0 - Far) / 600.0, 0.0, 1.0));
		const float Size = static_cast<float>(FMath::Clamp(31.0 - Far / 190.0, 19.0, 29.0));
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
	Box(FLinearColor(0.f, 0.f, 0.f, 0.55f), Left - 3.f, Top - 3.f, Length + 6.f, Thick + 6.f);
	Box(FLinearColor(0.75f, 0.72f, 0.68f, 0.9f), Left, Top, Length * Health.GetPartBefore(), Thick);
	Box(Part > 0.3f ? FLinearColor(0.12f, 0.5f, 0.13f, 0.95f) : HudRed, Left, Top, Length * Part, Thick);
	// Up to the half it comes back by itself
	Box(FLinearColor(0.f, 0.f, 0.f, 0.5f), Left + 0.5f * Length - 1.f, Top, 2.f, Thick);

	// Stamina: grey while he is out of breath
	constexpr float Thin = 8.f;
	const float Below = Top + Thick + 6.f;
	Box(FLinearColor(0.f, 0.f, 0.f, 0.55f), Left - 3.f, Below - 3.f, Length + 6.f, Thin + 6.f);
	Box(Health.IsExhausted() ? FLinearColor(0.3f, 0.3f, 0.3f, 0.9f) : FLinearColor(0.09f, 0.33f, 0.62f, 0.95f), Left, Below, Length * Health.GetStamina(), Thin);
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
		Write(FString::Printf(TEXT("%d / %d"), Weapons.GetAmmoOf(Pointed), UHasanWeaponsComponent::GetMagazineOf(Pointed)), HudGold, X, Y - 10.f, 32.f, EAlign::Middle);
	}
	const TCHAR* Note = Pointed == 0 ? TEXT("small ones go under the hoodie")
		: !Weapons.IsCarried(Pointed) ? TEXT("get it from your car")
		: UHasanWeaponsComponent::IsLong(Pointed) ? TEXT("everybody can see it") : TEXT("fits under the hoodie");
	Write(Note, FLinearColor(1.f, 1.f, 1.f, 0.7f), X, Y + 32.f, 22.f, EAlign::Middle);
}

void FHasanHud::DrawTrunk(const AHasanCharacter& Hasan)
{
	const UHasanWeaponsComponent& Weapons = *Hasan.Weapons;
	constexpr float PanelWidth = 640.f;
	constexpr float Row = 74.f;
	constexpr int32 Rows = UHasanWeaponsComponent::NumSlots - 1;
	const float Left = Wide - PanelWidth - 70.f;
	const float Top = 0.5f * (High - Row * Rows) - 20.f;
	const float Middle = Left + 0.5f * PanelWidth;

	Box(FLinearColor(0.01f, 0.012f, 0.016f, 0.78f), Left, Top - 74.f, PanelWidth, Row * Rows + 144.f);
	Box(HudGold, Left, Top - 74.f, PanelWidth, 4.f);
	Write(TEXT("On Hasan"), HudWhite, Left + 0.25f * PanelWidth, Top - 56.f, 32.f, EAlign::Middle);
	Write(TEXT("In the trunk"), HudWhite, Left + 0.75f * PanelWidth, Top - 56.f, 32.f, EAlign::Middle);
	Box(FLinearColor(1.f, 1.f, 1.f, 0.18f), Middle - 1.f, Top - 10.f, 2.f, Row * Rows);

	for (int32 Slot = 1; Slot <= Rows; ++Slot)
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
	else if (Hasan.IsAtTrunk() && !Weapons.IsWheelOpen())
	{
		Write(TEXT("E / D-pad right: open the trunk"), HudWhite, 0.5f * Wide, Y, 30.f, EAlign::Middle);
	}
	else if (Hasan.Melee->GetHint() && !Weapons.IsWheelOpen())
	{
		Write(Hasan.Melee->GetHint(), HudWhite, 0.5f * Wide, Y, 30.f, EAlign::Middle);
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
		Write(TEXT("FEIERABEND"), FLinearColor(HudRed.R, HudRed.G, HudRed.B, Shown), 0.5f * Wide, 0.5f * High - 70.f, 130.f, EAlign::Middle);
	}
}
