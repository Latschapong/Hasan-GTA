// Grand Theft Automechatroniker

#include "IslandMesher.h"

#include "Algo/BinarySearch.h"

namespace
{
	/** Metres that markings lie above the line of the road. The asphalt is not quite as low as the line everywhere. */
	constexpr double PaintLift = 0.05;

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
	constexpr uint32 KerbColor = 0xBDB9B0;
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

	FVector GroundNormal(const FIslandData& Data, int32 Column, int32 Row, int32 Step)
	{
		const int32 Last = Data.Size - 1;
		const int32 C0 = FMath::Max(Column - Step, 0), C1 = FMath::Min(Column + Step, Last);
		const int32 R0 = FMath::Max(Row - Step, 0), R1 = FMath::Min(Row + Step, Last);
		const double SlopeX = (Data.GroundAt(C1, Row) - Data.GroundAt(C0, Row)) / ((C1 - C0) * Data.Cell);
		const double SlopeY = (Data.GroundAt(Column, R1) - Data.GroundAt(Column, R0)) / ((R1 - R0) * Data.Cell);
		return FVector(-SlopeX, -SlopeY, 1.0).GetSafeNormal();
	}

	FColor GroundColor(const FIslandData& Data, int32 Column, int32 Row)
	{
		static const uint32 Colors[] = { 0x72894A, 0xA39A55, 0x4F6338, 0x858079, 0xE9EEF3, 0x8E8A80, 0x7D766C, 0x7C964F, 0x8A8F4C, 0x85827D, 0xCDBB8E };
		const int32 Cover = FMath::Min(static_cast<int32>(Data.CoverAt(Column, Row)), static_cast<int32>(UE_ARRAY_COUNT(Colors)) - 1);
		const EIslandCover Kind = Data.CoverAt(Column, Row);
		// Paving stones only where it is nearly level; the banks between the houses are green
		const bool bPaved = (Kind == EIslandCover::Town || Kind == EIslandCover::Works) && GroundNormal(Data, Column, Row, 1).Z > 0.955;
		FColor Color = Paint(Colors[Kind == EIslandCover::Town && !bPaved ? static_cast<int32>(EIslandCover::Park) : Cover], 0.92f + 0.16f * Chance(Column, Row));
		// The last part of the colour says what grows there: 255 grass, 0 paving stones between the houses
		Color.A = bPaved ? 0 : 255;
		return Color;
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

		/** Straight up from the road, which leans back on a slope. */
		FVector Normal(int32 Index) const
		{
			const FVector3f Step = Road.Points[FMath::Min(Index + 1, Road.Points.Num() - 1)] - Road.Points[FMath::Max(Index - 1, 0)];
			const double Flat = FMath::Max(static_cast<double>(Step.Size2D()), 0.01);
			return FVector(-Step.X * Step.Z / Flat, -Step.Y * Step.Z / Flat, Flat).GetSafeNormal();
		}

		/** A line painted between two lengths along the road, or a bar across it when it is short. */
		void Paint(FIslandBuilder& Builder, int32 First, int32 Last, double From, double To, double Right, double LeftSide, FColor Color) const
		{
			for (int32 Index = First; Index < Last; ++Index)
			{
				const double A = Road.Along[Index], B = Road.Along[Index + 1];
				const double Start = FMath::Max(A, From), Stop = FMath::Min(B, To);
				if (Stop - Start < 0.02)
				{
					continue;
				}
				const auto At = [&](double S, double Side)
				{
					const double T = (S - A) / (B - A);
					return FMath::Lerp(Point(Index) + Left(Index) * Side, Point(Index + 1) + Left(Index + 1) * Side, T) + FVector(0, 0, PaintLift);
				};
				Builder.Quad(At(Start, Right), At(Stop, Right), At(Stop, LeftSide), At(Start, LeftSide), Color);
			}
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
				const FVector Up = Normal(Index);
				Builder.Vertex(Middle + Side * Right, Up, FVector2D(Right / 5.0, V), Color);
				Builder.Vertex(Middle + Side * LeftSide, Up, FVector2D(LeftSide / 5.0, V), Color);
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

	constexpr double DeckThickness = 0.4;  // the same as SLAB in Tools/Map/bridges.py

	/** A beam below a bridge: wide at the top, a bit narrower at its underside. */
	void AddGirder(FIslandBuilder& Builder, const FRoadLine& Line, int32 Index, double Middle, double HalfTop, double HalfBottom, double Depth)
	{
		const FVector P = Line.Point(Index), Q = Line.Point(Index + 1), L = Line.Left(Index), M = Line.Left(Index + 1);
		const FVector High(0, 0, -DeckThickness), Low(0, 0, -DeckThickness - Depth);
		const FColor Color = Paint(ConcreteColor, 0.92f);
		Builder.Quad(P + L * (Middle - HalfBottom) + Low, Q + M * (Middle - HalfBottom) + Low, Q + M * (Middle - HalfTop) + High, P + L * (Middle - HalfTop) + High, Color);
		Builder.Quad(Q + M * (Middle + HalfBottom) + Low, P + L * (Middle + HalfBottom) + Low, P + L * (Middle + HalfTop) + High, Q + M * (Middle + HalfTop) + High, Color);
		Builder.Quad(P + L * (Middle + HalfBottom) + Low, Q + M * (Middle + HalfBottom) + Low, Q + M * (Middle - HalfBottom) + Low, P + L * (Middle - HalfBottom) + Low, Paint(ConcreteColor, 0.75f));
	}

	/** A railway: gravel, sleepers and rails. On a level crossing the rails lie flush between panels. */
	void AddTracks(const FIslandData& Data, const FRoadLine& Line, const FIslandRoadPiece& Piece, FIslandMeshSet& Out)
	{
		const FIslandRoad& Road = Line.Road;
		FIslandBuilder Asphalt(Data, Out[EIslandLayer::Asphalt]);
		FIslandBuilder Plain(Data, Out[EIslandLayer::Plain]);
		const double Half = Road.Width / 2;
		const double Length = Road.Along.Last();
		const FColor Gravel = Paint(BallastColor), Steel = Paint(SteelColor), Side = Paint(SteelColor, 0.7f);

		for (int32 Index = Piece.First; Index < Piece.Last; ++Index)
		{
			// Cut where a crossing begins or ends
			const double Cuts[4] = { Road.Along[Index], FMath::Clamp<double>(Road.TrimStart, Road.Along[Index], Road.Along[Index + 1]),
				FMath::Clamp<double>(Length - Road.TrimEnd, Road.Along[Index], Road.Along[Index + 1]), Road.Along[Index + 1] };
			for (int32 Cut = 0; Cut < 3; ++Cut)
			{
				const double From = Cuts[Cut], To = Cuts[Cut + 1];
				if (To - From < 0.05)
				{
					continue;
				}
				const auto At = [&](double S, double Across, double Up)
				{
					const double T = (S - Road.Along[Index]) / (Road.Along[Index + 1] - Road.Along[Index]);
					return FMath::Lerp(Line.Point(Index) + Line.Left(Index) * Across, Line.Point(Index + 1) + Line.Left(Index + 1) * Across, T) + FVector(0, 0, Up);
				};
				const auto Flat = [&](FIslandBuilder& Builder, double S0, double S1, double Right, double Left, double Up, FColor Color)
				{
					Builder.Quad(At(S0, Right, Up), At(S1, Right, Up), At(S1, Left, Up), At(S0, Left, Up), Color, FVector2D(S0 / 5.0, Right / 5.0), FVector2D(S1 / 5.0, Left / 5.0));
				};
				const auto Upright = [&](FIslandBuilder& Builder, double S0, double S1, double Across, double Low, double High, FColor Color, bool bFaceRight)
				{
					const FVector A = At(S0, Across, 0.0), B = At(S1, Across, 0.0), L(0, 0, Low), H(0, 0, High);
					bFaceRight ? Builder.Quad(A + L, B + L, B + H, A + H, Color) : Builder.Quad(B + L, A + L, A + H, B + H, Color);
				};

				const double Middle = (From + To) / 2;
				const bool bCrossing = Middle < Road.TrimStart || Middle > Length - Road.TrimEnd;
				if (bCrossing)
				{
					Flat(Plain, From, To, -1.35, 1.35, 0.02, Paint(0x3C3D3F));
					for (const double Rail : { -0.72, 0.72 })
					{
						Flat(Plain, From, To, Rail - 0.05, Rail + 0.05, 0.035, Paint(0x9A9B9D));
					}
					continue;
				}
				Flat(Asphalt, From, To, -Half, Half, 0.0, Gravel);
				Upright(Asphalt, From, To, -Half, -0.6, 0.0, Gravel, true);
				Upright(Asphalt, From, To, Half, -0.6, 0.0, Gravel, false);
				for (double Sleeper = FMath::CeilToDouble(From / 1.25) * 1.25; Sleeper + 0.26 < To; Sleeper += 1.25)
				{
					Flat(Plain, Sleeper, Sleeper + 0.26, -1.25, 1.25, 0.03, Paint(0x8D8980));
				}
				for (const double Rail : { -0.72, 0.72 })
				{
					Flat(Plain, From, To, Rail - 0.05, Rail + 0.05, 0.14, Steel);
					Upright(Plain, From, To, Rail - 0.05, 0.0, 0.14, Side, true);
					Upright(Plain, From, To, Rail + 0.05, 0.0, 0.14, Side, false);
				}
				if (Road.Deck[Index] && Road.Deck[Index + 1])
				{
					// The bridge: a trough with low walls
					const FColor Concrete = Paint(ConcreteColor), Shade = Paint(ConcreteColor, 0.72f);
					const double Edge = Half + 0.35;
					for (const bool bRight : { true, false })
					{
						const double Outer = bRight ? -Edge : Edge, Inner = bRight ? -Half : Half;
						Upright(Plain, From, To, Outer, -DeckThickness, 0.55, Concrete, bRight);
						Upright(Plain, From, To, Inner, 0.0, 0.55, Concrete, !bRight);
						Flat(Plain, From, To, bRight ? Outer : Inner, bRight ? Inner : Outer, 0.55, Concrete);
					}
					const FVector Down(0, 0, -DeckThickness);
					Plain.Quad(At(From, Edge, 0) + Down, At(To, Edge, 0) + Down, At(To, -Edge, 0) + Down, At(From, -Edge, 0) + Down, Shade);
				}
			}
			if (Road.Deck[Index] && Road.Deck[Index + 1])
			{
				AddGirder(Plain, Line, Index, 0.0, 1.5, 1.2, 1.5);
			}
		}
	}

	/** Walls, beams and columns that hold up a bridge. */
	void AddBlock(const FIslandData& Data, const FIslandBlock& Block, FIslandMesh& Out)
	{
		FIslandBuilder Builder(Data, Out);
		const double C = FMath::Cos(Block.Yaw), S = FMath::Sin(Block.Yaw);
		const FTurnedBox F{ FVector(Block.X, Block.Y, 0.0), FVector(C, S, 0.0), FVector(-S, C, 0.0) };
		const FColor Color = Paint(ConcreteColor, 0.95f);
		if (!Block.bRound)
		{
			AddBox(Builder, F, Block.HalfWidth, Block.HalfDepth, Block.Low, Block.High, Color);
			// The underside of a beam can be seen from below
			Builder.Quad(F.At(-Block.HalfWidth, Block.HalfDepth, Block.Low), F.At(Block.HalfWidth, Block.HalfDepth, Block.Low),
				F.At(Block.HalfWidth, -Block.HalfDepth, Block.Low), F.At(-Block.HalfWidth, -Block.HalfDepth, Block.Low), Paint(ConcreteColor, 0.75f));
			return;
		}
		constexpr int32 Sides = 12;
		const int32 Base = Out.Vertices.Num();
		for (int32 Side = 0; Side <= Sides; ++Side)
		{
			const double Angle = Side * UE_DOUBLE_TWO_PI / Sides;
			const FVector Away(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
			const FVector Place = FVector(Block.X, Block.Y, 0.0) + Away * Block.HalfWidth;
			Builder.Vertex(Place + FVector(0, 0, Block.Low), Away, FVector2D(0, 0), Color);
			Builder.Vertex(Place + FVector(0, 0, Block.High), Away, FVector2D(0, 0), Color);
		}
		for (int32 Side = 0; Side < Sides; ++Side)
		{
			const int32 A = Base + Side * 2;
			Builder.Triangle(A, A + 2, A + 3);
			Builder.Triangle(A, A + 3, A + 1);
		}
	}

	/** Is there a road of this kind at this place, no further than Beyond metres from its edge? */
	bool IsOnRoad(const FIslandData& Data, const FVector& Place, EIslandRoad Kind, double Beyond)
	{
		for (const FIslandRoad& Road : Data.Roads)
		{
			if (Road.Kind != Kind)
			{
				continue;
			}
			const double Reach = Road.Width / 2 + Beyond;
			for (int32 Index = 0; Index + 1 < Road.Points.Num(); ++Index)
			{
				const FVector A(Road.Points[Index]), B(Road.Points[Index + 1]);
				if (FMath::Abs(A.X - Place.X) > 20.0 || FMath::Abs(A.Y - Place.Y) > 20.0 || FMath::Abs(A.Z - Place.Z) > 3.0)
				{
					continue;
				}
				const FVector Step(B.X - A.X, B.Y - A.Y, 0.0), Way(Place.X - A.X, Place.Y - A.Y, 0.0);
				const double Share = FMath::Clamp(FVector::DotProduct(Way, Step) / FMath::Max(FVector::DotProduct(Step, Step), 0.01), 0.0, 1.0);
				if ((Way - Step * Share).Size() < Reach)
				{
					return true;
				}
			}
		}
		return false;
	}

	void AddRoad(const FIslandData& Data, const FIslandRoadPiece& Piece, FIslandMeshSet& Out)
	{
		const FIslandRoad& Road = Data.Roads[Piece.Road];
		const FRoadLine Line(Road);
		FIslandBuilder Marks(Data, Out[EIslandLayer::Marks]);
		FIslandBuilder Plain(Data, Out[EIslandLayer::Plain]);
		const double Half = Road.Width / 2;
		const float Length = Road.Along.Last();
		const int32 First = Piece.First;
		const int32 Last = Piece.Last;

		if (Road.Kind == EIslandRoad::Rail)
		{
			AddTracks(Data, Line, Piece, Out);
			return;
		}

		// Lines. Main roads out of town also have one along each edge
		const float LineStart = Road.TrimStart;
		const float LineEnd = Length - Road.TrimEnd;
		const FColor White = Paint(LineColor);
		if (Road.Kind == EIslandRoad::Motorway)
		{
			for (const double Side : { -Half + 0.5, -0.9, 0.9, Half - 0.5 })
			{
				for (int32 Index = First; Index < Last; ++Index)
				{
					if (FMath::Abs(Side) < 1.0 || !IsOnRoad(Data, (Line.Point(Index) + Line.Point(Index + 1)) * 0.5 + Line.Left(Index) * Side, EIslandRoad::Link, 0.4))
					{
						Line.Paint(Marks, Index, Index + 1, LineStart, LineEnd, Side - 0.1, Side + 0.1, White);
						continue;
					}
					// Wide dashes instead of the edge line beside the lane of a slip road
					for (float From = FMath::FloorToInt32(Road.Along[Index] / 6.f) * 6.f; From < Road.Along[Index + 1]; From += 6.f)
					{
						Line.Paint(Marks, Index, Index + 1, FMath::Max(From, LineStart), FMath::Min(From + 3.f, LineEnd), Side - 0.15, Side + 0.15, White);
					}
				}
			}
		}
		else if (!Road.bUrban && (Road.Kind <= EIslandRoad::Secondary || Road.Kind == EIslandRoad::Link))
		{
			for (const double Side : { -Half + 0.3, Half - 0.3 })
			{
				if (Road.Kind != EIslandRoad::Link)
				{
					Line.Paint(Marks, First, Last, LineStart, LineEnd, Side - 0.06, Side + 0.06, White);
					continue;
				}
				// The edge lines of a slip road begin where it has left the lanes of the motorway
				for (int32 Index = First; Index < Last; ++Index)
				{
					const FVector Middle = (Line.Point(Index) + Line.Point(Index + 1)) * 0.5, Left = Line.Left(Index);
					const bool bInner = !IsOnRoad(Data, Middle - Left * Side, EIslandRoad::Motorway, 0.0);
					if (!IsOnRoad(Data, Middle + Left * Side, EIslandRoad::Motorway, bInner ? 0.4 : -0.5))
					{
						Line.Paint(Marks, Index, Index + 1, LineStart, LineEnd - 1.f, Side - 0.08, Side + 0.08, White);
					}
				}
			}
		}
		// Yellow zebra crossings in town, just before the junction. The middle line begins behind them
		const bool bZebras = Road.bUrban && Road.Kind >= EIslandRoad::Primary && Road.Kind <= EIslandRoad::Tertiary && Length > Road.TrimStart + Road.TrimEnd + 14.f;
		const bool bZebraAtStart = bZebras && Road.TrimStart > 0.f;
		const bool bZebraAtEnd = bZebras && Road.TrimEnd > 0.f && (Road.TrimStart <= 0.f || Length > Road.TrimStart + Road.TrimEnd + 32.f);
		const float DashStart = LineStart + (bZebraAtStart ? 3.6f : 0.f);
		const float DashEnd = LineEnd - (bZebraAtEnd ? 3.6f : 0.f);
		const int32 FirstBeat = FMath::Max(0, FMath::FloorToInt32((Road.Along[First] - DashStart) / 9.f));
		for (int32 Beat = FirstBeat; DashStart + Beat * 9.f < FMath::Min(DashEnd, Road.Along[Last]); ++Beat)
		{
			const float From = DashStart + Beat * 9.f;
			const float To = FMath::Min(From + 3.f, DashEnd);
			if (Road.Kind == EIslandRoad::Motorway)
			{
				for (const double Side : { -Half / 2 - 0.2, Half / 2 + 0.2 })
				{
					Line.Paint(Marks, First, Last, From, To, Side - 0.08, Side + 0.08, White);
				}
			}
			else if (Road.Kind <= EIslandRoad::Tertiary)
			{
				Line.Paint(Marks, First, Last, From, To, -0.07, 0.07, White);
			}
		}

		// Who has to wait: a row of teeth at a more important road, a stop line at the tracks. Only across the lane that arrives there
		const auto Has = [&Road](EIslandEnd What) { return (Road.Ends & static_cast<uint8>(What)) != 0; };
		const auto Teeth = [&](float Tips, bool bStart)
		{
			for (int32 Index = First; Index < Last; ++Index)
			{
				if (Tips < Road.Along[Index] || Tips >= Road.Along[Index + 1])
				{
					continue;
				}
				const double T = (Tips - Road.Along[Index]) / FMath::Max(Road.Along[Index + 1] - Road.Along[Index], 0.01f);
				const FVector Place = FMath::Lerp(Line.Point(Index), Line.Point(Index + 1), T) + FVector(0, 0, PaintLift);
				const FVector Along = (Line.Point(Index + 1) - Line.Point(Index)).GetSafeNormal() * (bStart ? 1.0 : -1.0);
				const FVector Side = FVector(-Along.Y, Along.X, 0.0).GetSafeNormal();
				// Those who arrive keep right: seen from the junction that is the left side
				const int32 NumTeeth = FMath::Max(3, FMath::FloorToInt32((Half - 0.5) / 0.75));
				for (int32 Tooth = 0; Tooth < NumTeeth; ++Tooth)
				{
					const FVector Foot = Place + Side * (0.35 + (Half - 0.6) / NumTeeth * (Tooth + 0.5));
					Marks.Corner(Foot - Side * 0.25, Foot + Along * 0.6, Foot + Side * 0.25, White);
				}
			}
		};
		if (Has(EIslandEnd::GiveWayAtStart))
		{
			Teeth(FMath::Max(Road.TrimStart - 1.6f, 0.1f), true);
		}
		if (Has(EIslandEnd::GiveWayAtEnd))
		{
			Teeth(Length - FMath::Max(Road.TrimEnd - 1.6f, 0.1f), false);
		}
		if (Has(EIslandEnd::TracksAtStart))
		{
			Line.Paint(Marks, First, Last, Road.TrimStart - 0.5, Road.TrimStart, 0.1, Half - 0.15, White);
		}
		if (Has(EIslandEnd::TracksAtEnd))
		{
			Line.Paint(Marks, First, Last, Length - Road.TrimEnd, Length - Road.TrimEnd + 0.5, -Half + 0.15, -0.1, White);
		}

		for (int32 Index = First; Index < Last; ++Index)
		{
			if (Road.Kind == EIslandRoad::Motorway && Road.Along[Index] >= LineStart && Road.Along[Index + 1] <= LineEnd)
			{
				// Crash barrier in the middle
				Line.Wall(Plain, Index, Index + 1, -0.12, 0.0, 0.8, Paint(0xA9ADAF), true);
				Line.Wall(Plain, Index, Index + 1, 0.12, 0.0, 0.8, Paint(0xA9ADAF), false);
				Line.Strip(Plain, Index, Index + 1, -0.12, 0.12, 0.8, Paint(0xB9BDBF));
			}
			if (Road.Deck[Index] && Road.Deck[Index + 1])
			{
				// What carries the deck. The deck itself is part of the surfaces
				if (Road.Kind == EIslandRoad::Motorway)
				{
					AddGirder(Plain, Line, Index, 0.0, Half * 0.62, Half * 0.5, 1.9);
				}
				else
				{
					AddGirder(Plain, Line, Index, Half * 0.55, 0.45, 0.35, 1.4);
					AddGirder(Plain, Line, Index, -Half * 0.55, 0.45, 0.35, 1.4);
				}
			}
		}

		if (bZebraAtStart || bZebraAtEnd)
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
						const FVector Bar = Place + Side * Offset + FVector(0, 0, PaintLift);
						Marks.Quad(Bar - Along - Side * 0.26, Bar + Along - Side * 0.26, Bar + Along + Side * 0.26, Bar - Along + Side * 0.26, Paint(ZebraColor));
					}
				}
			};
			if (bZebraAtStart)
			{
				Zebra(Road.TrimStart + 1.6f);
			}
			if (bZebraAtEnd)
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

			// The light has to follow the slope: every corner looks where the triangles around it look on average
			TArray<FVector> Normals;
			Normals.Init(FVector(0, 0, 1.0e-6), Corners.Num());
			for (int32 Index = 0; Index + 2 < Triangles.Num(); Index += 3)
			{
				const FVector A(Corners[Triangles[Index]]), B(Corners[Triangles[Index + 1]]), C(Corners[Triangles[Index + 2]]);
				const FVector Up = FVector::CrossProduct(B - A, C - A);
				for (int32 Corner = 0; Corner < 3; ++Corner)
				{
					Normals[Triangles[Index + Corner]] += Up;
				}
			}

			FIslandBuilder Top(Data, Out[bGreen ? EIslandLayer::Ground : bRaised ? EIslandLayer::Pavement : EIslandLayer::Asphalt]);
			const int32 Base = Top.Mesh.Vertices.Num();
			for (int32 Index = 0; Index < Corners.Num(); ++Index)
			{
				Top.Vertex(FVector(Corners[Index]), Normals[Index].GetSafeNormal(), GroundUV(FVector(Corners[Index]), Middle), Color);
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
					Plain.Vertex(FVector(Corner) - FVector(0, 0, DeckThickness + (bRaised ? 0.1 : 0.0)), FVector(0, 0, -1), FVector2D(0, 0), Paint(ConcreteColor, 0.7f));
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
						// A granite kerb stone: its face and a light edge on top
						const FVector Low(0, 0, -0.3), High(0, 0, 0.012);
						const FVector From(A), To(B);
						const FVector Inside = FVector(From.Y - To.Y, To.X - From.X, 0.0).GetSafeNormal() * 0.16;
						Plain.Quad(From + Low, To + Low, To + High, From + High, Paint(KerbColor, 0.9f));
						Plain.Quad(From + High, To + High, To + High + Inside, From + High + Inside, Paint(KerbColor));
					}
				}
			}
		}

		FIslandBuilder Soft(Data, Out[EIslandLayer::Ground]);
		for (int32 Index = 0; Index + 3 < Surface.SoftEdges.Num(); Index += 4)
		{
			const FVector3f& Outer = Surface.SoftEdges[Index + 3];
			if ((Outer - Surface.SoftEdges[Index]).Size2D() < 0.1f)
			{
				// Straight down: a wall holds the road
				const FVector A(Surface.SoftEdges[Index]), B(Surface.SoftEdges[Index + 1]), LowB(Surface.SoftEdges[Index + 2]), LowA(Outer);
				Plain.Quad(LowA, LowB, B, A, Paint(ConcreteColor, 0.92f));
				const FVector Inside = FVector(A.Y - B.Y, B.X - A.X, 0.0).GetSafeNormal() * 0.25;
				Plain.Quad(LowB + Inside, LowA + Inside, A + Inside, B + Inside, Paint(ConcreteColor, 0.6f));
				continue;
			}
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
			// A low wall of concrete with a steel rail on top
			const FVector A(Surface.Railings[Index]), B(Surface.Railings[Index + 1]), OuterB(Surface.Railings[Index + 2]), OuterA(Surface.Railings[Index + 3]);
			const FVector Up(0, 0, 0.5), Down(0, 0, -DeckThickness - 0.12);
			const FColor Color = Paint(ConcreteColor, 1.05f), Steel = Paint(0x7F878B);
			Plain.Quad(B, A, A + Up, B + Up, Color);
			Plain.Quad(OuterA + Down, OuterB + Down, OuterB + Up, OuterA + Up, Color);
			Plain.Quad(OuterA + Up, OuterB + Up, B + Up, A + Up, Color);
			Plain.Quad(B + Down, A + Down, OuterA + Down, OuterB + Down, Paint(ConcreteColor, 0.7f));

			const FVector InA = FMath::Lerp(A, OuterA, 0.3), InB = FMath::Lerp(B, OuterB, 0.3), OutA = FMath::Lerp(A, OuterA, 0.7), OutB = FMath::Lerp(B, OuterB, 0.7);
			const FVector Low(0, 0, 0.93), High(0, 0, 1.03);
			Plain.Quad(InB + Low, InA + Low, InA + High, InB + High, Steel);
			Plain.Quad(OutA + Low, OutB + Low, OutB + High, OutA + High, Steel);
			Plain.Quad(OutA + High, OutB + High, InB + High, InA + High, Steel);
			Plain.Quad(InA + Low, InB + Low, OutB + Low, OutA + Low, Steel);
			const double Size = FVector::Dist2D(A, B);
			const FVector Along = (B - A) / FMath::Max(Size, 0.01);
			const FTurnedBox Post{ FVector::ZeroVector, FVector(Along.X, Along.Y, 0.0), FVector(-Along.Y, Along.X, 0.0) };
			const int32 Posts = FMath::RoundToInt32(Size / 2.0);
			for (int32 Number = 0; Number < Posts; ++Number)
			{
				const FVector Foot = FMath::Lerp((A + OuterA) / 2, (B + OuterB) / 2, (Number + 0.5) / Posts);
				AddBox(Plain, FTurnedBox{ Foot, Post.Side, Post.Back }, 0.03, 0.03, 0.48, 0.94, Steel, false);
			}
		}
	}

	// ---- Buildings ----

	/** The Kapellbrücke: people walk through it, below a roof of tiles, on wooden piles in the river. */
	void AddCoveredBridge(const FIslandData& Data, const FIslandBuilding& House, bool bDetails, FIslandMeshSet& Out)
	{
		FIslandBuilder Wood(Data, Out[EIslandLayer::Plain]);
		FIslandBuilder Roof(Data, Out[EIslandLayer::Roof]);
		const FVector Along(FMath::Cos(House.Yaw), FMath::Sin(House.Yaw), 0.0);
		const FTurnedBox F{ FVector(House.X, House.Y, House.Z), Along, FVector(-Along.Y, Along.X, 0.0) };
		const double HalfW = House.Width / 2, HalfD = House.Depth / 2, Eaves = House.Height, Top = House.Height + House.RoofHeight;
		const FColor Beam = Paint(House.WallColor), Board = Paint(House.WallColor, 1.25f), Dark = Paint(House.WallColor, 0.55f), Tiles = Paint(House.RoofColor);

		AddBox(Wood, F, HalfW, HalfD, -0.35, 0.0, Board, !bDetails);
		const uint32 Seed = static_cast<uint32>(FMath::RoundToInt32(House.X * 10.f + House.Y));
		const int32 Planks = bDetails ? FMath::Max(1, FMath::RoundToInt32(House.Width / 0.3)) : 0;
		const auto PlankEdge = [&](int32 Plank) { return -HalfW + House.Width * Plank / Planks; };
		for (int32 Plank = 0; Plank < Planks; ++Plank)
		{
			const double U0 = PlankEdge(Plank), U1 = PlankEdge(Plank + 1) - 0.02;
			Wood.Quad(F.At(U0, -HalfD, 0.0), F.At(U1, -HalfD, 0.0), F.At(U1, HalfD, 0.0), F.At(U0, HalfD, 0.0), Paint(House.WallColor, 0.95f + 0.3f * Chance(Seed + Plank, 1)));
			Wood.Quad(F.At(U1, -HalfD, 0.0), F.At(U1 + 0.02, -HalfD, 0.0), F.At(U1 + 0.02, HalfD, 0.0), F.At(U1, HalfD, 0.0), Paint(House.WallColor, 0.4f));
		}
		Wood.Quad(F.At(-HalfW, HalfD, -0.35), F.At(HalfW, HalfD, -0.35), F.At(HalfW, -HalfD, -0.35), F.At(-HalfW, -HalfD, -0.35), Dark);

		const double Wide = HalfD + 0.8, Low = Eaves - 0.8 * House.RoofHeight / HalfD;
		const double Steep = FVector2D(Wide, Top - Low).Size() / 4.0;
		for (const double Side : { -1.0, 1.0 })
		{
			// Seen from outside, From is on the left
			const double From = Side * HalfW, To = -From;
			Roof.Quad(F.At(From, Side * Wide, Low), F.At(To, Side * Wide, Low), F.At(To, 0.0, Top), F.At(From, 0.0, Top), Tiles, FVector2D(0.0, Steep), FVector2D(House.Width / 4.0, 0.0));
			Wood.Quad(F.At(From, 0.0, Top - 0.05), F.At(To, 0.0, Top - 0.05), F.At(To, Side * Wide, Low - 0.05), F.At(From, Side * Wide, Low - 0.05), Dark);

			// The low wall, with flowers outside
			FTurnedBox Wall = F;
			Wall.Middle = F.At(0.0, Side * (HalfD - 0.08), 0.0);
			AddBox(Wood, Wall, HalfW, 0.08, 0.0, 1.05, Beam);
			FTurnedBox Flowers = F;
			Flowers.Middle = F.At(0.0, Side * (HalfD + 0.12), 0.0);
			AddBox(Wood, Flowers, HalfW - 0.3, 0.12, 0.72, bDetails ? 0.88 : 0.98, bDetails ? Paint(0x4C6B33) : Paint(0xB23A34));
			if (!bDetails)
			{
				continue;
			}
			for (int32 Plank = 0; Plank < Planks; ++Plank)
			{
				// Upright boards inside and outside, a rail on top, and geraniums
				const uint32 Own = Seed + Plank + (Side > 0.0 ? 1000 : 2000);
				const double U0 = PlankEdge(Plank), U1 = PlankEdge(Plank + 1) - 0.015;
				const FColor Tint = Paint(House.WallColor, 0.8f + 0.35f * Chance(Own, 1));
				for (const double Face : { -0.09, 0.09 })
				{
					const double Left = (Face > 0.0) == (Side > 0.0) ? U1 : U0, Right = U0 + U1 - Left, V = Side * (HalfD - 0.08 + Face);
					Wood.Quad(F.At(Left, V, 0.0), F.At(Right, V, 0.0), F.At(Right, V, 1.0), F.At(Left, V, 1.0), Tint);
				}
				const FColor Petals[] = { Paint(0xC23530), Paint(0xD8574F), Paint(0xB02A3A), Paint(0xE9D7D0), Paint(0x4F7034) };
				FTurnedBox Bloom = F;
				Bloom.Middle = F.At((U0 + U1) * 0.5 + 0.1 * Chance(Own, 2), Side * (HalfD + 0.10 + 0.08 * Chance(Own, 3)), 0.0);
				AddBox(Wood, Bloom, 0.07 + 0.05 * Chance(Own, 4), 0.07, 0.86, 0.94 + 0.12 * Chance(Own, 5), Petals[FMath::Min(4, static_cast<int32>(Chance(Own, 6) * 5.f))]);
			}
			AddBox(Wood, Wall, HalfW, 0.14, 1.05, 1.12, Board);
			const int32 Posts = FMath::Max(2, FMath::RoundToInt32(House.Width / 3.6));
			for (int32 Post = 0; Post <= Posts; ++Post)
			{
				const double U = -HalfW + 0.12 + (House.Width - 0.24) * Post / Posts;
				FTurnedBox Pillar = F;
				Pillar.Middle = F.At(U, Side * (HalfD - 0.1), 0.0);
				AddBox(Wood, Pillar, 0.1, 0.1, 0.0, Eaves - 0.04, Beam, false);
				if (Post % 2 == 1)
				{
					FTurnedBox Pile = F;
					Pile.Middle = F.At(U, Side * (HalfD - 0.35), 0.0);
					AddBox(Wood, Pile, 0.2, 0.2, -House.Sink, -0.35, Dark, false);
				}
				if (Side < 0.0)
				{
					continue;
				}
				// A beam from side to side, and above it one of the painted triangles that the bridge is known for
				FTurnedBox Cross = F;
				Cross.Middle = F.At(U, 0.0, 0.0);
				AddBox(Wood, Cross, 0.09, HalfD - 0.05, Eaves - 0.24, Eaves - 0.04, Beam);
				Wood.Quad(F.At(U - 0.09, HalfD - 0.05, Eaves - 0.24), F.At(U + 0.09, HalfD - 0.05, Eaves - 0.24), F.At(U + 0.09, 0.05 - HalfD, Eaves - 0.24), F.At(U - 0.09, 0.05 - HalfD, Eaves - 0.24), Dark);
				if (Post == 0 || Post == Posts)
				{
					continue;
				}
				const uint32 Sky[] = { 0x7F93A0, 0xA89B78, 0x6E8584 }, Field[] = { 0x7A7A48, 0x8A5A3C, 0x596B48 }, Robe[] = { 0x9C3B30, 0x35507A, 0xC09A3E, 0xD9CDB4 };
				const uint32 Own = Seed + Post * 77;
				for (const double Look : { -1.0, 1.0 })
				{
					// Seen from the walker's side: from the left corner to the right one, then the ridge
					const auto At = [&](double Aside, double Up, double Before) { return F.At(U + Look * (0.03 + Before), Look * Aside * (HalfD - 0.25), Eaves - 0.04 + Up * (Top - Eaves - 0.22)); };
					Wood.Corner(At(-1.0, 0.0, 0.0), At(1.0, 0.0, 0.0), At(0.0, 1.0, 0.0), Dark);
					Wood.Corner(At(-0.86, 0.06, 0.01), At(0.86, 0.06, 0.01), At(0.0, 0.92, 0.01), Paint(Sky[Mix(Own) % 3]));
					Wood.Quad(At(-0.86, 0.06, 0.02), At(0.86, 0.06, 0.02), At(0.62, 0.30, 0.02), At(-0.62, 0.30, 0.02), Paint(Field[Mix(Own + 1) % 3]));
					for (int32 Figure = 0; Figure < 5; ++Figure)
					{
						const double Aside = -0.48 + 0.24 * Figure + 0.08 * Chance(Own + Figure, 7), Tall = 0.36 + 0.10 * Chance(Own + Figure, 8);
						Wood.Quad(At(Aside - 0.05, 0.12, 0.03), At(Aside + 0.05, 0.12, 0.03), At(Aside + 0.03, Tall, 0.03), At(Aside - 0.03, Tall, 0.03), Paint(Robe[Mix(Own + Figure) % 4]));
						Wood.Quad(At(Aside - 0.022, Tall, 0.03), At(Aside + 0.022, Tall, 0.03), At(Aside + 0.022, Tall + 0.09, 0.03), At(Aside - 0.022, Tall + 0.09, 0.03), Paint(0xC9A184));
					}
				}
			}
		}
	}

	/** The Wasserturm: eight walls of big stones with small windows, and a pointed roof of tiles. */
	/** A sign with a name on two posts. Its field in the picture of 4 x 16 is the wall colour. */
	void AddBoard(const FIslandData& Data, const FIslandBuilding& House, FIslandMeshSet& Out)
	{
		FIslandBuilder Steel(Data, Out[EIslandLayer::Plain]);
		FIslandBuilder Face(Data, Out[EIslandLayer::Boards]);
		const FTurnedBox F{ FVector(House.X, House.Y, House.Z), FVector(FMath::Cos(House.Yaw), FMath::Sin(House.Yaw), 0.0), FVector(-FMath::Sin(House.Yaw), FMath::Cos(House.Yaw), 0.0) };
		const double Half = House.Width / 2, High = House.Width / 4, Low = House.Height, Post = House.Width * 0.014;
		const FColor Grey = Paint(0x8C9092);
		for (const double Side : { -0.62, 0.62 })
		{
			const FTurnedBox Leg{ F.At(Side * Half, 0.05 + Post, 0.0), F.Side, F.Back };
			AddBox(Steel, Leg, Post, Post, -House.Sink, Low + High, Grey);
		}
		AddBox(Steel, F, Half, 0.03, Low, Low + High, Grey);
		constexpr double Columns = 4.0, Rows = 16.0;
		const double U = (House.WallColor % 4) / Columns, V = (House.WallColor / 4) / Rows;
		const FVector Forward = F.Back * -1.0;
		const int32 First = Face.Vertex(F.At(-Half, -0.04, Low), Forward, FVector2D(U, V + 1.0 / Rows), Paint(0xFFFFFF));
		Face.Vertex(F.At(Half, -0.04, Low), Forward, FVector2D(U + 1.0 / Columns, V + 1.0 / Rows), Paint(0xFFFFFF));
		Face.Vertex(F.At(Half, -0.04, Low + High), Forward, FVector2D(U + 1.0 / Columns, V), Paint(0xFFFFFF));
		Face.Vertex(F.At(-Half, -0.04, Low + High), Forward, FVector2D(U, V), Paint(0xFFFFFF));
		Face.Triangle(First, First + 1, First + 2);
		Face.Triangle(First, First + 2, First + 3);
	}

	void AddWaterTower(const FIslandData& Data, const FIslandBuilding& House, uint32 Seed, bool bDetails, FIslandMeshSet& Out)
	{
		FIslandBuilder Stone(Data, Out[EIslandLayer::Plain]);
		FIslandBuilder Roof(Data, Out[EIslandLayer::Roof]);
		const FTurnedBox F{ FVector(House.X, House.Y, House.Z), FVector(FMath::Cos(House.Yaw), FMath::Sin(House.Yaw), 0.0), FVector(-FMath::Sin(House.Yaw), FMath::Cos(House.Yaw), 0.0) };
		const double Radius = House.Width / 2 / FMath::Cos(UE_DOUBLE_PI / 8.0);
		const auto Edge = [&](int32 Index, double Reach, double Z) { const double Angle = (Index + 0.5) * UE_DOUBLE_PI / 4.0; return F.At(FMath::Cos(Angle) * Reach, FMath::Sin(Angle) * Reach, Z); };
		const FColor Under = Paint(House.RoofColor, 0.4f);
		constexpr double Course = 0.75;
		const int32 Courses = bDetails ? FMath::CeilToInt32((House.Height + House.Sink) / Course) : 1;
		for (int32 Index = 0; Index < 8; ++Index)
		{
			for (int32 Row = 0; Row < Courses; ++Row)
			{
				const double Z0 = -House.Sink + Row * Course, Z1 = bDetails ? FMath::Min(Z0 + Course, static_cast<double>(House.Height)) : House.Height;
				const FVector A0 = Edge(Index, Radius, Z0), B0 = Edge(Index + 1, Radius, Z0), Up(0, 0, Z1 - Z0);
				// Every other row begins with half a stone
				const double Ends[2][5] = { { 0.0, 0.33, 0.67, 1.0, 1.0 }, { 0.0, 0.17, 0.50, 0.83, 1.0 } };
				const int32 Stones = !bDetails ? 1 : Row % 2 ? 4 : 3;
				for (int32 Block = 0; Block < Stones; ++Block)
				{
					const double T0 = bDetails ? Ends[Row % 2][Block] : 0.0, T1 = bDetails ? Ends[Row % 2][Block + 1] : 1.0;
					const FVector A = A0 + (B0 - A0) * T0, B = A0 + (B0 - A0) * T1;
					const uint32 Own = Seed + Index * 5003 + Row * 71 + Block;
					// Damp and dark right above the water
					const float Damp = Z0 < 3.4 ? 0.78f : 1.f;
					Stone.Quad(A, B, B + Up, A + Up, Paint(House.WallColor, (0.90f + 0.14f * Chance(Own, 1)) * Damp));
				}
			}
			if (bDetails)
			{
				const FVector Out0 = (Edge(Index, 1.0, 0.0) + Edge(Index + 1, 1.0, 0.0) - F.Middle * 2.0).GetSafeNormal();
				const FVector Along = (Edge(Index + 1, 1.0, 0.0) - Edge(Index, 1.0, 0.0)).GetSafeNormal();
				for (int32 Floor = 0; Floor < 3; ++Floor)
				{
					if ((Index + Floor) % 2 && Floor < 2)
					{
						continue;
					}
					const double Wide = Floor == 2 ? 0.42 : 0.24, High = Floor == 2 ? 1.0 : 0.85;
					const FVector Middle = F.Middle + Out0 * (House.Width / 2 + 0.03) + FVector(0, 0, House.Height * (0.36 + 0.24 * Floor));
					const auto Window = [&](double W, double H, double Before, FColor Color)
					{
						const FVector M = Middle + Out0 * Before, S = Along * W, T(0, 0, H);
						Stone.Quad(M - S - T, M + S - T, M + S + T, M - S + T, Color);
					};
					Window(Wide + 0.2, High + 0.2, 0.0, Paint(House.WallColor, 1.12f));
					Window(Wide, High, 0.02, Paint(0x1E2224));
				}
			}
			// The roof sticks out and gets steeper towards the tip
			const double Reach[] = { Radius + 0.7, Radius * 0.72, Radius * 0.40, Radius * 0.16, 0.03 }, Rise[] = { -0.35, 0.16, 0.44, 0.74, 1.0 };
			for (int32 Ring = 0; Ring < 4; ++Ring)
			{
				const double Z0 = House.Height + House.RoofHeight * FMath::Max(Rise[Ring], 0.0) + (Ring == 0 ? Rise[0] : 0.0), Z1 = House.Height + House.RoofHeight * Rise[Ring + 1];
				const double Wide = (Reach[Ring] + Reach[Ring + 1]) * 0.383 / 4.0, Long = FVector2D(Reach[Ring] - Reach[Ring + 1], Z1 - Z0).Size() / 4.0;
				Roof.Quad(Edge(Index, Reach[Ring], Z0), Edge(Index + 1, Reach[Ring], Z0), Edge(Index + 1, Reach[Ring + 1], Z1), Edge(Index, Reach[Ring + 1], Z1), Paint(House.RoofColor), FVector2D(0.0, Long), FVector2D(Wide, 0.0));
			}
			Stone.Quad(Edge(Index, Radius - 0.1, House.Height - 0.02), Edge(Index + 1, Radius - 0.1, House.Height - 0.02), Edge(Index + 1, Reach[0], House.Height - 0.37), Edge(Index, Reach[0], House.Height - 0.37), Under);
		}
	}

	void AddBuilding(const FIslandData& Data, const FIslandBuilding& House, uint32 Seed, bool bDetails, FIslandMeshSet& Out)
	{
		if (House.Style == 8)
		{
			AddCoveredBridge(Data, House, bDetails, Out);
			return;
		}
		if (House.Style == 10)
		{
			if (bDetails)
			{
				AddBoard(Data, House, Out);
			}
			return;
		}
		if (House.Style == 9)
		{
			AddWaterTower(Data, House, Seed, bDetails, Out);
			return;
		}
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
		// Every house has other windows lit at night
		FColor FrontColor = WallColor;
		FrontColor.A = static_cast<uint8>(Mix(Seed + 17) % 256);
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
			Face(Walls, Split, House.Height, 0.0, (Floors - (bShops ? 1 : 0)) * 0.25, FrontColor);
			if (bShops)
			{
				Face(GroundFloor, 0.0, Split, 0.0, 1.0, FrontColor);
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

	void AddPole(FIslandBuilder& Builder, const FTurnedBox& F, double U, double V, double Low, double High, double Radius, double TopRadius, FColor Color, bool bTop = true);

	/** A place in the picture of leaves (Tools/Blender/foliage.py): column and row of a grid of 4 x 4, and how many rows high. */
	struct FLeafField
	{
		double Column, Row, Rows;

		FVector2D At(double U, double V) const { return FVector2D((Column + FMath::Clamp(U, 0.004, 0.996)) / 4.0, (Row + FMath::Clamp(V, 0.004, 0.996) * Rows) / 4.0); }
	};

	/**
	 * One see-through piece of leaves with four corners. Right and Up reach from the middle to its edges.
	 * The light treats it as a part of the round crown around Heart, so that a tree does not look like a pile of cards.
	 */
	void AddLeaves(FIslandBuilder& Builder, const FVector& Middle, const FVector& Right, const FVector& Up, const FVector& Heart, const FLeafField& Field, FColor Low, FColor High)
	{
		const FVector Corners[] = { Middle - Right - Up, Middle + Right - Up, Middle + Right + Up, Middle - Right + Up };
		const FVector2D Places[] = { FVector2D(0, 1), FVector2D(1, 1), FVector2D(1, 0), FVector2D(0, 0) };
		const int32 First = Builder.Mesh.Vertices.Num();
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const FVector Out = (Corners[Index] - Heart).GetSafeNormal() + FVector(0, 0, 0.45);
			Builder.Vertex(Corners[Index], Out.GetSafeNormal(), Field.At(Places[Index].X, Places[Index].Y), Corners[Index].Z < Heart.Z ? Low : High);
		}
		Builder.Triangle(First, First + 1, First + 2);
		Builder.Triangle(First, First + 2, First + 3);
	}

	/**
	 * The whole tree as a picture on a few upright pieces, for the distance and deep in the forest.
	 * With bHides it disappears around the player (alpha 0, see IslandMaterials), where AddBranches builds a real crown.
	 */
	void AddTreePicture(FIslandBuilder& Leaves, const FVector& Foot, double Height, double Width, bool bLeafy, uint32 Seed, int32 NumPieces, float Tone, bool bHides)
	{
		FColor Low = Paint(0xD8D8D0, Tone), High = Paint(0xF4F4E8, Tone);
		Low.A = High.A = bHides ? 0 : 255;
		const FLeafField Field{ (bLeafy ? 0.0 : 2.0) + Mix(Seed) % 2, 2.0, 2.0 };
		const FVector Middle = Foot + FVector(0, 0, Height * 0.5 - 0.15);
		const FVector Heart = Foot + FVector(0, 0, Height * (bLeafy ? 0.5 : 0.3));
		for (int32 Piece = 0; Piece < NumPieces; ++Piece)
		{
			const double Angle = Chance(Seed, 1) * 6.28 + Piece * UE_DOUBLE_PI / NumPieces;
			AddLeaves(Leaves, Middle, FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * Width, FVector(0, 0, Height * 0.5), Heart, Field, Low, High);
		}
	}

	/** What every tree of the same number has in common, wherever it is drawn. */
	struct FTreeShape
	{
		FVector Foot;
		double Height, Turn, Slim;
		float Tone;
		bool bLeafy;

		FTreeShape(const FIslandData& Data, const FIslandTree& Tree, uint32 Seed)
			: Foot(Tree.X, Tree.Y, Data.GroundHeight(Tree.X, Tree.Y))
			, Height(Tree.Height)
			, Turn(Chance(Seed, 1) * 6.28)
			, Slim(0.85 + 0.3 * Chance(Seed, 3))
			, Tone(0.88f + 0.16f * Chance(Seed, 2))
			, bLeafy(Tree.IsLeafy())
		{
		}
	};

	/** The tree as pictures, and up close with a real trunk. The branches around the player come from IslandMesher::AddBranches. */
	void AddTree(const FIslandData& Data, const FIslandTree& Tree, uint32 Seed, bool bDetails, FIslandMeshSet& Out)
	{
		const FTreeShape Shape(Data, Tree, Seed);
		const double H = Shape.Height;
		FIslandBuilder Leaves(Data, Out[EIslandLayer::Leaves]);
		AddTreePicture(Leaves, Shape.Foot, H, H * (Shape.bLeafy ? 0.34 : 0.25) * Shape.Slim, Shape.bLeafy, Seed, bDetails ? 3 : 2, Shape.Tone, bDetails && Tree.IsClose());
		if (bDetails && Tree.IsClose())
		{
			FIslandBuilder Trunks(Data, Out[EIslandLayer::Plain]);
			const FTurnedBox F{ Shape.Foot, FVector(FMath::Cos(Shape.Turn), FMath::Sin(Shape.Turn), 0.0), FVector(-FMath::Sin(Shape.Turn), FMath::Cos(Shape.Turn), 0.0) };
			const double Thick = 0.10 + H * 0.014;
			AddPole(Trunks, F, 0.0, 0.0, -0.4, H * (Shape.bLeafy ? 0.62 : 0.94), Thick, Thick * (Shape.bLeafy ? 0.45 : 0.12), Paint(Shape.bLeafy ? 0x6B5A48 : 0x43372D, Shape.Tone), false);
		}
	}

	/** A thin bough of wood with three sides, in the colour of the trunk in the picture of a tree. */
	void AddBough(FIslandBuilder& Leaves, const FVector& From, const FVector& To, double Thick, FColor Color)
	{
		const FVector Way = (To - From).GetSafeNormal();
		const FVector Side = FVector::CrossProduct(Way, FVector(0.31, 0.17, 0.93)).GetSafeNormal(), Over = FVector::CrossProduct(Side, Way);
		const FVector2D Bark(0.121, 0.955);
		const int32 First = Leaves.Mesh.Vertices.Num();
		for (int32 Edge = 0; Edge < 3; ++Edge)
		{
			const double Angle = Edge * UE_DOUBLE_TWO_PI / 3.0;
			const FVector Out = Side * FMath::Cos(Angle) + Over * FMath::Sin(Angle);
			Leaves.Vertex(From + Out * Thick, Out, Bark, Color);
			Leaves.Vertex(To + Out * Thick * 0.3, Out, Bark, Color);
		}
		for (int32 Edge = 0; Edge < 3; ++Edge)
		{
			const int32 A = First + Edge * 2, B = First + (Edge + 1) % 3 * 2;
			Leaves.Triangle(A, B, B + 1);
			Leaves.Triangle(A, B + 1, A + 1);
		}
	}

	/** Boughs of a fir or bunches of leaves on boughs. Up close this is the whole crown, further away it fades. */
	void AddCrown(const FIslandData& Data, const FIslandTree& Tree, uint32 Seed, FIslandMesh& Out)
	{
		const FTreeShape Shape(Data, Tree, Seed);
		const FVector& Foot = Shape.Foot;
		const double H = Shape.Height, Turn = Shape.Turn, Slim = Shape.Slim;
		const float Tone = Shape.Tone;
		FIslandBuilder Leaves(Data, Out);

		if (!Shape.bLeafy)
		{
			// Rings of boughs. Each has a flat side that bends down and up again at the tip, and a curtain of twigs hanging from it
			constexpr int32 Layers = 17;
			const FLeafField Bough{ 0.0, 1.0, 1.0 }, Curtain{ 1.0, 1.0, 1.0 };
			const FColor Dark = Paint(0xB4B4AC, Tone), Low = Paint(0xDADAD2, Tone), High = Paint(0xFFFFF2, Tone);
			for (int32 Layer = 0; Layer < Layers; ++Layer)
			{
				const double T = (Layer + 0.4 * Chance(Seed, 20 + Layer)) / Layers;
				const double Reach = H * 0.24 * Slim * FMath::Pow(1.0 - T, 0.8) + 0.25;
				const FVector Knot = Foot + FVector(0, 0, H * (0.12 + 0.83 * T));
				const FVector Heart = Knot - FVector(0, 0, Reach);
				const int32 Branches = Layer < 10 ? 7 : 6;
				for (int32 Branch = 0; Branch < Branches; ++Branch)
				{
					const auto Any = [&](uint32 What) { return Chance(Seed, 200 + (Layer * 8 + Branch) * 4 + What) * 2.0 - 1.0; };
					const double Angle = Turn + Layer * 2.4 + (Branch + 0.35 * Any(0)) * UE_DOUBLE_TWO_PI / Branches;
					const double Long = Reach * (1.0 + 0.17 * Any(1)), Hang = 0.42 - 0.62 * T + 0.08 * Any(3);
					const FVector Away(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
					const FVector Across = FVector(-Away.Y, Away.X, 0.3 * Any(2)).GetSafeNormal() * Long * 0.34;
					const FVector Start = Knot + FVector(0, 0, 0.1 * Any(2));
					const FVector Bend = Start + (Away * 0.55 - FVector(0, 0, Hang * 0.60)) * Long, Tip = Start + (Away - FVector(0, 0, Hang * 0.85)) * Long;

					const int32 First = Leaves.Mesh.Vertices.Num();
					const FVector Line[] = { Start, Bend, Tip };
					const double Along[] = { 1.0, 0.45, 0.0 };
					const FColor Colors[] = { Dark, Low, High };
					for (int32 Step = 0; Step < 3; ++Step)
					{
						for (const double Edge : { -1.0, 1.0 })
						{
							const FVector Place = Line[Step] + Across * Edge - FVector(0, 0, Step == 1 ? Long * 0.05 : 0.0);
							Leaves.Vertex(Place, ((Place - Heart).GetSafeNormal() + FVector(0, 0, 0.45)).GetSafeNormal(), Bough.At(0.5 + 0.5 * Edge, Along[Step]), Colors[Step]);
						}
					}
					for (const int32 Corner : { First, First + 2 })
					{
						Leaves.Triangle(Corner, Corner + 1, Corner + 3);
						Leaves.Triangle(Corner, Corner + 3, Corner + 2);
					}

					// The picture of the curtain holds its bough a tenth below the upper edge
					const FVector Half = (Tip - Start) * 0.5;
					const double Depth = FMath::Min(Long * 0.30, 0.65);
					const FVector Middle = Start + Half - FVector(0, 0, Depth * 0.8 + Hang * 0.12 * Long);
					AddLeaves(Leaves, Middle, Half, FVector(0, 0, Depth), Heart, Curtain, Dark, Low);
				}
			}
			// The top shoot
			const FVector Top = Foot + FVector(0, 0, H * 0.955);
			for (const FVector& Side : { FVector(1, 0, 0), FVector(0, 1, 0) })
			{
				AddLeaves(Leaves, Top, Side * H * 0.02, FVector(0, 0, H * 0.045), Top - FVector(0, 0, 1), Bough, Low, High);
			}
			return;
		}

		const uint32 Tints[] = { 0xFFFFFF, 0xEAF6E2, 0xFFF3CF, 0xE6EDD6 };
		const uint32 Tint = Tints[Mix(Seed) % 4];
		const double Wide = H * 0.29 * Slim, High = H * 0.42;   // as in the picture of the tree
		const FVector Heart = Foot + FVector(0, 0, H * 0.54);
		const FColor Bark = Paint(0xE8E0D8, Tone);

		// Some eighteen clouds of leaves around the middle, each on a bough of its own and made of small bunches
		constexpr int32 Clouds = 18, Bunches = 9;
		for (int32 Cloud = 0; Cloud < Clouds; ++Cloud)
		{
			const auto Any = [&](uint32 What) { return Chance(Seed, 100 + Cloud * 64 + What) * 2.0 - 1.0; };
			const double Z = 1.0 - 1.85 * (Cloud + 0.5) / Clouds;
			const double Around = FMath::Sqrt(1.0 - Z * Z), Angle = Turn + Cloud * 2.4 + 0.3 * Any(0);
			const double Out01 = 0.66 + 0.12 * Any(1), Radius = Wide * (0.40 + 0.08 * Any(2));
			const FVector Center = Heart + FVector(FMath::Cos(Angle) * Around * Wide, FMath::Sin(Angle) * Around * Wide, Z * High) * Out01;
			AddBough(Leaves, Foot + FVector(0, 0, H * (0.16 + 0.024 * (Clouds - Cloud))), Center, 0.03 + H * 0.004, Bark);
			for (int32 Bunch = 0; Bunch < Bunches; ++Bunch)
			{
				const uint32 Own = 4 + Bunch * 6;
				const double Up = 1.0 - 1.7 * (Bunch + 0.5) / Bunches, Ring = FMath::Sqrt(1.0 - Up * Up), Turned = Bunch * 2.4 + 3.0 * Any(3);
				const FVector Away(FMath::Cos(Turned) * Ring, FMath::Sin(Turned) * Ring, Up);
				const FVector Face = (Away + FVector(Any(Own), Any(Own + 1), Any(Own + 2)) * 0.8).GetSafeNormal();
				const FVector Level = FVector(-Face.Y, Face.X, 0.02).GetSafeNormal(), Steep = FVector::CrossProduct(Face, Level);
				const double Roll = Any(Own + 3) * 3.14, Size = Wide * (0.30 + 0.07 * Any(Own + 4));
				const FVector Middle = Center + Away * Radius * (0.75 + 0.2 * Any(Own + 5));
				// The light follows the cloud and the whole crown, the undersides are darker
				const float Shade = Tone * static_cast<float>(0.86 + 0.14 * Up);
				AddLeaves(Leaves, Middle, (Level * FMath::Cos(Roll) + Steep * FMath::Sin(Roll)) * Size, (Steep * FMath::Cos(Roll) - Level * FMath::Sin(Roll)) * Size, (Center + Heart) * 0.5,
					FLeafField{ Bunch % 2 ? 1.0 : 0.0, 0.0, 1.0 }, Paint(Tint, Shade * 0.82f), Paint(Tint, Shade));
			}
		}
	}

	// ---- Things along the streets ----

	constexpr uint32 PoleColor = 0x8A8F92;

	/** A round post, standing at (U, V) of the frame. */
	void AddPole(FIslandBuilder& Builder, const FTurnedBox& F, double U, double V, double Low, double High, double Radius, double TopRadius, FColor Color, bool bTop)
	{
		constexpr int32 Sides = 6;
		FVector Foot[Sides], Head[Sides];
		for (int32 Side = 0; Side < Sides; ++Side)
		{
			const double Angle = Side * UE_DOUBLE_TWO_PI / Sides;
			Foot[Side] = F.At(U + FMath::Cos(Angle) * Radius, V + FMath::Sin(Angle) * Radius, Low);
			Head[Side] = F.At(U + FMath::Cos(Angle) * TopRadius, V + FMath::Sin(Angle) * TopRadius, High);
		}
		for (int32 Side = 0; Side < Sides; ++Side)
		{
			const int32 Next = (Side + 1) % Sides;
			Builder.Quad(Foot[Side], Foot[Next], Head[Next], Head[Side], Color);
			if (bTop && Side > 0 && Side < Sides - 1)
			{
				Builder.Corner(Head[0], Head[Side], Head[Next], Color);
			}
		}
	}

	/** A flat plate with NumCorners corners that looks to the front of the frame (or to its back). */
	void AddPlate(FIslandBuilder& Builder, const FTurnedBox& F, double Z, double V, double Radius, int32 NumCorners, double Turn, FColor Color, bool bBack = false)
	{
		const auto Corner = [&](int32 Index)
		{
			const double Angle = Turn + Index * UE_DOUBLE_TWO_PI / NumCorners;
			return F.At(FMath::Cos(Angle) * Radius, V, Z + FMath::Sin(Angle) * Radius);
		};
		for (int32 Index = 1; Index + 1 < NumCorners; ++Index)
		{
			Builder.Corner(Corner(0), Corner(bBack ? Index + 1 : Index), Corner(bBack ? Index : Index + 1), Color);
		}
	}

	/** A rectangle that looks to the front of the frame. */
	void AddPanel(FIslandBuilder& Builder, const FTurnedBox& F, double U0, double U1, double Z0, double Z1, double V, FColor Color)
	{
		Builder.Quad(F.At(U0, V, Z0), F.At(U1, V, Z0), F.At(U1, V, Z1), F.At(U0, V, Z1), Color);
	}

	/** One digit made of seven strokes, like on a pocket calculator. */
	void AddDigit(FIslandBuilder& Builder, const FTurnedBox& F, int32 Digit, double U, double Z, double V, double Height, FColor Color)
	{
		static const uint8 Strokes[10] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F };
		const double H = Height / 2, W = Height * 0.27, T = Height * 0.075;
		const auto Stroke = [&](int32 Bit, double U0, double U1, double Z0, double Z1)
		{
			if (Strokes[Digit] & (1 << Bit))
			{
				AddPanel(Builder, F, U + U0, U + U1, Z + Z0, Z + Z1, V, Color);
			}
		};
		Stroke(0, -W - T, W + T, H - T, H + T);
		Stroke(1, W - T, W + T, 0.0, H);
		Stroke(2, W - T, W + T, -H, 0.0);
		Stroke(3, -W - T, W + T, -H - T, -H + T);
		Stroke(4, -W - T, -W + T, -H, 0.0);
		Stroke(5, -W - T, -W + T, 0.0, H);
		Stroke(6, -W - T, W + T, -T, T);
	}

	void AddSign(FIslandBuilder& Builder, const FTurnedBox& F, int32 Variant)
	{
		const FColor White = Paint(0xF2F2EE), Red = Paint(0xC8201E), Blue = Paint(0x1C57A5), Grey = Paint(PoleColor), Black = Paint(0x1B1B1D);
		constexpr double Front = -0.05;
		AddPole(Builder, F, 0.0, 0.0, -0.3, Variant == 4 ? 2.75 : 2.55, 0.035, 0.035, Grey);
		switch (Variant)
		{
		case 0: // give way: a triangle that stands on its tip
			AddPlate(Builder, F, 2.3, Front, 0.52, 3, UE_DOUBLE_TWO_PI / 12, Red);
			AddPlate(Builder, F, 2.3, Front - 0.012, 0.34, 3, UE_DOUBLE_TWO_PI / 12, White);
			AddPlate(Builder, F, 2.3, Front + 0.012, 0.52, 3, UE_DOUBLE_TWO_PI / 12, Grey, true);
			break;
		case 1: // 50
		case 2: // 80
			AddPlate(Builder, F, 2.25, Front, 0.32, 16, 0.0, Red);
			AddPlate(Builder, F, 2.25, Front - 0.012, 0.25, 16, 0.0, White);
			AddPlate(Builder, F, 2.25, Front + 0.012, 0.32, 16, 0.0, Grey, true);
			AddDigit(Builder, F, Variant == 1 ? 5 : 8, -0.095, 2.25, Front - 0.024, 0.22, Black);
			AddDigit(Builder, F, 0, 0.095, 2.25, Front - 0.024, 0.22, Black);
			break;
		case 3: // crossing: a blue square with a white triangle and somebody walking
			AddPlate(Builder, F, 2.25, Front, 0.42, 4, UE_DOUBLE_TWO_PI / 8, Blue);
			AddPlate(Builder, F, 2.2, Front - 0.012, 0.29, 3, UE_DOUBLE_TWO_PI / 4, White);
			AddPlate(Builder, F, 2.25, Front + 0.012, 0.42, 4, UE_DOUBLE_TWO_PI / 8, Grey, true);
			AddPanel(Builder, F, -0.025, 0.025, 2.17, 2.3, Front - 0.024, Black);
			Builder.Quad(F.At(-0.09, Front - 0.024, 2.07), F.At(-0.05, Front - 0.024, 2.07), F.At(0.02, Front - 0.024, 2.18), F.At(-0.02, Front - 0.024, 2.18), Black);
			Builder.Quad(F.At(0.05, Front - 0.024, 2.07), F.At(0.09, Front - 0.024, 2.07), F.At(0.02, Front - 0.024, 2.18), F.At(-0.02, Front - 0.024, 2.18), Black);
			AddPlate(Builder, F, 2.335, Front - 0.024, 0.03, 6, 0.0, Black);
			break;
		default: // bus stop: a blue and white board on both sides
			AddBox(Builder, F, 0.3, 0.03, 2.2, 2.75, White);
			AddPanel(Builder, F, -0.3, 0.3, 2.5, 2.751, -0.035, Blue);
			Builder.Quad(F.At(0.3, 0.035, 2.5), F.At(-0.3, 0.035, 2.5), F.At(-0.3, 0.035, 2.751), F.At(0.3, 0.035, 2.751), Blue);
			AddPanel(Builder, F, -0.2, 0.2, 1.1, 1.7, -0.045, White); // the timetable
			break;
		}
	}

	/** The simple version of a hatchback, for parked cars that are not close. Its middle is at the frame, on the road. */
	void AddSimpleCar(FIslandBuilder& Builder, const FTurnedBox& F, uint32 PaintColor)
	{
		const FColor Body = Paint(PaintColor), Glass = Paint(0x1C2A33), Dark = Paint(0x1E1F21), Rim = Paint(0x8D9194);
		constexpr double Half = 0.82;

		// Side view of the body, from the back bumper round to the boot (along, up)
		static const double Side[][2] = { { -2.0, 0.27 }, { 2.0, 0.25 }, { 2.03, 0.55 }, { 1.9, 0.72 }, { 0.98, 0.9 }, { -1.86, 0.93 }, { -2.02, 0.72 } };
		constexpr int32 Num = UE_ARRAY_COUNT(Side);
		for (int32 Index = 0; Index < Num; ++Index)
		{
			const double* A = Side[Index];
			const double* B = Side[(Index + 1) % Num];
			// Round the outside: the left and right side are at -V and +V
			Builder.Quad(F.At(A[0], -Half, A[1]), F.At(A[0], Half, A[1]), F.At(B[0], Half, B[1]), F.At(B[0], -Half, B[1]), Index == 0 ? Dark : Body);
			if (Index > 0 && Index + 1 < Num)
			{
				Builder.Corner(F.At(Side[0][0], -Half, Side[0][1]), F.At(A[0], -Half, A[1]), F.At(B[0], -Half, B[1]), Body);
				Builder.Corner(F.At(Side[0][0], Half, Side[0][1]), F.At(B[0], Half, B[1]), F.At(A[0], Half, A[1]), Body);
			}
		}

		// Windows and roof
		const FVector Low[4] = { F.At(-1.84, -0.77, 0.92), F.At(1.0, -0.77, 0.9), F.At(1.0, 0.77, 0.9), F.At(-1.84, 0.77, 0.92) };
		const FVector High[4] = { F.At(-1.42, -0.6, 1.4), F.At(0.24, -0.6, 1.4), F.At(0.24, 0.6, 1.4), F.At(-1.42, 0.6, 1.4) };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const int32 Next = (Index + 1) % 4;
			Builder.Quad(Low[Index], Low[Next], High[Next], High[Index], Glass);
		}
		Builder.Quad(High[0], High[1], High[2], High[3], Body);
		for (const double Edge : { -1.0, 1.0 })
		{
			// The post between the doors
			const double Out = 0.012 * Edge;
			const FVector A = F.At(-0.42, 0.77 * Edge + Out, 0.9), B = F.At(-0.3, 0.77 * Edge + Out, 0.9), C = F.At(-0.36, 0.6 * Edge + Out, 1.4), D = F.At(-0.48, 0.6 * Edge + Out, 1.4);
			if (Edge < 0)
			{
				Builder.Quad(A, B, C, D, Body);
			}
			else
			{
				Builder.Quad(B, A, D, C, Body);
			}
		}

		// Lamps, number plates and bumpers
		for (const double Edge : { -1.0, 1.0 })
		{
			Builder.Quad(F.At(1.99, Edge * 0.6 - 0.16, 0.56), F.At(1.99, Edge * 0.6 + 0.16, 0.56), F.At(1.93, Edge * 0.6 + 0.16, 0.7), F.At(1.93, Edge * 0.6 - 0.16, 0.7), Paint(0xE9ECDE));
			Builder.Quad(F.At(-2.035, Edge * 0.64 + 0.13, 0.6), F.At(-2.035, Edge * 0.64 - 0.13, 0.6), F.At(-2.0, Edge * 0.64 - 0.13, 0.82), F.At(-2.0, Edge * 0.64 + 0.13, 0.82), Paint(0x8E0F13));
		}
		Builder.Quad(F.At(2.045, -0.26, 0.38), F.At(2.045, 0.26, 0.38), F.At(2.045, 0.26, 0.49), F.At(2.045, -0.26, 0.49), Paint(0xEDEDE8));
		Builder.Quad(F.At(-2.04, 0.26, 0.38), F.At(-2.04, -0.26, 0.38), F.At(-2.04, -0.26, 0.49), F.At(-2.04, 0.26, 0.49), Paint(0xEDEDE8));

		// Wheels: round plates on the sides, down to the road
		constexpr int32 Corners = 10;
		for (const double Axle : { -1.24, 1.22 })
		{
			for (const double Edge : { -1.0, 1.0 })
			{
				for (int32 Ring = 0; Ring < 2; ++Ring)
				{
					const double Radius = Ring == 0 ? 0.32 : 0.18;
					const double V = Edge * (Half + 0.012 + Ring * 0.012);
					const auto Point = [&](int32 Index)
					{
						const double Angle = Index * UE_DOUBLE_TWO_PI / Corners;
						return F.At(Axle + FMath::Cos(Angle) * Radius, V, 0.32 + FMath::Sin(Angle) * Radius);
					};
					for (int32 Index = 1; Index + 1 < Corners; ++Index)
					{
						Builder.Corner(Point(0), Point(Edge < 0 ? Index : Index + 1), Point(Edge < 0 ? Index + 1 : Index), Ring == 0 ? Dark : Rim);
					}
				}
			}
		}
		AddBox(Builder, FTurnedBox{ F.At(-1.24, 0.0, 0.0), F.Side, F.Back }, 0.2, Half - 0.05, 0.02, 0.4, Dark, false); // the tyres from in front and behind
		AddBox(Builder, FTurnedBox{ F.At(1.22, 0.0, 0.0), F.Side, F.Back }, 0.2, Half - 0.05, 0.02, 0.4, Dark, false);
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
		AddTree(Data, Data.Trees[Index], Index, true, Out);
	}
	for (const int32 Index : Tile.Blocks)
	{
		AddBlock(Data, Data.Blocks[Index], Out[EIslandLayer::Plain]);
	}
}

void IslandMesher::AddBranches(const FIslandData& Data, int32 SquareX, int32 SquareY, FIslandMesh& Out)
{
	const double West = SquareX * BranchSquare - Data.Border, South = SquareY * BranchSquare - Data.Border;
	for (const int32 Index : Data.Tile(Data.TileOf(West + BranchSquare / 2), Data.TileOf(South + BranchSquare / 2)).Trees)
	{
		const FIslandTree& Tree = Data.Trees[Index];
		if (Tree.IsClose() && Tree.X >= West && Tree.X < West + BranchSquare && Tree.Y >= South && Tree.Y < South + BranchSquare)
		{
			AddCrown(Data, Tree, Index, Out);
		}
	}
	for (FColor& Color : Out.Colors)
	{
		Color.A = 128;   // fades in the distance, see IslandMaterials
	}
}

void IslandMesher::AddGrass(const FIslandData& Data, int32 SquareX, int32 SquareY, FIslandMesh& Out)
{
	const double West = SquareX * GrassSquare - Data.Border, South = SquareY * GrassSquare - Data.Border;
	const FIslandTile& Tile = Data.Tile(Data.TileOf(West + GrassSquare / 2), Data.TileOf(South + GrassSquare / 2));

	// Nothing grows on streets, pavements and tracks, nor right beside them
	constexpr double Beside = 0.5;
	struct FEdge
	{
		double X, Y, OutX, OutY;
	};
	TArray<FEdge> Paved;   // three for each triangle
	if (Tile.Surface != INDEX_NONE)
	{
		const FIslandSurface& Surface = Data.Surfaces[Tile.Surface];
		for (int32 Layer = 0; Layer < FIslandSurface::Lines; ++Layer)
		{
			const TArray<FVector3f>& Corners = Surface.Corners[Layer];
			const TArray<uint16>& Triangles = Surface.Triangles[Layer];
			for (int32 Index = 0; Index + 2 < Triangles.Num(); Index += 3)
			{
				const FVector3f Points[] = { Corners[Triangles[Index]], Corners[Triangles[Index + 1]], Corners[Triangles[Index + 2]] };
				if (FMath::Max3(Points[0].X, Points[1].X, Points[2].X) < West - Beside || FMath::Min3(Points[0].X, Points[1].X, Points[2].X) > West + GrassSquare + Beside
					|| FMath::Max3(Points[0].Y, Points[1].Y, Points[2].Y) < South - Beside || FMath::Min3(Points[0].Y, Points[1].Y, Points[2].Y) > South + GrassSquare + Beside
					|| Points[0].Z > Data.GroundHeight(Points[0].X, Points[0].Y) + 1.5f)
				{
					continue;
				}
				const double Turn = (Points[1].X - Points[0].X) * (Points[2].Y - Points[0].Y) - (Points[1].Y - Points[0].Y) * (Points[2].X - Points[0].X) > 0.f ? 1.0 : -1.0;
				for (int32 Corner = 0; Corner < 3; ++Corner)
				{
					const FVector3f& A = Points[Corner];
					const FVector3f& B = Points[(Corner + 1) % 3];
					const double Length = FMath::Max(FMath::Sqrt(static_cast<double>((B.X - A.X) * (B.X - A.X) + (B.Y - A.Y) * (B.Y - A.Y))), 1.0e-4);
					Paved.Add({ A.X, A.Y, Turn * (B.Y - A.Y) / Length, Turn * (A.X - B.X) / Length });
				}
			}
		}
	}
	const auto IsPaved = [&](double X, double Y)
	{
		for (int32 Index = 0; Index < Paved.Num(); Index += 3)
		{
			bool bInside = true;
			for (int32 Side = Index; Side < Index + 3 && bInside; ++Side)
			{
				bInside = (X - Paved[Side].X) * Paved[Side].OutX + (Y - Paved[Side].Y) * Paved[Side].OutY < Beside;
			}
			if (bInside)
			{
				return true;
			}
		}
		for (const FIslandRoadPiece& Piece : Tile.Roads)
		{
			const FIslandRoad& Road = Data.Roads[Piece.Road];
			for (int32 Index = Piece.First; Road.Kind == EIslandRoad::Rail && Index < Piece.Last; ++Index)
			{
				const FVector2D A(Road.Points[Index].X, Road.Points[Index].Y), Step(Road.Points[Index + 1].X - A.X, Road.Points[Index + 1].Y - A.Y), Way(X - A.X, Y - A.Y);
				const double Share = FMath::Clamp((Way.X * Step.X + Way.Y * Step.Y) / FMath::Max(Step.X * Step.X + Step.Y * Step.Y, 0.01), 0.0, 1.0);
				const double AwayX = Way.X - Step.X * Share, AwayY = Way.Y - Step.Y * Share, Reach = Road.Width / 2 + 1.0;
				if (AwayX * AwayX + AwayY * AwayY < Reach * Reach)
				{
					return true;
				}
			}
		}
		return false;
	};

	FIslandBuilder Builder(Data, Out);
	constexpr int32 PerSide = 27;
	constexpr double Gap = GrassSquare / PerSide;
	for (int32 Index = 0; Index < PerSide * PerSide; ++Index)
	{
		const uint32 Seed = Mix(SquareY * 8191 + SquareX) + Index;
		const double X = West + (Index % PerSide + Chance(Seed, 1)) * Gap;
		const double Y = South + (Index / PerSide + Chance(Seed, 2)) * Gap;
		const int32 Column = FMath::Clamp(FMath::RoundToInt32((X + Data.Border) / Data.Cell), 1, Data.Size - 2);
		const int32 Row = FMath::Clamp(FMath::RoundToInt32((Y + Data.Border) / Data.Cell), 1, Data.Size - 2);
		const EIslandCover Cover = Data.CoverAt(Column, Row);
		const bool bLawn = Cover == EIslandCover::Park, bField = Cover == EIslandCover::Field;
		const bool bMeadow = Cover == EIslandCover::Grass || Cover == EIslandCover::Vineyard || (Cover == EIslandCover::Town && GroundNormal(Data, Column, Row, 1).Z < 0.95);
		if (!(bLawn || bField || bMeadow || Cover == EIslandCover::Forest) || (Cover == EIslandCover::Forest && Chance(Seed, 3) > 0.7f))
		{
			continue;
		}
		const double Height = Data.GroundHeight(X, Y);
		if (Data.WaterHeight(X, Y) > Height - 0.1
			|| GroundNormal(Data, Column, Row, 1).Z < 0.82 || IsPaved(X, Y))   // bare rock where it is steep
		{
			continue;
		}

		const FVector Foot(X, Y, Height);
		const double High = (bLawn ? 0.08 : bField ? 0.30 : 0.20) * (0.7 + 0.7 * Chance(Seed, 4));
		const double Wide = High * (1.1 + 0.6 * Chance(Seed, 5));
		const float Tone = 0.92f + 0.16f * Chance(Seed, 6);
		const FColor Low = Paint(bField ? 0xD8CA92 : 0xD2D9B6, Tone), Top = Paint(bField ? 0xE6D79C : 0xDEE4C2, Tone);
		// Two crossed pieces that follow the slope; the light falls on them as on the ground
		const double Angle = Chance(Seed, 7) * 3.14;
		for (int32 Piece = 0; Piece < 2; ++Piece)
		{
			const double Turned = Angle + Piece * (1.2 + 0.7 * Chance(Seed, 9));
			const FVector Along(FMath::Cos(Turned), FMath::Sin(Turned), 0.0);
			const double Rise = Data.GroundHeight(X + Along.X * Wide, Y + Along.Y * Wide) - Data.GroundHeight(X - Along.X * Wide, Y - Along.Y * Wide);
			const FVector Up = FVector(-Along.Y, Along.X, 0.0) * High * (Chance(Seed, 10 + Piece) * 0.9 - 0.45) + FVector(0, 0, High);
			AddLeaves(Builder, Foot + Up - FVector(0, 0, 0.07), Along * Wide + FVector(0, 0, Rise / 2), Up, Foot - FVector(0, 0, 4.0),
				FLeafField{ 3.0, 0.0, 1.0 }, Low, Top);
		}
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
			for (const int32 Index : Tile.Blocks)
			{
				if (Data.Blocks[Index].High - Data.Blocks[Index].Low > 5.f)
				{
					AddBlock(Data, Data.Blocks[Index], Out[EIslandLayer::Plain]);
				}
			}
			for (const int32 Index : Tile.Buildings)
			{
				AddBuilding(Data, Data.Buildings[Index], Index, false, Out);
			}
			for (const int32 Index : Tile.Trees)
			{
				AddTree(Data, Data.Trees[Index], Index, false, Out);
			}
		}
	}
}

void IslandMesher::MergeSolid(const FIslandMeshSet& In, FIslandMesh& Out, TArray<EIslandStuff>& OutStuff)
{
	const auto StuffOf = [](EIslandLayer Layer, const FColor& Color)
	{
		switch (Layer)
		{
		case EIslandLayer::Ground:
			return Color.A > 127 ? EIslandStuff::Soil : EIslandStuff::Stone;
		case EIslandLayer::Glass:
			return EIslandStuff::Glass;
		case EIslandLayer::Boards:
			return EIslandStuff::Metal;
		case EIslandLayer::Plain:
			// Only wood is brown
			return Color.R > Color.G + 10 && Color.G > Color.B + 6 && Color.R < 190 ? EIslandStuff::Wood : EIslandStuff::Stone;
		default:
			return EIslandStuff::Stone;
		}
	};
	for (int32 Layer = 0; Layer < static_cast<int32>(EIslandLayer::Count); ++Layer)
	{
		if (Layer == static_cast<int32>(EIslandLayer::Leaves) || Layer == static_cast<int32>(EIslandLayer::Water) || Layer == static_cast<int32>(EIslandLayer::Marks))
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
		for (int32 Index = 0; Index + 2 < Part.Triangles.Num(); Index += 3)
		{
			OutStuff.Add(StuffOf(static_cast<EIslandLayer>(Layer), Part.Colors[Part.Triangles[Index]]));
		}
	}
}

float IslandMesher::LampMoment(const FIslandThing& Lamp)
{
	return 0.9f * Chance(static_cast<uint32>(FMath::RoundToInt32(Lamp.X * 3.f) * 7919 + FMath::RoundToInt32(Lamp.Y * 3.f)), 5);
}

FVector2D IslandMesher::LampHead(const FIslandThing& Lamp)
{
	return Lamp.Variant ? FVector2D(1.7, 8.6) : FVector2D(0.9, 6.2);
}

void IslandMesher::AddThing(const FIslandData& Data, const FIslandThing& Thing, FIslandMesh& Out)
{
	FIslandBuilder Builder(Data, Out);
	const double C = FMath::Cos(Thing.Yaw), S = FMath::Sin(Thing.Yaw);
	// Parked cars and the lines around them follow the slope of the road
	const FTurnedBox F{ FVector(Thing.X, Thing.Y, Thing.Z), FVector(C * FMath::Cos(Thing.Pitch), S * FMath::Cos(Thing.Pitch), FMath::Sin(Thing.Pitch)), FVector(-S, C, 0.0) };
	const FColor Steel = Paint(PoleColor), Dark = Paint(0x2B2D30);
	const auto Box = [&](double U, double V, double HalfW, double HalfD, double Low, double High, FColor Color)
	{
		AddBox(Builder, FTurnedBox{ F.At(U, V, 0.0), F.Side, F.Back }, HalfW, HalfD, Low, High, Color);
	};

	switch (Thing.Kind)
	{
	case EIslandThing::Lamp:
	{
		const double Height = LampHead(Thing).Y, Arm = LampHead(Thing).X;
		AddPole(Builder, F, 0.0, 0.0, -0.4, 1.1, 0.1, 0.1, Steel);
		AddPole(Builder, F, 0.0, 0.0, 1.1, Height, 0.07, 0.045, Steel);
		Box(0.0, -Arm / 2, 0.03, Arm / 2, Height - 0.1, Height - 0.03, Steel);
		Box(0.0, -Arm - 0.25, 0.13, 0.36, Height - 0.13, Height - 0.01, Paint(0x5D6265));
		const double V0 = -Arm - 0.55, V1 = -Arm + 0.05, Z = Height - 0.135;
		// The alpha tells the material when it shines, see IslandMaterials
		FColor Glass = Paint(0xF4EFD8);
		Glass.A = static_cast<uint8>(LampMoment(Thing) * 0.5f * 255.f);
		Builder.Quad(F.At(-0.1, V0, Z), F.At(-0.1, V1, Z), F.At(0.1, V1, Z), F.At(0.1, V0, Z), Glass);
		break;
	}
	case EIslandThing::Bench:
	{
		const FColor Wood = Paint(0x9A5B34);
		for (const double U : { -0.7, 0.7 })
		{
			Box(U, 0.0, 0.03, 0.2, 0.0, 0.42, Dark);
			Box(U, 0.2, 0.03, 0.03, 0.0, 0.85, Dark);
		}
		for (const double V : { -0.17, -0.02, 0.13 })
		{
			Box(0.0, V, 0.95, 0.06, 0.42, 0.46, Wood);
		}
		Box(0.0, 0.16, 0.95, 0.015, 0.56, 0.67, Wood);
		Box(0.0, 0.16, 0.95, 0.015, 0.73, 0.84, Wood);
		break;
	}
	case EIslandThing::Bin:
		// The steel "Abfallhai"
		AddPole(Builder, F, 0.0, 0.0, 0.0, 0.95, 0.21, 0.21, Steel, false);
		AddPole(Builder, F, 0.0, 0.0, 0.95, 1.12, 0.21, 0.1, Steel);
		AddPanel(Builder, F, -0.1, 0.1, 0.72, 0.88, -0.2, Dark);
		break;
	case EIslandThing::Shelter:
	{
		const FColor Glass = Paint(0x8FA9B0);
		for (const double U : { -1.85, 1.85 })
		{
			Box(U, 0.52, 0.04, 0.04, 0.0, 2.35, Dark);
			Box(U, -0.45, 0.04, 0.04, 0.0, 2.35, Dark);
		}
		Box(0.0, 0.52, 1.8, 0.012, 0.25, 2.15, Glass);
		Box(-1.85, 0.05, 0.012, 0.42, 0.25, 2.15, Glass);
		Box(0.0, 0.03, 2.0, 0.68, 2.35, 2.45, Dark);
		Box(-0.4, 0.28, 0.95, 0.18, 0.42, 0.47, Paint(0x9A5B34));
		Box(-0.4, 0.4, 0.03, 0.03, 0.0, 0.42, Dark);
		// A board for posters, still empty
		Box(1.85, 0.05, 0.06, 0.42, 0.3, 2.1, Paint(0xDCDDD8));
		break;
	}
	case EIslandThing::Sign:
		AddSign(Builder, F, Thing.Variant);
		break;
	case EIslandThing::Post:
		AddPole(Builder, F, 0.0, 0.0, -0.4, 0.98, 0.06, 0.055, Paint(0xEDEDE8));
		AddPole(Builder, F, 0.0, 0.0, 0.7, 0.86, 0.066, 0.065, Dark, false);
		AddPanel(Builder, F, -0.03, 0.03, 0.72, 0.84, -0.068, Paint(0xF6E9B0));
		break;
	case EIslandThing::Hydrant:
	{
		const FColor Red = Paint(0xB5231F);
		AddPole(Builder, F, 0.0, 0.0, -0.2, 0.82, 0.11, 0.1, Red, false);
		AddPole(Builder, F, 0.0, 0.0, 0.82, 0.95, 0.13, 0.05, Red);
		Box(0.0, 0.0, 0.19, 0.05, 0.58, 0.68, Steel);
		break;
	}
	case EIslandThing::ParkingSpace:
	{
		// Blue zone
		const FColor Blue = Paint(0x3E7FC4);
		const auto Line = [&](double U0, double U1, double V0, double V1)
		{
			Builder.Quad(F.At(U0, V0, 0.03), F.At(U1, V0, 0.03), F.At(U1, V1, 0.03), F.At(U0, V1, 0.03), Blue);
		};
		Line(-3.0, 3.0, 0.94, 1.02);
		Line(-3.0, 3.0, -1.02, -0.94);
		Line(-3.0, -2.92, -0.94, 0.94);
		Line(2.92, 3.0, -0.94, 0.94);
		break;
	}
	case EIslandThing::Barrier:
	{
		// At a level crossing: the bar stands open beside its post, with lights and a St Andrew's cross
		const FColor Red = Paint(0xC2221D), White = Paint(0xF0EFEA);
		const double Size = Thing.Variant / 10.0;
		AddPole(Builder, F, 0.0, 0.0, -0.4, 3.0, 0.06, 0.06, Steel);
		Box(0.0, 0.32, 0.2, 0.16, 0.0, 1.05, Paint(0xB9BDBF));
		const int32 Stripes = FMath::Max(4, FMath::RoundToInt32(Size / 0.6));
		for (int32 Stripe = 0; Stripe < Stripes; ++Stripe)
		{
			const double From = 1.0 + Size * Stripe / Stripes, To = 1.0 + Size * (Stripe + 1) / Stripes;
			Box(0.0, 0.32, 0.05, 0.035, From, To, Stripe % 2 ? White : Red);
		}
		Box(0.0, -0.09, 0.36, 0.03, 1.85, 2.2, Dark);
		for (const double U : { -0.18, 0.18 })
		{
			AddPlate(Builder, FTurnedBox{ F.At(U, 0.0, 0.0), F.Side, F.Back }, 2.03, -0.125, 0.11, 10, 0.0, Red);
		}
		for (const double Turn : { -1.0, 1.0 })
		{
			const FVector Way = F.Side * 0.55 + FVector(0, 0, 0.3 * Turn), Thick = FVector(0, 0, 0.09);
			const FVector Place = F.At(0.0, -0.1 - 0.01 * Turn, 2.65);
			Builder.Quad(Place - Way - Thick, Place + Way - Thick, Place + Way + Thick, Place - Way + Thick, White);
			Builder.Quad(Place + Way - Thick, Place - Way - Thick, Place - Way + Thick, Place + Way + Thick, White);
			Builder.Quad(Place - Way - Thick - F.Back * 0.004, Place - Way * 0.6 - Thick - F.Back * 0.004, Place - Way * 0.6 + Thick - F.Back * 0.004, Place - Way + Thick - F.Back * 0.004, Red);
			Builder.Quad(Place + Way * 0.6 - Thick - F.Back * 0.004, Place + Way - Thick - F.Back * 0.004, Place + Way + Thick - F.Back * 0.004, Place + Way * 0.6 + Thick - F.Back * 0.004, Red);
		}
		break;
	}
	case EIslandThing::ParkedCar:
		AddSimpleCar(Builder, F, Thing.Color);
		break;
	default:
		break;
	}
}
