// Grand Theft Automechatroniker

#include "IslandMesher.h"

#include "Algo/BinarySearch.h"

namespace
{
	constexpr float FloorHeight = 3.1f;
	constexpr float WindowWidth = 3.2f;

	uint32 Mix(uint32 Value)
	{
		Value ^= Value >> 16;
		Value *= 0x7feb352dU;
		Value ^= Value >> 15;
		Value *= 0x846ca68bU;
		return Value ^ (Value >> 16);
	}

	/** Always the same "random" number 0..1 for the same input. */
	float Chance(uint32 A, uint32 B = 0)
	{
		return (Mix(A * 73856093U ^ (B + 1) * 19349663U) & 0xFFFF) / 65535.f;
	}

	/** Colours stay as on the screen (sRGB); the material turns them into light. */
	FColor Paint(uint32 Hex, float Brightness = 1.f)
	{
		const auto Part = [Hex, Brightness](int32 Shift)
		{
			return static_cast<uint8>(FMath::Clamp(((Hex >> Shift) & 0xFF) * Brightness, 0.f, 255.f));
		};
		return FColor(Part(16), Part(8), Part(0), 255);
	}

	constexpr uint32 AsphaltColor = 0x4B4C50;
	constexpr uint32 PavementColor = 0x96938C;
	constexpr uint32 LineColor = 0xE6E3DA;
	constexpr uint32 ZebraColor = 0xE3B11F;
	constexpr uint32 ConcreteColor = 0x9B978F;
	constexpr uint32 BallastColor = 0x75695D;
	constexpr uint32 SteelColor = 0x6C6A6A;

	/** Pictures on the ground repeat every 6 m. Counted from the middle of the piece, because Unreal stores small numbers more exactly. */
	FVector2D GroundUV(const FVector& Place, const FVector2D& Middle)
	{
		return FVector2D((Place.X - Middle.X) / 6.0, (Place.Y - Middle.Y) / 6.0);
	}

	FVector2D MiddleOf(const FIslandData& Data, int32 FirstColumn, int32 FirstRow, int32 Cells)
	{
		return FVector2D(Data.CellX(FirstColumn + Cells / 2), Data.CellX(FirstRow + Cells / 2));
	}

	/** Adds triangles in map coordinates; seen from outside, corners run counterclockwise. */
	class FIslandBuilder
	{
	public:
		FIslandBuilder(const FIslandData& InData, FIslandMesh& InMesh) : Data(InData), Mesh(InMesh) {}

		int32 Vertex(const FVector& Map, const FVector& Normal, const FVector2D& UV, FColor Color)
		{
			Mesh.Vertices.Add(IslandMesher::ToUnreal(Data, Map));
			Mesh.Normals.Add(FVector(Normal.X, -Normal.Y, Normal.Z));
			Mesh.UVs.Add(UV);
			return Mesh.Colors.Add(Color);
		}

		void Triangle(int32 A, int32 B, int32 C)
		{
			// Y is mirrored on the way to Unreal, which makes this clockwise: the front there
			Mesh.Triangles.Add(A);
			Mesh.Triangles.Add(B);
			Mesh.Triangles.Add(C);
		}

		void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D, FColor Color,
			const FVector2D& UVA = FVector2D(0, 1), const FVector2D& UVC = FVector2D(1, 0))
		{
			const FVector Normal = FVector::CrossProduct(B - A, D - A).GetSafeNormal();
			const int32 First = Vertex(A, Normal, UVA, Color);
			Vertex(B, Normal, FVector2D(UVC.X, UVA.Y), Color);
			Vertex(C, Normal, UVC, Color);
			Vertex(D, Normal, FVector2D(UVA.X, UVC.Y), Color);
			Triangle(First, First + 1, First + 2);
			Triangle(First, First + 2, First + 3);
		}

		void Corner(const FVector& A, const FVector& B, const FVector& C, FColor Color)
		{
			const FVector Normal = FVector::CrossProduct(B - A, C - A).GetSafeNormal();
			const int32 First = Vertex(A, Normal, FVector2D(0, 1), Color);
			Vertex(B, Normal, FVector2D(1, 1), Color);
			Vertex(C, Normal, FVector2D(0.5, 0), Color);
			Triangle(First, First + 1, First + 2);
		}

		const FIslandData& Data;
		FIslandMesh& Mesh;
	};

	/** A turned box to hang walls and roofs on. */
	struct FTurnedBox
	{
		FVector Middle;
		FVector Side;    // along the width
		FVector Back;    // along the depth

		FVector At(double U, double V, double Z) const { return Middle + Side * U + Back * V + FVector(0, 0, Z); }
	};

	void AddBox(FIslandBuilder& Builder, const FTurnedBox& F, double HalfW, double HalfD, double Z0, double Z1, FColor Color, bool bTop = true)
	{
		const double U[4] = { -HalfW, HalfW, HalfW, -HalfW };
		const double V[4] = { -HalfD, -HalfD, HalfD, HalfD };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const int32 Next = (Index + 1) % 4;
			Builder.Quad(F.At(U[Index], V[Index], Z0), F.At(U[Next], V[Next], Z0), F.At(U[Next], V[Next], Z1), F.At(U[Index], V[Index], Z1), Color);
		}
		if (bTop)
		{
			Builder.Quad(F.At(U[0], V[0], Z1), F.At(U[1], V[1], Z1), F.At(U[2], V[2], Z1), F.At(U[3], V[3], Z1), Color);
		}
	}

	// ---- Ground ----

	FColor GroundColor(const FIslandData& Data, int32 Column, int32 Row)
	{
		static const uint32 Colors[] = { 0x72894A, 0xA39A55, 0x4F6338, 0x858079, 0xE9EEF3, 0x8E8A80, 0x7D766C, 0x7C964F, 0x8A8F4C, 0x85827D, 0xCDBB8E };
		const int32 Cover = FMath::Min(static_cast<int32>(Data.CoverAt(Column, Row)), static_cast<int32>(UE_ARRAY_COUNT(Colors)) - 1);
		return Paint(Colors[Cover], 0.92f + 0.16f * Chance(Column, Row));
	}

	FVector GroundNormal(const FIslandData& Data, int32 Column, int32 Row, int32 Step)
	{
		const int32 Last = Data.Size - 1;
		const int32 C0 = FMath::Max(Column - Step, 0), C1 = FMath::Min(Column + Step, Last);
		const int32 R0 = FMath::Max(Row - Step, 0), R1 = FMath::Min(Row + Step, Last);
		const double SlopeX = (Data.GroundAt(C1, Row) - Data.GroundAt(C0, Row)) / ((C1 - C0) * Data.Cell);
		const double SlopeY = (Data.GroundAt(Column, R1) - Data.GroundAt(Column, R0)) / ((R1 - R0) * Data.Cell);
		return FVector(-SlopeX, -SlopeY, 1.0).GetSafeNormal();
	}

	/** Cells: how many along one side. Step: use only every Step-th height. */
	void AddGround(const FIslandData& Data, int32 FirstColumn, int32 FirstRow, int32 Cells, int32 Step, float SkirtDepth, FIslandMesh& Out)
	{
		// Nobody sees the bottom of the deep sea
		bool bVisible = false;
		for (int32 Row = FirstRow; Row <= FirstRow + Cells && !bVisible; Row += Step)
		{
			for (int32 Column = FirstColumn; Column <= FirstColumn + Cells && !bVisible; Column += Step)
			{
				bVisible = Data.GroundAt(Column, Row) > Data.SeaLevel - 8.f;
			}
		}
		if (!bVisible)
		{
			return;
		}

		FIslandBuilder Builder(Data, Out);
		const int32 Num = Cells / Step + 1;
		const int32 Base = Out.Vertices.Num();
		const FVector2D Middle = MiddleOf(Data, FirstColumn, FirstRow, Cells);
		for (int32 Y = 0; Y < Num; ++Y)
		{
			for (int32 X = 0; X < Num; ++X)
			{
				const int32 Column = FirstColumn + X * Step;
				const int32 Row = FirstRow + Y * Step;
				float Height = Data.GroundAt(Column, Row);
				if (Step > 1)
				{
					// From far away narrow rivers would disappear under the coarse ground: dig them wider
					const int32 Reach = Step / 2;
					for (int32 R = FMath::Max(Row - Reach, 0); R <= FMath::Min(Row + Reach, Data.Size - 1); ++R)
					{
						for (int32 C = FMath::Max(Column - Reach, 0); C <= FMath::Min(Column + Reach, Data.Size - 1); ++C)
						{
							if (Data.LevelAt(C, R) > FIslandData::NoWater)
							{
								Height = FMath::Min(Height, Data.GroundAt(C, R));
							}
						}
					}
				}
				const FVector Place(Data.CellX(Column), Data.CellX(Row), Height);
				Builder.Vertex(Place, GroundNormal(Data, Column, Row, Step), GroundUV(Place, Middle), GroundColor(Data, Column, Row));
			}
		}
		for (int32 Y = 0; Y + 1 < Num; ++Y)
		{
			for (int32 X = 0; X + 1 < Num; ++X)
			{
				const int32 A = Base + Y * Num + X;
				Builder.Triangle(A, A + 1, A + Num + 1);
				Builder.Triangle(A, A + Num + 1, A + Num);
			}
		}

		// A strip hanging down along the edge hides the gaps next to a coarser neighbour
		const auto Skirt = [&](int32 From, int32 To)
		{
			const FVector Down(0, 0, -SkirtDepth * 100.0);
			const int32 First = Out.Vertices.Num();
			for (const int32 Top : { From, To })
			{
				const FVector Place = Out.Vertices[Top] + Down;
				const FVector Normal = Out.Normals[Top];
				const FVector2D UV = Out.UVs[Top];
				const FColor Color = Out.Colors[Top];
				Out.Vertices.Add(Place);
				Out.Normals.Add(Normal);
				Out.UVs.Add(UV);
				Out.Colors.Add(Color);
			}
			Builder.Triangle(From, First, First + 1);
			Builder.Triangle(From, First + 1, To);
		};
		const int32 Top = (Num - 1) * Num;
		for (int32 Index = 0; Index + 1 < Num; ++Index)
		{
			Skirt(Base + Index, Base + Index + 1);                                         // south
			Skirt(Base + Top + Index + 1, Base + Top + Index);                             // north
			Skirt(Base + (Index + 1) * Num, Base + Index * Num);                           // west
			Skirt(Base + Index * Num + Num - 1, Base + (Index + 1) * Num + Num - 1);       // east
		}
	}

	void AddWater(const FIslandData& Data, int32 FirstColumn, int32 FirstRow, int32 Cells, int32 Step, FIslandMesh& Out)
	{
		FIslandBuilder Builder(Data, Out);
		const FColor Color = Paint(0x35607A);
		const FVector2D Middle = MiddleOf(Data, FirstColumn, FirstRow, Cells);
		for (int32 Row = FirstRow; Row < FirstRow + Cells; Row += Step)
		{
			for (int32 Column = FirstColumn; Column < FirstColumn + Cells; Column += Step)
			{
				const float Z[4] = { Data.LevelAt(Column, Row), Data.LevelAt(Column + Step, Row), Data.LevelAt(Column + Step, Row + Step), Data.LevelAt(Column, Row + Step) };
				if (Z[0] <= FIslandData::NoWater || Z[1] <= FIslandData::NoWater || Z[2] <= FIslandData::NoWater || Z[3] <= FIslandData::NoWater)
				{
					continue;
				}
				const double X0 = Data.CellX(Column), X1 = Data.CellX(Column + Step);
				const double Y0 = Data.CellX(Row), Y1 = Data.CellX(Row + Step);
				Builder.Quad(FVector(X0, Y0, Z[0]), FVector(X1, Y0, Z[1]), FVector(X1, Y1, Z[2]), FVector(X0, Y1, Z[3]), Color,
					GroundUV(FVector(X0, Y0, 0.0), Middle), GroundUV(FVector(X1, Y1, 0.0), Middle));
			}
		}
	}

	// ---- Roads ----

	/** Walks along a road and knows its left and right side. */
	class FRoadLine
	{
	public:
		explicit FRoadLine(const FIslandRoad& InRoad) : Road(InRoad) {}

		/** To the left, longer in tight bends so that the road keeps its width. */
		FVector Left(int32 Index) const
		{
			const FVector Before = Way(FMath::Max(Index - 1, 0));
			const FVector After = Way(FMath::Min(Index, Road.Points.Num() - 2));
			FVector Middle = (Before + After).GetSafeNormal();
			if (Middle.IsNearlyZero())
			{
				Middle = After;
			}
			const double Stretch = 1.0 / FMath::Max(FVector::DotProduct(Middle, After), 0.7);
			return FVector(-Middle.Y, Middle.X, 0.0) * Stretch;
		}

		FVector Point(int32 Index) const { return FVector(Road.Points[Index]); }

		FVector Way(int32 Segment) const
		{
			const FVector3f Step = Road.Points[Segment + 1] - Road.Points[Segment];
			return FVector(Step.X, Step.Y, 0.0).GetSafeNormal();
		}

		/** A strip between two distances from the middle (left is positive). */
		void Strip(FIslandBuilder& Builder, int32 First, int32 Last, double Right, double LeftSide, double Lift, FColor Color) const
		{
			const int32 Base = Builder.Mesh.Vertices.Num();
			const double Start = FMath::FloorToDouble(Road.Along[First] / 5.0);
			for (int32 Index = First; Index <= Last; ++Index)
			{
				const FVector Side = Left(Index);
				const FVector Middle = Point(Index) + FVector(0, 0, Lift);
				const double V = Road.Along[Index] / 5.0 - Start;
				Builder.Vertex(Middle + Side * Right, FVector::UpVector, FVector2D(Right / 5.0, V), Color);
				Builder.Vertex(Middle + Side * LeftSide, FVector::UpVector, FVector2D(LeftSide / 5.0, V), Color);
			}
			for (int32 Index = 0; Index < Last - First; ++Index)
			{
				const int32 A = Base + Index * 2;
				Builder.Triangle(A, A + 2, A + 3);
				Builder.Triangle(A, A + 3, A + 1);
			}
		}

		/** An upright strip; seen from the right side of the road if bFaceRight. */
		void Wall(FIslandBuilder& Builder, int32 First, int32 Last, double Side, double Z0, double Z1, FColor Color, bool bFaceRight) const
		{
			for (int32 Index = First; Index < Last; ++Index)
			{
				const FVector A = Point(Index) + Left(Index) * Side;
				const FVector B = Point(Index + 1) + Left(Index + 1) * Side;
				const FVector Low(0, 0, Z0), High(0, 0, Z1);
				if (bFaceRight)
				{
					Builder.Quad(A + Low, B + Low, B + High, A + High, Color);
				}
				else
				{
					Builder.Quad(B + Low, A + Low, A + High, B + High, Color);
				}
			}
		}

		const FIslandRoad& Road;
	};

	void AddRoad(const FIslandData& Data, const FIslandRoadPiece& Piece, FIslandMeshSet& Out)
	{
		const FIslandRoad& Road = Data.Roads[Piece.Road];
		const FRoadLine Line(Road);
		FIslandBuilder Asphalt(Data, Out[EIslandLayer::Asphalt]);
		FIslandBuilder Plain(Data, Out[EIslandLayer::Plain]);
		const double Half = Road.Width / 2;
		const float Length = Road.Along.Last();
		const int32 First = Piece.First;
		const int32 Last = Piece.Last;

		if (Road.Kind == EIslandRoad::Rail)
		{
			Line.Strip(Asphalt, First, Last, -Half, Half, 0.0, Paint(BallastColor));
			Line.Wall(Asphalt, First, Last, -Half, -0.6, 0.0, Paint(BallastColor), true);
			Line.Wall(Asphalt, First, Last, Half, -0.6, 0.0, Paint(BallastColor), false);
			for (const double Side : { -0.72, 0.72 })
			{
				Line.Strip(Plain, First, Last, Side - 0.05, Side + 0.05, 0.12, Paint(SteelColor));
				Line.Wall(Plain, First, Last, Side - 0.05, 0.0, 0.12, Paint(SteelColor, 0.7f), true);
				Line.Wall(Plain, First, Last, Side + 0.05, 0.0, 0.12, Paint(SteelColor, 0.7f), false);
			}
		}

		for (int32 Index = First; Index < Last; ++Index)
		{
			const float From = Road.Along[Index];
			const float To = Road.Along[Index + 1];
			const bool bFree = From >= Road.TrimStart && To <= Length - Road.TrimEnd;
			const int32 Beat = static_cast<int32>((From + To) * 0.5f / 5.f);

			if (bFree && Road.Kind == EIslandRoad::Motorway)
			{
				for (const double Side : { -Half + 0.5, -0.9, 0.9, Half - 0.5 })
				{
					Line.Strip(Asphalt, Index, Index + 1, Side - 0.1, Side + 0.1, 0.05, Paint(LineColor));
				}
				if (Beat % 2 == 0)
				{
					for (const double Side : { -Half / 2 - 0.2, Half / 2 + 0.2 })
					{
						Line.Strip(Asphalt, Index, Index + 1, Side - 0.08, Side + 0.08, 0.05, Paint(LineColor));
					}
				}
				// Crash barrier in the middle
				Line.Wall(Plain, Index, Index + 1, -0.12, 0.0, 0.8, Paint(0xA9ADAF), true);
				Line.Wall(Plain, Index, Index + 1, 0.12, 0.0, 0.8, Paint(0xA9ADAF), false);
				Line.Strip(Plain, Index, Index + 1, -0.12, 0.12, 0.8, Paint(0xB9BDBF));
			}
			else if (bFree && Beat % 2 == 0 && Road.Kind <= EIslandRoad::Tertiary)
			{
				Line.Strip(Asphalt, Index, Index + 1, -0.07, 0.07, 0.05, Paint(LineColor));
			}

			// Bridges: a pillar now and then. Below the tracks the bridge itself, too; for roads that is part of the surfaces
			if (Road.Deck[Index] && Road.Deck[Index + 1])
			{
				const FVector Down(0, 0, -0.9);
				const FVector A = Line.Point(Index) + Down, B = Line.Point(Index + 1) + Down;
				if (Road.Kind == EIslandRoad::Rail)
				{
					Line.Wall(Plain, Index, Index + 1, -Half, -0.9, 0.0, Paint(ConcreteColor), true);
					Line.Wall(Plain, Index, Index + 1, Half, -0.9, 0.0, Paint(ConcreteColor), false);
					const FVector LA = Line.Left(Index) * Half, LB = Line.Left(Index + 1) * Half;
					Plain.Quad(A + LA, B + LB, B - LB, A - LA, Paint(ConcreteColor, 0.7f));
				}

				const float Ground = Data.GroundHeight(A.X, A.Y);
				if (Index % 5 == 2 && A.Z - Ground > 2.5)
				{
					const FVector Along = Line.Way(Index);
					const FTurnedBox Frame{ FVector(A.X, A.Y, 0.0), Along, FVector(-Along.Y, Along.X, 0.0) };
					// Not in the middle of a road below
					bool bBlocked = false;
					for (const FIslandRoadPiece& Other : Data.Tile(Data.TileOf(A.X), Data.TileOf(A.Y)).Roads)
					{
						const FIslandRoad& Below = Data.Roads[Other.Road];
						for (int32 K = Other.First; K <= Other.Last && Other.Road != Piece.Road && !bBlocked; ++K)
						{
							bBlocked = (Below.Points[K] - FVector3f(A)).Size2D() < Below.Width / 2 + 3.5f;
						}
					}
					if (!bBlocked)
					{
						AddBox(Plain, Frame, 0.45, FMath::Min(Half * 0.55, 2.6), Ground - 1.0, A.Z, Paint(ConcreteColor, 0.9f), false);
					}
				}
			}
		}

		// Yellow zebra crossings in town, just before the junction
		if (Road.bUrban && Road.Kind >= EIslandRoad::Primary && Road.Kind <= EIslandRoad::Tertiary && Length > Road.TrimStart + Road.TrimEnd + 14.f)
		{
			const auto Zebra = [&](float Middle)
			{
				for (int32 Index = First; Index < Last; ++Index)
				{
					if (Middle < Road.Along[Index] || Middle >= Road.Along[Index + 1])
					{
						continue;
					}
					const float T = (Middle - Road.Along[Index]) / FMath::Max(Road.Along[Index + 1] - Road.Along[Index], 0.01f);
					const FVector Place = FMath::Lerp(Line.Point(Index), Line.Point(Index + 1), static_cast<double>(T));
					FVector Along = (Line.Point(Index + 1) - Line.Point(Index)).GetSafeNormal();
					const FVector Side = FVector(-Along.Y, Along.X, 0.0).GetSafeNormal();
					Along *= 1.4;
					for (double Offset = -Half + 0.7; Offset < Half - 0.4; Offset += 1.0)
					{
						const FVector Bar = Place + Side * Offset + FVector(0, 0, 0.055);
						Asphalt.Quad(Bar - Along - Side * 0.26, Bar + Along - Side * 0.26, Bar + Along + Side * 0.26, Bar - Along + Side * 0.26, Paint(ZebraColor));
					}
				}
			};
			if (Road.TrimStart > 0.f)
			{
				Zebra(Road.TrimStart + 1.6f);
			}
			if (Road.TrimEnd > 0.f && (Road.TrimStart <= 0.f || Length > Road.TrimStart + Road.TrimEnd + 32.f))
			{
				Zebra(Length - Road.TrimEnd - 1.6f);
			}
		}
	}

	/** Road surfaces with kerbs, soft edges and bridges. */
	void AddSurface(const FIslandData& Data, const FIslandSurface& Surface, const FVector2D& Middle, FIslandMeshSet& Out)
	{
		FIslandBuilder Plain(Data, Out[EIslandLayer::Plain]);
		const double HalfTile = Data.TileSize() / 2;
		const auto OnTileEdge = [&](const FVector3f& A, const FVector3f& B)
		{
			// Pieces are cut there, but the road goes on next door
			const auto Along = [HalfTile](double P, double Q) { return FMath::Abs(FMath::Abs(P) - HalfTile) < 0.02 && FMath::Abs(P - Q) < 0.02; };
			return Along(A.X - Middle.X, B.X - Middle.X) || Along(A.Y - Middle.Y, B.Y - Middle.Y);
		};

		for (int32 Layer = 0; Layer < FIslandSurface::NumLayers; ++Layer)
		{
			const TArray<FVector3f>& Corners = Surface.Corners[Layer];
			const TArray<uint16>& Triangles = Surface.Triangles[Layer];
			const bool bGreen = Layer == FIslandSurface::Green;
			const bool bRaised = bGreen || Layer == FIslandSurface::Pavement || Layer == FIslandSurface::DeckPavement;
			const bool bDeck = Layer == FIslandSurface::DeckAsphalt || Layer == FIslandSurface::DeckPavement;
			const FColor Color = bGreen ? Paint(0x6E9147) : Layer == FIslandSurface::Lines ? Paint(LineColor) : Paint(bRaised ? PavementColor : AsphaltColor, bRaised ? 1.f : 1.06f);

			FIslandBuilder Top(Data, Out[bGreen ? EIslandLayer::Ground : EIslandLayer::Asphalt]);
			const int32 Base = Top.Mesh.Vertices.Num();
			for (const FVector3f& Corner : Corners)
			{
				Top.Vertex(FVector(Corner), FVector::UpVector, GroundUV(FVector(Corner), Middle), Color);
			}
			for (int32 Index = 0; Index + 2 < Triangles.Num(); Index += 3)
			{
				Top.Triangle(Base + Triangles[Index], Base + Triangles[Index + 1], Base + Triangles[Index + 2]);
			}
			if (bDeck)
			{
				const int32 Below = Plain.Mesh.Vertices.Num();
				for (const FVector3f& Corner : Corners)
				{
					Plain.Vertex(FVector(Corner) - FVector(0, 0, 0.9), FVector(0, 0, -1), FVector2D(0, 0), Paint(ConcreteColor, 0.7f));
				}
				for (int32 Index = 0; Index + 2 < Triangles.Num(); Index += 3)
				{
					Plain.Triangle(Below + Triangles[Index], Below + Triangles[Index + 2], Below + Triangles[Index + 1]);
				}
			}
			if (bRaised)
			{
				// Kerbs: an edge that only one triangle has is the outline
				TArray<uint32> Edges;
				Edges.Reserve(Triangles.Num());
				for (int32 Index = 0; Index < Triangles.Num(); ++Index)
				{
					const uint32 A = Triangles[Index];
					const uint32 B = Triangles[Index % 3 == 2 ? Index - 2 : Index + 1];
					Edges.Add((A << 16) | B);
				}
				TArray<uint32> Sorted = Edges;
				Sorted.Sort();
				for (const uint32 Edge : Edges)
				{
					const FVector3f& A = Corners[Edge >> 16];
					const FVector3f& B = Corners[Edge & 0xFFFF];
					if (Algo::BinarySearch(Sorted, (Edge << 16) | (Edge >> 16)) == INDEX_NONE && !OnTileEdge(A, B))
					{
						const FVector Low(0, 0, -0.3);
						Plain.Quad(FVector(A) + Low, FVector(B) + Low, FVector(B), FVector(A), Paint(PavementColor, 1.1f));
					}
				}
			}
		}

		FIslandBuilder Soft(Data, Out[EIslandLayer::Ground]);
		for (int32 Index = 0; Index + 3 < Surface.SoftEdges.Num(); Index += 4)
		{
			const FVector3f& Outer = Surface.SoftEdges[Index + 3];
			const int32 Column = FMath::Clamp(FMath::RoundToInt32((Outer.X + Data.Border) / Data.Cell), 0, Data.Size - 1);
			const int32 Row = FMath::Clamp(FMath::RoundToInt32((Outer.Y + Data.Border) / Data.Cell), 0, Data.Size - 1);
			const FColor Color = GroundColor(Data, Column, Row);
			const int32 First = Soft.Mesh.Vertices.Num();
			for (const int32 Point : { 3, 2, 1, 0 })
			{
				const FVector Place(Surface.SoftEdges[Index + Point]);
				Soft.Vertex(Place, FVector::UpVector, GroundUV(Place, Middle), Color);
			}
			Soft.Triangle(First, First + 1, First + 2);
			Soft.Triangle(First, First + 2, First + 3);
		}

		for (int32 Index = 0; Index + 3 < Surface.Railings.Num(); Index += 4)
		{
			const FVector A(Surface.Railings[Index]), B(Surface.Railings[Index + 1]), OuterB(Surface.Railings[Index + 2]), OuterA(Surface.Railings[Index + 3]);
			const FVector Up(0, 0, 0.95), Down(0, 0, -0.9);
			const FColor Color = Paint(ConcreteColor);
			Plain.Quad(B, A, A + Up, B + Up, Color);
			Plain.Quad(OuterA + Down, OuterB + Down, OuterB + Up, OuterA + Up, Color);
			Plain.Quad(OuterA + Up, OuterB + Up, B + Up, A + Up, Color);
		}
	}

	// ---- Buildings ----

	void AddBuilding(const FIslandData& Data, const FIslandBuilding& House, uint32 Seed, bool bDetails, FIslandMeshSet& Out)
	{
		static const EIslandLayer Styles[] = { EIslandLayer::OldTown, EIslandLayer::CityBlock, EIslandLayer::Apartments, EIslandLayer::House,
			EIslandLayer::Hall, EIslandLayer::Glass, EIslandLayer::CityBlock, EIslandLayer::Plain };
		const int32 Style = FMath::Min<int32>(House.Style, UE_ARRAY_COUNT(Styles) - 1);
		FIslandBuilder Walls(Data, Out[Styles[Style]]);
		FIslandBuilder GroundFloor(Data, Out[EIslandLayer::GroundFloor]);
		FIslandBuilder Roof(Data, Out[EIslandLayer::Roof]);
		FIslandBuilder Plain(Data, Out[EIslandLayer::Plain]);

		const FVector Side(FMath::Cos(House.Yaw), FMath::Sin(House.Yaw), 0.0);
		const FTurnedBox F{ FVector(House.X, House.Y, House.Z), Side, FVector(-Side.Y, Side.X, 0.0) };
		const double HalfW = House.Width / 2, HalfD = House.Depth / 2;
		const float Tone = 0.94f + 0.1f * Chance(Seed, 1);
		const FColor WallColor = Paint(House.WallColor, Tone);
		const FColor RoofColor = Paint(House.RoofColor, 0.9f + 0.2f * Chance(Seed, 2));

		const int32 Floors = FMath::Max(1, FMath::RoundToInt32(House.Height / FloorHeight));
		const bool bShops = Style <= 2 && Floors >= 3;
		const double Split = bShops ? FloorHeight + 0.3 : 0.0;
		const double Shift = FMath::FloorToDouble(Chance(Seed, 3) * 4.f) * 0.25;  // other curtains next door

		const double U[4] = { -HalfW, HalfW, HalfW, -HalfW };
		const double V[4] = { -HalfD, -HalfD, HalfD, HalfD };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const int32 Next = (Index + 1) % 4;
			const double Length = Index % 2 == 0 ? House.Width : House.Depth;
			const double Windows = FMath::Max(1, FMath::RoundToInt32(Length / WindowWidth)) * 0.25;
			const auto Face = [&](FIslandBuilder& Builder, double Z0, double Z1, double V0, double V1, FColor Color)
			{
				Builder.Quad(F.At(U[Index], V[Index], Z0), F.At(U[Next], V[Next], Z0), F.At(U[Next], V[Next], Z1), F.At(U[Index], V[Index], Z1),
					Color, FVector2D(Shift, V1), FVector2D(Shift + Windows, V0));
			};
			Face(Walls, Split, House.Height, 0.0, (Floors - (bShops ? 1 : 0)) * 0.25, WallColor);
			if (bShops)
			{
				Face(GroundFloor, 0.0, Split, 0.0, 1.0, WallColor);
			}
			Face(Plain, -House.Sink, 0.0, 0.0, 1.0, Paint(ConcreteColor, 0.8f));
		}

		const double Top = House.Height;
		const double Rise = House.RoofHeight;
		if (House.Roof == 1)
		{
			// Gable roof: the ridge runs along the width, the roof sticks out a little
			constexpr double Out0 = 0.45;
			const double Low = Top - Rise * Out0 / HalfD;
			const double Long = FVector2D(HalfD + Out0, Rise).Size() / 4.0;
			const FVector2D UV0(0.0, Long), UV1(House.Width / 4.0, 0.0);
			Roof.Quad(F.At(-HalfW - Out0, -HalfD - Out0, Low), F.At(HalfW + Out0, -HalfD - Out0, Low), F.At(HalfW + Out0, 0, Top + Rise), F.At(-HalfW - Out0, 0, Top + Rise), RoofColor, UV0, UV1);
			Roof.Quad(F.At(HalfW + Out0, HalfD + Out0, Low), F.At(-HalfW - Out0, HalfD + Out0, Low), F.At(-HalfW - Out0, 0, Top + Rise), F.At(HalfW + Out0, 0, Top + Rise), RoofColor, UV0, UV1);
			Plain.Corner(F.At(HalfW, -HalfD, Top), F.At(HalfW, HalfD, Top), F.At(HalfW, 0, Top + Rise), WallColor);
			Plain.Corner(F.At(-HalfW, HalfD, Top), F.At(-HalfW, -HalfD, Top), F.At(-HalfW, 0, Top + Rise), WallColor);
			if (bDetails)
			{
				// The underside of the roof's edge, and a chimney
				const FColor Dark = Paint(House.RoofColor, 0.45f);
				Plain.Quad(F.At(-HalfW - Out0, 0, Top + Rise - 0.02), F.At(HalfW + Out0, 0, Top + Rise - 0.02), F.At(HalfW + Out0, -HalfD - Out0, Low - 0.02), F.At(-HalfW - Out0, -HalfD - Out0, Low - 0.02), Dark);
				Plain.Quad(F.At(HalfW + Out0, 0, Top + Rise - 0.02), F.At(-HalfW - Out0, 0, Top + Rise - 0.02), F.At(-HalfW - Out0, HalfD + Out0, Low - 0.02), F.At(HalfW + Out0, HalfD + Out0, Low - 0.02), Dark);
				if (Style <= 3)
				{
					FTurnedBox Chimney = F;
					Chimney.Middle = F.At((Chance(Seed, 4) - 0.5) * House.Width * 0.6, HalfD * 0.35, 0.0);
					AddBox(Plain, Chimney, 0.45, 0.35, Top + Rise * 0.4, Top + Rise + 0.7, Paint(0x8C6A58));
				}
			}
		}
		else if (House.Roof == 2)
		{
			const FVector Tip = F.At(0, 0, Top + Rise);
			for (int32 Index = 0; Index < 4; ++Index)
			{
				const int32 Next = (Index + 1) % 4;
				Plain.Corner(F.At(U[Index] * 1.04, V[Index] * 1.04, Top), F.At(U[Next] * 1.04, V[Next] * 1.04, Top), Tip, RoofColor);
			}
		}
		else
		{
			Roof.Quad(F.At(-HalfW, -HalfD, Top), F.At(HalfW, -HalfD, Top), F.At(HalfW, HalfD, Top), F.At(-HalfW, HalfD, Top), Paint(0x8D8A84, Tone), FVector2D::ZeroVector, FVector2D(0.05, 0.05));
			if (bDetails && Style != 7)
			{
				// Low wall around the flat roof, lift house on top
				for (int32 Index = 0; Index < 4; ++Index)
				{
					const int32 Next = (Index + 1) % 4;
					Plain.Quad(F.At(U[Index], V[Index], Top), F.At(U[Next], V[Next], Top), F.At(U[Next], V[Next], Top + 0.5), F.At(U[Index], V[Index], Top + 0.5), WallColor);
					Plain.Quad(F.At(U[Next], V[Next], Top), F.At(U[Index], V[Index], Top), F.At(U[Index], V[Index], Top + 0.5), F.At(U[Next], V[Next], Top + 0.5), WallColor);
				}
				if (House.Width > 13.f && Style != 6)
				{
					FTurnedBox Lift = F;
					Lift.Middle = F.At(House.Width * (Chance(Seed, 5) - 0.5) * 0.5, 0.0, 0.0);
					AddBox(Plain, Lift, 1.7, 1.5, Top, Top + 2.3, Paint(ConcreteColor));
				}
			}
		}
	}

	// ---- Trees ----

	/** A pointed or round body of rings; soft light because the normals point away from the middle. */
	void AddBody(FIslandBuilder& Builder, const FVector& Foot, const double (*Rings)[2], int32 NumRings, double Turn, double Softness, FColor Dark, FColor Light)
	{
		constexpr int32 Sides = 6;
		const int32 Base = Builder.Mesh.Vertices.Num();
		const double Low = Rings[0][1], High = Rings[NumRings - 1][1];
		for (int32 Ring = 0; Ring < NumRings; ++Ring)
		{
			const double Radius = Rings[Ring][0], Z = Rings[Ring][1];
			const double Up = (Z - Low) / FMath::Max(High - Low, 0.01);
			const FColor Color(
				static_cast<uint8>(FMath::Lerp(static_cast<double>(Dark.R), static_cast<double>(Light.R), Up)),
				static_cast<uint8>(FMath::Lerp(static_cast<double>(Dark.G), static_cast<double>(Light.G), Up)),
				static_cast<uint8>(FMath::Lerp(static_cast<double>(Dark.B), static_cast<double>(Light.B), Up)), 255);
			for (int32 Side = 0; Side < Sides; ++Side)
			{
				const double Angle = Turn + (Side + Ring * 0.5) * UE_DOUBLE_TWO_PI / Sides;
				const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
				Builder.Vertex(Foot + Out * Radius + FVector(0, 0, Z), (Out + FVector(0, 0, (Up - 0.3) * Softness)).GetSafeNormal(), FVector2D(Side / 3.0, Z / 3.0), Color);
			}
		}
		for (int32 Ring = 0; Ring + 1 < NumRings; ++Ring)
		{
			for (int32 Side = 0; Side < Sides; ++Side)
			{
				const int32 A = Base + Ring * Sides + Side, B = Base + Ring * Sides + (Side + 1) % Sides;
				Builder.Triangle(A, B, A + Sides);
				Builder.Triangle(B, B + Sides, A + Sides);
			}
		}
	}

	void AddTree(const FIslandData& Data, const FIslandTree& Tree, uint32 Seed, bool bDetails, double Fat, FIslandMeshSet& Out)
	{
		FIslandBuilder Leaves(Data, Out[EIslandLayer::Leaves]);
		const FVector Foot(Tree.X, Tree.Y, Data.GroundHeight(Tree.X, Tree.Y));
		const double H = Tree.Height;
		const double Turn = Chance(Seed, 1) * 6.28;
		const float Tone = 0.85f + 0.3f * Chance(Seed, 2);
		if (Tree.bLeafy)
		{
			const uint32 Greens[] = { 0x5E7C38, 0x6C8A3E, 0x54743A, 0x7A8F3F };
			const uint32 Green = Greens[Mix(Seed) % 4];
			const double R = H * 0.33 * Fat * (0.85 + 0.3 * Chance(Seed, 3));
			const double Rings[][2] = { { R * 0.35, bDetails ? H * 0.24 : 0.0 }, // far trees have no trunk, so the leaves reach the ground
				 { R, H * 0.48 }, { R * 0.86, H * 0.76 }, { R * 0.1, H } };
			AddBody(Leaves, Foot, Rings, 4, Turn, 2.0, Paint(Green, Tone * 0.55f), Paint(Green, Tone * 1.1f));
		}
		else
		{
			const double R = H * 0.21 * Fat * (0.85 + 0.3 * Chance(Seed, 3));
			const FColor Dark = Paint(0x26402A, Tone * 0.8f), Light = Paint(0x3F6238, Tone);
			const double Lower[][2] = { { R, bDetails ? H * 0.12 : 0.0 }, { R * 0.12, H * 0.68 } };
			const double Upper[][2] = { { R * 0.72, H * 0.45 }, { 0.02, H } };
			AddBody(Leaves, Foot, Lower, 2, Turn, 1.0, Dark, Light);
			AddBody(Leaves, Foot, Upper, 2, Turn + 0.5, 1.0, Dark, Light);
		}
		if (bDetails)
		{
			FIslandBuilder Trunks(Data, Out[EIslandLayer::Plain]);
			const double Thick = 0.09 + H * 0.013;
			const FTurnedBox F{ Foot, FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0.0), FVector(-FMath::Sin(Turn), FMath::Cos(Turn), 0.0) };
			AddBox(Trunks, F, Thick, Thick, -0.4, H * 0.3, Paint(0x5B4633, Tone), false);
		}
	}
}

FVector IslandMesher::ToUnreal(const FIslandData& Data, const FVector& Map)
{
	return FVector((Map.X - Data.Start.X) * 100.0, (Data.Start.Y - Map.Y) * 100.0, (Map.Z - Data.Start.Z) * 100.0);
}

FVector IslandMesher::ToMap(const FIslandData& Data, const FVector& Unreal)
{
	return FVector(Unreal.X / 100.0 + Data.Start.X, Data.Start.Y - Unreal.Y / 100.0, Unreal.Z / 100.0 + Data.Start.Z);
}

void IslandMesher::BuildTile(const FIslandData& Data, int32 TileX, int32 TileY, FIslandMeshSet& Out)
{
	constexpr int32 Cells = FIslandData::TileCells;
	AddGround(Data, TileX * Cells, TileY * Cells, Cells, 1, 2.f, Out[EIslandLayer::Ground]);
	AddWater(Data, TileX * Cells, TileY * Cells, Cells, 1, Out[EIslandLayer::Water]);

	const FIslandTile& Tile = Data.Tile(TileX, TileY);
	for (const FIslandRoadPiece& Piece : Tile.Roads)
	{
		AddRoad(Data, Piece, Out);
	}
	if (Tile.Surface != INDEX_NONE)
	{
		AddSurface(Data, Data.Surfaces[Tile.Surface], MiddleOf(Data, TileX * Cells, TileY * Cells, Cells), Out);
	}
	for (const int32 Index : Tile.Buildings)
	{
		AddBuilding(Data, Data.Buildings[Index], Index, true, Out);
	}
	for (const int32 Index : Tile.Trees)
	{
		AddTree(Data, Data.Trees[Index], Index, true, 1.0, Out);
	}
}

void IslandMesher::BuildBlock(const FIslandData& Data, int32 BlockX, int32 BlockY, FIslandMeshSet& Out)
{
	constexpr int32 Tiles = FIslandData::BlockTiles;
	constexpr int32 Cells = FIslandData::TileCells * Tiles;
	AddGround(Data, BlockX * Cells, BlockY * Cells, Cells, 4, 8.f, Out[EIslandLayer::Ground]);
	AddWater(Data, BlockX * Cells, BlockY * Cells, Cells, 2, Out[EIslandLayer::Water]);

	FIslandBuilder Asphalt(Data, Out[EIslandLayer::Asphalt]);
	for (int32 TileY = BlockY * Tiles; TileY < (BlockY + 1) * Tiles; ++TileY)
	{
		for (int32 TileX = BlockX * Tiles; TileX < (BlockX + 1) * Tiles; ++TileX)
		{
			const FIslandTile& Tile = Data.Tile(TileX, TileY);
			for (const FIslandRoadPiece& Piece : Tile.Roads)
			{
				const FIslandRoad& Road = Data.Roads[Piece.Road];
				if (Road.Kind != EIslandRoad::Rail)
				{
					// A bit higher than up close, because the coarse ground would cover it
					FRoadLine(Road).Strip(Asphalt, Piece.First, Piece.Last, -Road.Width / 2, Road.Width / 2, 0.9, Paint(AsphaltColor, 1.15f));
				}
			}
			for (const int32 Index : Tile.Buildings)
			{
				AddBuilding(Data, Data.Buildings[Index], Index, false, Out);
			}
			for (const int32 Index : Tile.Trees)
			{
				if (Index % 4 == 0)
				{
					AddTree(Data, Data.Trees[Index], Index, false, 1.75, Out);
				}
			}
		}
	}
}

void IslandMesher::MergeSolid(const FIslandMeshSet& In, FIslandMesh& Out)
{
	for (int32 Layer = 0; Layer < static_cast<int32>(EIslandLayer::Count); ++Layer)
	{
		if (Layer == static_cast<int32>(EIslandLayer::Leaves) || Layer == static_cast<int32>(EIslandLayer::Water))
		{
			continue;
		}
		const FIslandMesh& Part = In.Layers[Layer];
		const int32 Base = Out.Vertices.Num();
		Out.Vertices.Append(Part.Vertices);
		Out.Triangles.Reserve(Out.Triangles.Num() + Part.Triangles.Num());
		for (const int32 Index : Part.Triangles)
		{
			Out.Triangles.Add(Base + Index);
		}
	}
}
