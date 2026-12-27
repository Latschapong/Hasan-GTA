// Grand Theft Automechatroniker

#include "HudMap.h"
#include "AutoMaterials.h"
#include "Bank.h"
#include "ChuteBag.h"
#include "DayTime.h"
#include "IslandMap.h"
#include "MapShapes.h"
#include "AutoPlayerSettings.h"
#include "Gym.h"
#include "HasanCar.h"
#include "ImpoundYard.h"
#include "Laedeli.h"
#include "Mission.h"
#include "Police.h"
#include "Rides.h"
#include "StyleShop.h"
#include "Tiefgarage.h"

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
#include "GameFramework/PlayerInput.h"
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
	const FLinearColor RouteColor(0.62f, 0.09f, 0.85f);

	constexpr double ArrivedDistance = 18.0;    // metres
	constexpr double LostDistance = 45.0;       // this far beside the route it looks for a new one

	/** Map metres (north is up) to the picture (0..1, down is up). */
	FVector2D PictureUV(const FVector2D& Map)
	{
		return FVector2D((Map.X - PictureFrom) / PictureSize, 1.0 - (Map.Y - PictureFrom) / PictureSize);
	}

	/** The player: an arrow with a dark outline. Angle: degrees clockwise from up. */
	void DrawArrow(FMapShapes& Shapes, const FVector2D& Place, float Angle, float Size)
	{
		const double Turn = FMath::DegreesToRadians(Angle);
		const FVector2D Ahead(FMath::Sin(Turn), -FMath::Cos(Turn));
		const FVector2D Side(-Ahead.Y, Ahead.X);
		for (const bool bOutline : { true, false })
		{
			const double S = bOutline ? Size * 1.35 : Size;
			const FLinearColor Color = bOutline ? FLinearColor(0.f, 0.f, 0.f, 1.f) : FLinearColor::White;
			const FVector2D Tip = Place + Ahead * S;
			const FVector2D Notch = Place - Ahead * (S * 0.35);
			Shapes.Polygon({ Tip, Place - Ahead * (S * 0.8) + Side * (S * 0.72), Notch }, Color);
			Shapes.Polygon({ Tip, Notch, Place - Ahead * (S * 0.8) - Side * (S * 0.72) }, Color);
		}
	}

	/** Where the police search, and where each of them looks. OnScreen: map metres to pixels. */
	template <typename FOnScreen>
	void DrawPolice(FMapShapes& Shapes, const AIslandMap& Island, const FOnScreen& OnScreen, double PixelsPerMeter, float Unit)
	{
		const APolice* Police = APolice::Find(Island.GetWorld());
		if (!Police || Police->GetStars() == 0)
		{
			return;
		}
		FVector Middle;
		double Radius = 0.0;
		if (Police->GetSearch(Middle, Radius))
		{
			const FVector Place = Island.MapPosition(Middle);
			const FVector2D Spot = OnScreen(FVector2D(Place.X, Place.Y));
			Shapes.Disc(Spot, static_cast<float>(Radius * 0.01 * PixelsPerMeter), FLinearColor(0.75f, 0.05f, 0.03f, 0.22f));
		}
		TArray<FPoliceEye> Eyes;
		Police->GetEyes(Eyes);
		// They blink red and blue while they see him
		const bool bRed = Police->IsSeen() && FMath::Fmod(FApp::GetCurrentTime(), 0.7) < 0.35;
		const FLinearColor Color = bRed ? FLinearColor(0.9f, 0.04f, 0.03f) : FLinearColor(0.05f, 0.2f, 0.95f);
		for (const FPoliceEye& Eye : Eyes)
		{
			const FVector From = Island.MapPosition(Eye.Place), To = Island.MapPosition(Eye.Place + Eye.Way.GetSafeNormal2D() * Eye.Reach);
			const FVector2D Spot = OnScreen(FVector2D(From.X, From.Y));
			if (Eye.bAir)
			{
				// The light of the helicopter on the ground
				Shapes.Disc(Spot, FMath::Max(3.f * Unit, static_cast<float>(Eye.Reach * 0.01 * PixelsPerMeter)), FLinearColor(1.f, 0.95f, 0.7f, 0.6f));
				continue;
			}
			if (!Police->IsSeen())
			{
				const FVector2D Look = OnScreen(FVector2D(To.X, To.Y)) - Spot;
				const FVector2D Aside(-Look.Y * 0.42, Look.X * 0.42);
				Shapes.Polygon({ Spot, Spot + Look * 0.9 - Aside, Spot + Look, Spot + Look * 0.9 + Aside }, FLinearColor(0.1f, 0.3f, 1.f, 0.25f));
			}
			const float Size = (Eye.bCar ? 6.5f : 4.5f) * Unit;
			Shapes.Disc(Spot, Size * 1.35f, FLinearColor(0.f, 0.f, 0.f, 0.9f));
			Shapes.Disc(Spot, Size, Color);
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

	/** Where the police keep Hasan's car. Null while they have not got it. */
	const AImpoundYard* FindYardWithCar(const AIslandMap& Island)
	{
		for (TActorIterator<AHasanCar> It(Island.GetWorld()); It; ++It)
		{
			const AImpoundYard* Yard = It->IsOwnedByHasan() ? AImpoundYard::Find(Island.GetWorld(), It->GetActorLocation()) : nullptr;
			if (Yard && Yard->Holds(*It))
			{
				return Yard;
			}
		}
		return nullptr;
	}

	/** Missions, jobs and Hasan's home. Where: map metres to the screen, false if it cannot be seen there. bFar: it may stand at the edge. */
	template <typename FWhere>
	void DrawPlaces(FMapShapes& Shapes, const AIslandMap& Island, float Size, const FWhere& Where)
	{
		const auto ToMap = [&Island](const FVector& Place)
		{
			const FVector Spot = Island.MapPosition(Place);
			return FVector2D(Spot.X, Spot.Y);
		};
		FVector2D Spot;
		if (const ATiefgarage* Home = ATiefgarage::Find(Island.GetWorld()); Home && Where(ToMap(Home->GetActorLocation()), false, Spot))
		{
			// A little house
			for (const double S : { Size * 1.3, Size * 0.95 })
			{
				const FLinearColor Color = S > Size ? FLinearColor::Black : FLinearColor(0.75f, 0.9f, 1.f);
				Shapes.Polygon({ Spot + FVector2D(-S * 0.7, -S * 0.1), Spot + FVector2D(S * 0.7, -S * 0.1), Spot + FVector2D(S * 0.7, S * 0.8), Spot + FVector2D(-S * 0.7, S * 0.8) }, Color);
				Shapes.Polygon({ Spot + FVector2D(0.0, -S), Spot + FVector2D(S, -S * 0.05), Spot + FVector2D(-S, -S * 0.05) }, Color);
			}
		}
		for (TActorIterator<AShopHouse> Shop(Island.GetWorld()); Shop; ++Shop)
		{
			if (Where(ToMap(Shop->GetActorLocation()), false, Spot))
			{
				// Green with a white cross: the village shop. Violet: clothes. Red, white and blue: the barber. Gold: a bank. Orange: petrol. Red: the gym
				const AStyleShop* Style = Cast<AStyleShop>(*Shop);
				const ALaedeli* Village = Cast<ALaedeli>(*Shop);
				const auto Bar = [&](double X, double Y, const FLinearColor& Color)
				{
					Shapes.Polygon({ Spot + FVector2D(-X, -Y), Spot + FVector2D(X, -Y), Spot + FVector2D(X, Y), Spot + FVector2D(-X, Y) }, Color);
				};
				Bar(Size * 0.85, Size * 0.85, FLinearColor::Black);
				if (Style && Style->GetKind() == EStyleShop::Barber)
				{
					Bar(Size * 0.68, Size * 0.68, FLinearColor(0.02f, 0.1f, 0.6f));
					Bar(Size * 0.68, Size * 0.4, FLinearColor::White);
					Bar(Size * 0.68, Size * 0.16, FLinearColor(0.75f, 0.03f, 0.03f));
				}
				else if (Style)
				{
					// A shirt
					Bar(Size * 0.68, Size * 0.68, FLinearColor(0.3f, 0.06f, 0.45f));
					Bar(Size * 0.24, Size * 0.42, FLinearColor::White);
					Shapes.Polygon({ Spot + FVector2D(-Size * 0.5, -Size * 0.42), Spot + FVector2D(Size * 0.5, -Size * 0.42), Spot + FVector2D(Size * 0.5, -Size * 0.1), Spot + FVector2D(-Size * 0.5, -Size * 0.1) }, FLinearColor::White);
				}
				else if (Shop->IsA<ABank>())
				{
					// A roof on three pillars
					const FLinearColor Gold(0.95f, 0.62f, 0.06f);
					Shapes.Polygon({ Spot + FVector2D(0.0, -Size * 0.62), Spot + FVector2D(Size * 0.62, -Size * 0.15), Spot + FVector2D(-Size * 0.62, -Size * 0.15) }, Gold);
					for (const double Pillar : { -0.44, 0.0, 0.44 })
					{
						const FVector2D Foot = Spot + FVector2D(Size * Pillar, Size * 0.2);
						const FVector2D Wide(Size * 0.11, 0.0), High(0.0, Size * 0.25);
						Shapes.Polygon({ Foot - Wide - High, Foot + Wide - High, Foot + Wide + High, Foot - Wide + High }, Gold);
					}
					Shapes.Polygon({ Spot + FVector2D(-Size * 0.62, Size * 0.5), Spot + FVector2D(Size * 0.62, Size * 0.5), Spot + FVector2D(Size * 0.62, Size * 0.66), Spot + FVector2D(-Size * 0.62, Size * 0.66) }, Gold);
				}
				else if (Shop->IsA<AGym>())
				{
					// A bar with a plate at each end
					Bar(Size * 0.68, Size * 0.68, FLinearColor(0.55f, 0.03f, 0.03f));
					Bar(Size * 0.5, Size * 0.08, FLinearColor::White);
					for (const double Plate : { -0.36, 0.36 })
					{
						const FVector2D Middle = Spot + FVector2D(Size * Plate, 0.0);
						const FVector2D Wide(Size * 0.1, 0.0), High(0.0, Size * 0.36);
						Shapes.Polygon({ Middle - Wide - High, Middle + Wide - High, Middle + Wide + High, Middle - Wide + High }, FLinearColor::White);
					}
				}
				else if (Village && Village->GetStyle() == ELaedeliStyle::Station)
				{
					// A drop
					Bar(Size * 0.68, Size * 0.68, FLinearColor(0.85f, 0.2f, 0.01f));
					Shapes.Polygon({ Spot + FVector2D(0.0, -Size * 0.55), Spot + FVector2D(Size * 0.32, Size * 0.12), Spot + FVector2D(-Size * 0.32, Size * 0.12) }, FLinearColor::White);
					Shapes.Disc(Spot + FVector2D(0.0, Size * 0.17), static_cast<float>(Size * 0.33), FLinearColor::White);
				}
				else
				{
					Bar(Size * 0.68, Size * 0.68, FLinearColor(0.03f, 0.35f, 0.12f));
					Bar(Size * 0.42, Size * 0.13, FLinearColor::White);
					Bar(Size * 0.13, Size * 0.42, FLinearColor::White);
				}
			}
		}
		for (TActorIterator<AChuteBag> Bag(Island.GetWorld()); Bag; ++Bag)
		{
			if (Bag->IsThere() && Where(ToMap(Bag->GetActorLocation()), false, Spot))
			{
				// A parachute from the front
				for (const double S : { Size * 1.2, Size * 0.95 })
				{
					const FLinearColor Color = S > Size ? FLinearColor::Black : FLinearColor(1.f, 0.35f, 0.05f);
					Shapes.Polygon({ Spot + FVector2D(-S * 0.55, -S * 0.7), Spot + FVector2D(S * 0.55, -S * 0.7), Spot + FVector2D(S, -S * 0.1), Spot + FVector2D(-S, -S * 0.1) }, Color);
					Shapes.Polygon({ Spot + FVector2D(-S * 0.8, -S * 0.1), Spot + FVector2D(S * 0.8, -S * 0.1), Spot + FVector2D(0.0, S * 0.85) }, S > Size ? FLinearColor::Black : FLinearColor::White);
				}
			}
		}
		const AMissions* Missions = AMissions::Find(Island.GetWorld());
		if (!Missions)
		{
			return;
		}
		TArray<FMissionMarker> Markers;
		Missions->GetMarkers(Markers);
		const FLinearColor Mark = UAutoPlayerSettings::Get()->GetInk(EInk::Mark);
		for (const FMissionMarker& Marker : Markers)
		{
			if (!Where(ToMap(Marker.Place), !Marker.bJob, Spot))
			{
				continue;
			}
			const float Round = Size * (Marker.bJob ? 0.55f : 0.85f);
			Shapes.Disc(Spot, Round * 1.35f, FLinearColor::Black);
			Shapes.Disc(Spot, Round, Mark);
			if (Marker.bStart && !Marker.bJob)
			{
				Shapes.Disc(Spot, Round * 0.4f, FLinearColor::Black);
			}
		}
	}

	/** A blue square with a white bar, like a sign of the police */
	void DrawYard(AHUD& Hud, const FVector2D& Place, float Size)
	{
		const float X = static_cast<float>(Place.X), Y = static_cast<float>(Place.Y);
		Hud.DrawRect(FLinearColor::White, X - Size * 0.6f, Y - Size * 0.6f, Size * 1.2f, Size * 1.2f);
		Hud.DrawRect(FLinearColor(0.02f, 0.12f, 0.7f), X - Size * 0.48f, Y - Size * 0.48f, Size * 0.96f, Size * 0.96f);
		Hud.DrawRect(FLinearColor::White, X - Size * 0.3f, Y - Size * 0.1f, Size * 0.6f, Size * 0.2f);
	}

	/** Where he wants to go: a diamond with a dark outline. */
	void DrawTarget(FMapShapes& Shapes, const FVector2D& Place, float Size)
	{
		const auto Diamond = [&](double S, const FLinearColor& Color)
		{
			Shapes.Polygon({ Place + FVector2D(0.0, -S), Place + FVector2D(S, 0.0), Place + FVector2D(0.0, S), Place + FVector2D(-S, 0.0) }, Color);
		};
		Diamond(Size * 1.4, FLinearColor::Black);
		Diamond(Size, RouteColor);
		Diamond(Size * 0.36, FLinearColor::White);
	}

	/** Text on a dark plate, so that it can be read above white streets. X is its right edge. */
	void DrawPlate(AHUD& Hud, const FString& Text, float Alpha, float Right, float Top, float Scale)
	{
		float Width = 0.f, Height = 0.f;
		Hud.GetTextSize(Text, Width, Height, GEngine->GetMediumFont(), Scale);
		const float Edge = 5.f * Scale;
		Hud.DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.65f * Alpha), Right - Width - 2.f * Edge, Top, Width + 2.f * Edge, Height + 2.f);
		DrawName(Hud, Text, FLinearColor(1.f, 1.f, 1.f, Alpha), Right - Edge, Top + 1.f, Scale, 1.f);
	}

	/** Map metres to pixels. Points that make no difference on the screen are left out. */
	template <class FPoint, class FOnScreen>
	TArray<FVector2D> LineOnScreen(TConstArrayView<FPoint> Way, const FOnScreen& OnScreen)
	{
		TArray<FVector2D> Line;
		Line.Reserve(Way.Num());
		for (int32 Index = 0; Index < Way.Num(); ++Index)
		{
			const FVector2D Spot = OnScreen(FVector2D(Way[Index].X, Way[Index].Y));
			if (Line.Num() == 0 || Index == Way.Num() - 1 || (Spot - Line.Last()).SizeSquared() > 6.0)
			{
				Line.Add(Spot);
			}
		}

		// Keep only the points where the line really bends (more than a third of a pixel)
		TBitArray<> Keep(false, Line.Num());
		TArray<FIntPoint, TInlineAllocator<32>> Open;
		if (Line.Num() > 2)
		{
			Keep[0] = true;
			Keep[Line.Num() - 1] = true;
			Open.Add(FIntPoint(0, Line.Num() - 1));
		}
		while (Open.Num() > 0)
		{
			const FIntPoint Part = Open.Pop();
			double Worst = 0.1;
			int32 Bend = INDEX_NONE;
			for (int32 Index = Part.X + 1; Index < Part.Y; ++Index)
			{
				const double Off = (FMath::ClosestPointOnSegment2D(Line[Index], Line[Part.X], Line[Part.Y]) - Line[Index]).SizeSquared();
				if (Off > Worst)
				{
					Worst = Off;
					Bend = Index;
				}
			}
			if (Bend != INDEX_NONE)
			{
				Keep[Bend] = true;
				Open.Add(FIntPoint(Part.X, Bend));
				Open.Add(FIntPoint(Bend, Part.Y));
			}
		}
		if (Line.Num() > 2)
		{
			int32 Num = 0;
			for (int32 Index = 0; Index < Line.Num(); ++Index)
			{
				if (Keep[Index])
				{
					Line[Num++] = Line[Index];
				}
			}
			Line.SetNum(Num);
		}
		return Line;
	}

	/** The rest of the way while a taxi or Kevin drives him, or nothing. */
	TArray<FVector2D> GetRide(const AIslandMap& Island, const FVector2D& Here)
	{
		constexpr double BesideRoute = 25.0;   // metres; further away it is the way of a car that only comes to him
		TArray<FVector2D> Way;
		const ARides* Rides = ARides::Find(Island.GetWorld());
		if (!Rides || !Rides->IsBusy())
		{
			return Way;
		}
		int32 First = INDEX_NONE;
		double Best = BesideRoute * BesideRoute;
		for (const FVector& Point : Rides->GetRoute())
		{
			const FVector2D Spot(Island.MapPosition(Point));
			const double Far = (Spot - Here).SizeSquared();
			if (Far < Best)
			{
				Best = Far;
				First = Way.Num();
			}
			Way.Add(Spot);
		}
		if (First == INDEX_NONE)
		{
			Way.Reset();
		}
		else
		{
			Way.RemoveAt(0, First);
		}
		return Way;
	}

	/** The way to the target, with a dark outline. */
	template <class FOnScreen>
	void DrawRoute(FMapShapes& Shapes, const TArray<FVector2D>& Way, const FOnScreen& OnScreen, float Thick, float Outline)
	{
		const TArray<FVector2D> Line = LineOnScreen<FVector2D>(Way, OnScreen);
		Shapes.Line(Line, Thick + 2.f * Outline, FLinearColor(0.05f, 0.f, 0.08f, 1.f));
		Shapes.Line(Line, Thick, RouteColor);
	}

	/**
	 * Houses, tracks and streets as sharp shapes. The painted picture has only one pixel for 1.8 m, so close up it is blurred;
	 * this covers what is painted there, in the same colours (see Tools/Map/overview.py).
	 */
	template <class FOnScreen>
	void DrawStreets(FMapShapes& Shapes, const FIslandData& Data, const FBox2D& Area, double PixelsPerMeter, const FOnScreen& OnScreen)
	{
		static const FLinearColor House(FColor(158, 146, 134)), Track(FColor(92, 84, 84)), Border(FColor(96, 90, 84)), Small(FColor(255, 255, 252));
		static const FLinearColor Colors[] = { FColor(232, 132, 66), FColor(240, 176, 80), FColor(250, 208, 96), FColor(252, 232, 158), Small, Small, FColor(236, 160, 104) };

		struct FStreet
		{
			TArray<FVector2D> Line;
			int32 Order;      // small ones first, so that the big ones lie on top
			float Width;
			FLinearColor Color;
		};
		TArray<FStreet> Streets;
		const auto AddStreet = [&](TConstArrayView<FVector3f> Points, EIslandRoad Kind, float Width)
		{
			const int32 Index = static_cast<int32>(Kind);
			const bool bBig = Kind <= EIslandRoad::Secondary || Kind == EIslandRoad::Link;
			// A little wider than real: easier to read
			Streets.Add(FStreet{ LineOnScreen<FVector3f>(Points, OnScreen), -Index, Width + (bBig ? 5.f : 3.f), Colors[Index] });
		};

		const float Scale = static_cast<float>(PixelsPerMeter);
		TMap<int32, FIntPoint> Shown; // road, first and last point: the pieces of the tiles in one go
		for (int32 TileY = Data.TileOf(Area.Min.Y); TileY <= Data.TileOf(Area.Max.Y); ++TileY)
		{
			for (int32 TileX = Data.TileOf(Area.Min.X); TileX <= Data.TileOf(Area.Max.X); ++TileX)
			{
				const FIslandTile& Tile = Data.Tile(TileX, TileY);
				for (const int32 Index : Tile.Buildings)
				{
					const FIslandBuilding& Building = Data.Buildings[Index];
					const FVector2D Side = FVector2D(FMath::Cos(Building.Yaw), FMath::Sin(Building.Yaw)) * (Building.Width * 0.5);
					const FVector2D Back = FVector2D(-FMath::Sin(Building.Yaw), FMath::Cos(Building.Yaw)) * (Building.Depth * 0.5);
					const FVector2D Middle(Building.X, Building.Y);
					Shapes.Polygon({ OnScreen(Middle - Side - Back), OnScreen(Middle + Side - Back), OnScreen(Middle + Side + Back), OnScreen(Middle - Side + Back) }, House);
				}
				for (const FIslandRoadPiece& Piece : Tile.Roads)
				{
					FIntPoint& Part = Shown.FindOrAdd(Piece.Road, FIntPoint(Piece.First, Piece.Last));
					Part = FIntPoint(FMath::Min(Part.X, Piece.First), FMath::Max(Part.Y, Piece.Last));
				}
			}
		}
		Shown.KeySort(TLess<int32>()); // always the same one on top
		for (const TPair<int32, FIntPoint>& Part : Shown)
		{
			const FIslandRoad& Road = Data.Roads[Part.Key];
			const TConstArrayView<FVector3f> Points(Road.Points.GetData() + Part.Value.X, Part.Value.Y - Part.Value.X + 1);
			if (Road.Kind == EIslandRoad::Rail)
			{
				Shapes.Line(LineOnScreen<FVector3f>(Points, OnScreen), 4.f * Scale, Track);
			}
			else
			{
				AddStreet(Points, Road.Kind, Road.Width);
			}
		}
		// The demo street is no road of the island (see Tools/Blender/world.py)
		const FVector3f Yard(static_cast<float>(Data.Start.X), static_cast<float>(Data.Start.Y), 0.f);
		if (Area.ExpandBy(200.0).IsInside(FVector2D(Yard.X, Yard.Y)))
		{
			const auto At = [&Yard](float X, float Y) { return Yard + FVector3f(X, Y, 0.f); };
			const FVector3f Round[] = { At(21, -60), At(99, -60), At(99, 60), At(21, 60), At(21, -60) };
			const FVector3f Ways[][2] = { { At(20.6f, 60), At(20.6f, 100) }, { At(20.6f, -60), At(20.6f, -100) }, { At(99, 0), At(142, 0) } };
			AddStreet(Round, EIslandRoad::Street, 7.5f);
			for (const FVector3f (&Way)[2] : Ways)
			{
				AddStreet(Way, EIslandRoad::Street, 7.5f);
			}
		}

		Streets.StableSort([](const FStreet& A, const FStreet& B) { return A.Order < B.Order; });
		for (const FStreet& Street : Streets)
		{
			Shapes.Line(Street.Line, (Street.Width + 3.2f) * Scale, Border);
		}
		for (const FStreet& Street : Streets)
		{
			Shapes.Line(Street.Line, Street.Width * Scale, Street.Color);
		}
	}

	FString DistanceText(float Meters)
	{
		return Meters < 995.f ? FString::Printf(TEXT("%d m"), FMath::RoundToInt32(Meters / 10.f) * 10) : FString::Printf(TEXT("%.1f km"), Meters / 1000.f);
	}
}

bool FHudMap::FindIsland(UWorld& World)
{
	if (!Island.IsValid())
	{
		for (TActorIterator<AIslandMap> It(&World); It; ++It)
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
	return Picture.IsValid() && Picture->GetResource();
}

bool FHudMap::DrawInto(AHUD& Hud, UCanvas& Canvas, const FBox2D& Area, float MetersWide)
{
	const APlayerController* Player = Hud.GetOwningPlayerController();
	const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	UWorld* World = Hud.GetWorld();
	const FVector2D Size = Area.GetSize();
	if (!World || !Pawn || !GEngine || !FindIsland(*World) || Size.X < 8.0 || Size.Y < 8.0)
	{
		return false;
	}
	const FVector Place = Island->MapPosition(Pawn->GetActorLocation());
	const double Scale = Size.X / FMath::Clamp(static_cast<double>(MetersWide), 50.0, PictureSize);
	const FVector2D Half = Size * (0.5 / Scale);
	const auto Limit = [](double Wanted, double Room)
	{
		return Room * 2.0 >= PictureSize ? PictureFrom + PictureSize * 0.5 : FMath::Clamp(Wanted, PictureFrom + Room, PictureFrom + PictureSize - Room);
	};
	const FVector2D Heart(Limit(Place.X, Half.X), Limit(Place.Y, Half.Y));
	const auto OnScreen = [&](const FVector2D& Map)
	{
		return Area.GetCenter() + FVector2D((Map.X - Heart.X) * Scale, (Heart.Y - Map.Y) * Scale);
	};

	// Only the part of the picture that fits. A high phone can show more sea than was painted
	Hud.DrawRect(PaperSea, static_cast<float>(Area.Min.X), static_cast<float>(Area.Min.Y), static_cast<float>(Size.X), static_cast<float>(Size.Y));
	const FVector2D From(FMath::Max(Heart.X - Half.X, PictureFrom), FMath::Min(Heart.Y + Half.Y, PictureFrom + PictureSize));
	const FVector2D To(FMath::Min(Heart.X + Half.X, PictureFrom + PictureSize), FMath::Max(Heart.Y - Half.Y, PictureFrom));
	FCanvasTileItem Tile(OnScreen(From), Picture->GetResource(), OnScreen(To) - OnScreen(From), PictureUV(From), PictureUV(To), FLinearColor::White);
	Tile.BlendMode = SE_BLEND_Opaque;
	Canvas.DrawItem(Tile);

	const float Unit = static_cast<float>(Size.X / 320.0);
	FMapShapes Shapes(Area);
	if (Scale > 0.25)
	{
		DrawStreets(Shapes, Island->GetData(), FBox2D(Heart - Half, Heart + Half), Scale, OnScreen);
	}
	if (Target.IsSet())
	{
		DrawRoute(Shapes, Route.GetRest(), OnScreen, 5.f * Unit, 1.5f * Unit);
	}
	else
	{
		DrawRoute(Shapes, GetRide(*Island, FVector2D(Place)), OnScreen, 5.f * Unit, 1.5f * Unit);
	}
	DrawPolice(Shapes, *Island, OnScreen, Scale, Unit);
	DrawPlaces(Shapes, *Island, 7.f * Unit, [&](const FVector2D& Map, bool, FVector2D& Out)
	{
		Out = OnScreen(Map);
		return Area.IsInside(Out);
	});
	if (Target.IsSet())
	{
		DrawTarget(Shapes, OnScreen(*Target), 8.f * Unit);
	}
	DrawArrow(Shapes, OnScreen(FVector2D(Place.X, Place.Y)), static_cast<float>(Pawn->GetActorRotation().Yaw - Island->GetActorRotation().Yaw) + 90.f, 10.f * Unit);
	Shapes.Draw(Canvas);

	const auto DrawInside = [&](const FVector2D& Spot, auto&& DrawMark)
	{
		if (Area.ExpandBy(-9.0 * Unit).IsInside(Spot))
		{
			DrawMark(Spot);
		}
	};
	DrawInside(OnScreen(Island->GetGarage()), [&](const FVector2D& Spot) { DrawGarage(Hud, Spot, 11.f * Unit); });
	if (const AImpoundYard* Yard = FindYardWithCar(*Island))
	{
		DrawInside(OnScreen(FVector2D(Island->MapPosition(Yard->GetActorLocation()))), [&](const FVector2D& Spot) { DrawYard(Hud, Spot, 11.f * Unit); });
	}
	return true;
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
	if (!FindIsland(*World))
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
	if (Restored.IsSet())
	{
		const FVector Goal = Island->MapPosition(Restored.GetValue());
		Restored.Reset();
		SetTarget(FVector2D(Goal.X, Goal.Y), Place);
	}
	FollowMission(Place);
	UpdateRoute(Place);

	if (bOpen)
	{
		DrawBigMap(Hud, Canvas, *Player, Place, PawnYaw);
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
	Pointer.Reset();
}

void FHudMap::SetTarget(const FVector2D& Place, const FVector& From)
{
	Target = Place;
	ArrivedTime = 0.f;
	NextPlan = 1.f;
	Route.Plan(Island->GetData(), From, Place);
}

bool FHudMap::GetWaypoint(FVector& OutPlace) const
{
	if (Restored.IsSet())
	{
		OutPlace = Restored.GetValue();
		return true;
	}
	const TOptional<FVector2D>& Own = bForMission ? OwnTarget : Target;
	if (!Own.IsSet() || !Island.IsValid())
	{
		return false;
	}
	OutPlace = Island->WorldPosition(FVector(Own->X, Own->Y, Island->GetData().GroundHeight(Own->X, Own->Y)));
	return true;
}

void FHudMap::ClearTarget()
{
	Target.Reset();
	Route.Clear();
}

void FHudMap::FollowMission(const FVector& Place)
{
	const AMissions* Missions = AMissions::Find(Island->GetWorld());
	if (Missions && Missions->IsInScene())
	{
		return;
	}
	TArray<FMissionMarker> Markers;
	if (Missions)
	{
		Missions->GetMarkers(Markers);
	}
	const FMissionMarker* Goal = Markers.FindByPredicate([](const FMissionMarker& Marker) { return !Marker.bStart; });
	if (Goal)
	{
		const FVector Spot = Island->MapPosition(Goal->Place);
		const FVector2D Wanted(Spot.X, Spot.Y);
		if (!MissionGoal.IsSet() || (*MissionGoal - Wanted).Size() > 40.0) // it may walk or drive
		{
			if (!bForMission)
			{
				OwnTarget = Target;
			}
			MissionGoal = Wanted;
			bForMission = true;
			SetTarget(Wanted, Place);
		}
	}
	else if (MissionGoal.IsSet())
	{
		MissionGoal.Reset();
		if (bForMission)
		{
			bForMission = false;
			ClearTarget();
			if (OwnTarget.IsSet())
			{
				SetTarget(FVector2D(*OwnTarget), Place);
			}
		}
		OwnTarget.Reset();
	}
}

void FHudMap::UpdateRoute(const FVector& Place)
{
	const float DeltaSeconds = static_cast<float>(FApp::GetDeltaTime());
	NextPlan = FMath::Max(0.f, NextPlan - DeltaSeconds);
	ArrivedTime = FMath::Max(0.f, ArrivedTime - DeltaSeconds);
	if (!Target.IsSet() || bOpen)
	{
		return;
	}
	const FVector2D Here(Place.X, Place.Y);
	const double Beside = Route.Follow(Here);
	// A place away from the streets counts as reached where the way ends
	if ((Here - *Target).Size() < ArrivedDistance || (!Route.IsEmpty() && Route.GetRemaining() < ArrivedDistance && Beside < ArrivedDistance))
	{
		ClearTarget();
		ArrivedTime = bForMission ? 0.f : 3.f; // there the mission says what comes next
	}
	else if ((Beside > LostDistance || Route.IsEmpty()) && NextPlan <= 0.f)
	{
		SetTarget(FVector2D(*Target), Place);
	}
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
	const auto OnScreen = [&](const FVector2D& Map)
	{
		const FVector2D Way = Map - Here;
		return Middle + FVector2D(FVector2D::DotProduct(Way, Right) / Scale, -FVector2D::DotProduct(Way, Ahead) / Scale);
	};
	FMapShapes Shapes(FBox2D(Corners[0], Corners[2]));
	const double Reach = FVector2D(Width * 0.5, Height * 0.62).Size() * Scale;
	DrawStreets(Shapes, Island->GetData(), FBox2D(Here - FVector2D(Reach, Reach), Here + FVector2D(Reach, Reach)), 1.0 / Scale, OnScreen);
	if (Target.IsSet())
	{
		DrawRoute(Shapes, Route.GetRest(), OnScreen, 6.f * Unit, 1.5f * Unit);
	}
	else
	{
		DrawRoute(Shapes, GetRide(*Island, Here), OnScreen, 6.f * Unit, 1.5f * Unit);
	}
	DrawPolice(Shapes, *Island, OnScreen, 1.0 / Scale, Unit);
	DrawPlaces(Shapes, *Island, 8.f * Unit, [&](const FVector2D& Map, bool bFar, FVector2D& Out)
	{
		Out = OnMap(Map - Here);
		return bFar || (OnScreen(Map) - Out).Size() < 1.0;
	});
	Shapes.Draw(Canvas);
	const FVector2D North = OnMap(FVector2D(0.0, 100000.0));
	DrawName(Hud, TEXT("N"), FLinearColor::White, static_cast<float>(North.X), static_cast<float>(North.Y) - 9.f * Unit, 1.1f * Unit, 0.5f);
	DrawGarage(Hud, OnMap(Island->GetGarage() - Here), 13.f * Unit);
	if (const AImpoundYard* Yard = FindYardWithCar(*Island))
	{
		DrawYard(Hud, OnMap(FVector2D(Island->MapPosition(Yard->GetActorLocation())) - Here), 13.f * Unit);
	}
	if (Target.IsSet())
	{
		DrawTarget(Shapes, OnMap(*Target - Here), 8.f * Unit);
		Shapes.Draw(Canvas);
		const float Rest = Route.IsEmpty() ? static_cast<float>((*Target - Here).Size()) : Route.GetRemaining();
		DrawPlate(Hud, DistanceText(Rest), 1.f, Left + Width - 4.f * Unit, Top + Height - 25.f * Unit, 1.1f * Unit);
	}
	else if (ArrivedTime > 0.f)
	{
		DrawPlate(Hud, TEXT("You are there"), FMath::Min(1.f, ArrivedTime), Left + Width - 4.f * Unit, Top + Height - 25.f * Unit, 1.1f * Unit);
	}
	DrawArrow(Shapes, Middle, PawnYaw - CameraYaw, 10.f * Unit);
	Shapes.Draw(Canvas);
}

void FHudMap::DrawPlace(AHUD& Hud, UCanvas& Canvas)
{
	const float Unit = Canvas.ClipY / 1080.f;
	const float Left = 24.f * Unit;
	const float Bottom = Canvas.ClipY - (56.f + 190.f + 10.f) * Unit; // just above the minimap
	const FString& Road = Island->GetRoadName();
	const ADayTime* Clock = ADayTime::Find(Hud.GetWorld());
	const FString Name = Clock ? Clock->GetClock() + TEXT("  ") + Island->GetPlaceName() : Island->GetPlaceName();
	DrawName(Hud, Name, FLinearColor(1.f, 0.88f, 0.6f), Left, Bottom - (Road.IsEmpty() ? 28.f : 48.f) * Unit, 1.6f * Unit, 0.f);
	DrawName(Hud, Road, FLinearColor(1.f, 1.f, 1.f, 0.9f), Left, Bottom - 19.f * Unit, 1.f * Unit, 0.f);
}

void FHudMap::DrawBigMap(AHUD& Hud, UCanvas& Canvas, const APlayerController& Player, const FVector& Place, float PawnYaw)
{
	const FVector2D Here(Place.X, Place.Y);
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

	// Shown is only what fits on the picture
	const FVector2D Screen(Canvas.ClipX, Canvas.ClipY);
	const auto Limit = [&Screen](const FVector2D& Wanted, double PixelsPerMeter)
	{
		const double HalfX = FMath::Min(Screen.X * 0.5 / PixelsPerMeter, PictureSize * 0.5);
		const double HalfY = FMath::Min(Screen.Y * 0.5 / PixelsPerMeter, PictureSize * 0.5);
		return FVector2D(FMath::Clamp(Wanted.X, PictureFrom + HalfX, PictureFrom + PictureSize - HalfX),
			FMath::Clamp(Wanted.Y, PictureFrom + HalfY, PictureFrom + PictureSize - HalfY));
	};
	// Pixels per metre: at first the whole island fits on the screen
	const auto PixelsPerMeter = [&] { return Canvas.ClipY / PictureSize * Zoom; };
	const auto FromMiddle = [&](const FVector2D& Spot) { return FVector2D(Spot.X - Screen.X * 0.5, Screen.Y * 0.5 - Spot.Y); };

	// The pointer begins on Hasan. Mouse or right stick; pushed against the border of the screen it moves the map
	Center = Limit(Center, PixelsPerMeter());
	if (!Pointer.IsSet())
	{
		const FVector2D Off = (Here - Center) * PixelsPerMeter();
		Pointer = FVector2D(Screen.X * 0.5 + Off.X, Screen.Y * 0.5 - Off.Y);
	}
	const double StickPace = 900.0 * Unit * DeltaSeconds;
	FVector2D Push(Stick(EKeys::Gamepad_RightX) * StickPace, -Stick(EKeys::Gamepad_RightY) * StickPace);
	if (Player.PlayerInput)
	{
		Push += FVector2D(Player.PlayerInput->GetRawKeyValue(EKeys::MouseX), -Player.PlayerInput->GetRawKeyValue(EKeys::MouseY)) * (1.2 * Unit);
	}
	const FVector2D Pushed = *Pointer + Push;
	Pointer = FVector2D(FMath::Clamp(Pushed.X, 0.0, Screen.X), FMath::Clamp(Pushed.Y, 0.0, Screen.Y));
	Center += FVector2D(Pushed.X - Pointer->X, Pointer->Y - Pushed.Y) / PixelsPerMeter();

	// What is under the pointer stays there while you zoom
	Center = Limit(Center, PixelsPerMeter());
	if (Closer != 0.f)
	{
		const FVector2D Under = Center + FromMiddle(*Pointer) / PixelsPerMeter();
		Zoom = FMath::Clamp(Zoom * FMath::Exp(Closer), 1.f, 9.f);
		Center = Under - FromMiddle(*Pointer) / PixelsPerMeter();
	}
	const double Scale = PixelsPerMeter();
	const double Pan = 900.0 * Unit / Scale * DeltaSeconds;
	Center.X += (Pressed(EKeys::D) + Pressed(EKeys::Right) - Pressed(EKeys::A) - Pressed(EKeys::Left) + Stick(EKeys::Gamepad_LeftX)) * Pan;
	Center.Y += (Pressed(EKeys::W) + Pressed(EKeys::Up) - Pressed(EKeys::S) - Pressed(EKeys::Down) + Stick(EKeys::Gamepad_LeftY)) * Pan;
	Center = Limit(Center, Scale);

	const auto OnScreen = [&](const FVector2D& Map)
	{
		return FVector2D(Canvas.ClipX * 0.5 + (Map.X - Center.X) * Scale, Canvas.ClipY * 0.5 - (Map.Y - Center.Y) * Scale);
	};

	// Choose a place to go to. The same place again, or the other button, and it is gone
	const bool bChoose = Player.WasInputKeyJustPressed(EKeys::LeftMouseButton) || Player.WasInputKeyJustPressed(EKeys::Enter) || Player.WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom);
	const bool bRemove = Player.WasInputKeyJustPressed(EKeys::RightMouseButton) || Player.WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left);
	const bool bOnTarget = Target.IsSet() && (OnScreen(*Target) - *Pointer).Size() < 16.0 * Unit;
	if (bRemove || (bChoose && bOnTarget))
	{
		bForMission = false;
		ClearTarget();
	}
	else if (bChoose)
	{
		bForMission = false;
		SetTarget(Center + FromMiddle(*Pointer) / Scale, Place);
	}

	Hud.DrawRect(PaperSea, 0.f, 0.f, Canvas.ClipX, Canvas.ClipY);
	FCanvasTileItem Tile(OnScreen(FVector2D(PictureFrom, PictureFrom + PictureSize)), Picture->GetResource(), FVector2D(PictureSize * Scale, PictureSize * Scale), FLinearColor::White);
	Tile.BlendMode = SE_BLEND_Opaque;
	Canvas.DrawItem(Tile);

	FMapShapes Shapes(FBox2D(FVector2D::ZeroVector, Screen));
	if (Scale > 0.8) // closer than the picture was painted for
	{
		const FVector2D Half = Screen * (0.5 / Scale);
		DrawStreets(Shapes, Island->GetData(), FBox2D(Center - Half, Center + Half), Scale, OnScreen);
	}
	if (Target.IsSet())
	{
		DrawRoute(Shapes, Route.GetRest(), OnScreen, 6.f * Unit, 2.f * Unit);
	}
	else
	{
		DrawRoute(Shapes, GetRide(*Island, FVector2D(Place)), OnScreen, 6.f * Unit, 2.f * Unit);
	}
	DrawPolice(Shapes, *Island, OnScreen, Scale, Unit);
	DrawPlaces(Shapes, *Island, 11.f * Unit, [&](const FVector2D& Map, bool, FVector2D& Out)
	{
		Out = OnScreen(Map);
		return true;
	});
	Shapes.Draw(Canvas);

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
	if (const AImpoundYard* Yard = FindYardWithCar(*Island))
	{
		const FVector2D Spot = OnScreen(FVector2D(Island->MapPosition(Yard->GetActorLocation())));
		DrawYard(Hud, Spot, 16.f * Unit);
		Label(TEXT("Your car (police)"), Spot + FVector2D(0.0, 22.0 * Unit), 1.2f * Unit, FLinearColor::White, true);
	}
	for (const bool bCities : { true, false })
	{
		for (const FIslandPlace& Town : Island->GetPlaces())
		{
			const bool bCity = Town.Name.EndsWith(TEXT(" HB")) || Town.Name == TEXT("Luzern") || Town.Name == TEXT("Schlieren") || Town.Name == TEXT("Andermatt");
			if (bCity == bCities)
			{
				Label(bCity ? Town.Name.Replace(TEXT(" HB"), TEXT("")) : Town.Name, OnScreen(FVector2D(Town.X, Town.Y)), (bCity ? 2.f : 1.15f) * Unit, FLinearColor::White, false);
			}
		}
	}
	if (Zoom > 2.f)
	{
		for (TActorIterator<AShopHouse> Shop(Island->GetWorld()); Shop; ++Shop)
		{
			const FVector Spot = Island->MapPosition(Shop->GetActorLocation());
			const AStyleShop* Style = Cast<AStyleShop>(*Shop);
			const ALaedeli* Village = Cast<ALaedeli>(*Shop);
			const TCHAR* Name = Shop->IsA<ABank>() ? TEXT("Kant\u00f6nlibank")
				: Shop->IsA<AGym>() ? TEXT("Muckibude Limmat")
				: Village && Village->GetStyle() == ELaedeliStyle::Station ? TEXT("Spritzli")
				: !Style ? TEXT("L\u00e4deli 24") : Style->GetKind() == EStyleShop::Barber ? TEXT("Coiffeur Chopf ab") : TEXT("Modehaus Zwirn");
			Label(Name, OnScreen(FVector2D(Spot.X, Spot.Y)) + FVector2D(0.0, 19.0 * Unit), 1.f * Unit, FLinearColor::White, false);
		}
	}
	DrawArrow(Shapes, You, PawnYaw + 90.f, 17.f * Unit);
	if (Target.IsSet())
	{
		const FVector2D Spot = OnScreen(*Target);
		DrawTarget(Shapes, Spot, 11.f * Unit);
		Shapes.Draw(Canvas);
		const FString Text = Route.IsEmpty() ? FString(TEXT("No road goes there")) : DistanceText(Route.GetRemaining());
		DrawName(Hud, Text, FLinearColor::White, static_cast<float>(Spot.X), static_cast<float>(Spot.Y) - 42.f * Unit, 1.3f * Unit, 0.5f);
	}

	// The pointer: a cross with a free middle, so that you see what you choose
	for (const bool bOutline : { true, false })
	{
		const FLinearColor Color = bOutline ? FLinearColor(0.f, 0.f, 0.f, 0.8f) : FLinearColor::White;
		const float Width = (bOutline ? 5.f : 2.f) * Unit;
		for (const FVector2D& Way : { FVector2D(1.0, 0.0), FVector2D(-1.0, 0.0), FVector2D(0.0, 1.0), FVector2D(0.0, -1.0) })
		{
			const FVector2D A = *Pointer + Way * ((bOutline ? 4.5 : 6.0) * Unit), B = *Pointer + Way * ((bOutline ? 18.5 : 17.0) * Unit);
			Shapes.Line({ A, B }, Width, Color);
		}
	}
	Shapes.Draw(Canvas);

	Hud.DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), 0.f, Canvas.ClipY - 44.f * Unit, Canvas.ClipX, 44.f * Unit);
	DrawName(Hud, TEXT("Go there: left click / A     Remove: right click / X     Move: WASD / left stick     Zoom: mouse wheel, Q E / LT RT     Close: M / Menu, B"), FLinearColor::White, Canvas.ClipX * 0.5f, Canvas.ClipY - 34.f * Unit, 1.2f * Unit, 0.5f);
	DrawName(Hud, TEXT("\u00a9 OpenStreetMap contributors, Overture Maps Foundation"), FLinearColor(1.f, 1.f, 1.f, 0.7f), Canvas.ClipX - 14.f * Unit, 10.f * Unit, 0.9f * Unit, 1.f);
}
