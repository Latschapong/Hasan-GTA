// Grand Theft Automechatroniker

#include "IslandData.h"

namespace
{
	/** Reads the file piece by piece and never past its end. */
	class FByteReader
	{
	public:
		FByteReader(const uint8* InBytes, int64 InSize) : Bytes(InBytes), Size(InSize) {}

		const uint8* Take(int64 Count)
		{
			if (bBroken || Count < 0 || Count > Size - Position)
			{
				bBroken = true;
				return nullptr;
			}
			const uint8* Result = Bytes + Position;
			Position += Count;
			return Result;
		}

		template <class T>
		T Read()
		{
			T Value{};
			if (const uint8* Source = Take(sizeof(T)))
			{
				FMemory::Memcpy(&Value, Source, sizeof(T));
			}
			return Value;
		}

		/** The number of things that follow; each needs at least MinBytes. */
		int32 Count(int64 MinBytes)
		{
			const int32 Value = Read<int32>();
			if (Value < 0 || Value * MinBytes > Size - Position)
			{
				bBroken = true;
				return 0;
			}
			return Value;
		}

		template <class T>
		void ReadArray(TArray<T>& Out, int32 Num)
		{
			if (const uint8* Source = Take(static_cast<int64>(Num) * sizeof(T)))
			{
				Out.SetNumUninitialized(Num);
				FMemory::Memcpy(Out.GetData(), Source, static_cast<SIZE_T>(Num) * sizeof(T));
			}
		}

		FString Text()
		{
			const uint16 Length = Read<uint16>();
			const uint8* Source = Take(Length);
			if (!Source || Length == 0)
			{
				return FString();
			}
			const FUTF8ToTCHAR Converted(reinterpret_cast<const ANSICHAR*>(Source), Length);
			return FString(Converted.Length(), Converted.Get());
		}

		bool IsBroken() const { return bBroken; }

	private:
		const uint8* Bytes;
		int64 Size;
		int64 Position = 0;
		bool bBroken = false;
	};

	/** Stored as differences in centimetres along each row; 0 means "nothing here". */
	bool ReadHeights(FByteReader& Reader, int32 Size, TArray<float>& Out, float Nothing)
	{
		const uint8* Source = Reader.Take(static_cast<int64>(Size) * Size * 2);
		if (!Source)
		{
			return false;
		}
		Out.SetNumUninitialized(Size * Size);
		for (int32 Row = 0; Row < Size; ++Row)
		{
			uint16 Value = 0;
			for (int32 Column = 0; Column < Size; ++Column, Source += 2)
			{
				Value = static_cast<uint16>(Value + (Source[0] | (Source[1] << 8)));
				Out[Row * Size + Column] = Value == 0 ? Nothing : Value * 0.01f - 60.f;
			}
		}
		return true;
	}

	/** Three whole numbers per point: centimetres from the corner of the tile (10 m earlier), and above -60 m. */
	void ReadPoints(FByteReader& Reader, int32 Num, double OriginX, double OriginY, TArray<FVector3f>& Out)
	{
		TArray<uint16> Raw;
		Reader.ReadArray(Raw, Num * 3);
		if (Reader.IsBroken())
		{
			return;
		}
		Out.SetNumUninitialized(Num);
		for (int32 Index = 0; Index < Num; ++Index)
		{
			Out[Index] = FVector3f(
				static_cast<float>(OriginX + (Raw[Index * 3] - 1000) * 0.01),
				static_cast<float>(OriginY + (Raw[Index * 3 + 1] - 1000) * 0.01),
				Raw[Index * 3 + 2] * 0.01f - 60.f);
		}
	}

	bool ReadSurface(FByteReader& Reader, const FIslandData& Data, int32 Tile, FIslandSurface& Out)
	{
		const double OriginX = (Tile % Data.TilesPerSide) * Data.TileSize() - Data.Border;
		const double OriginY = (Tile / Data.TilesPerSide) * Data.TileSize() - Data.Border;
		for (int32 Layer = 0; Layer < FIslandSurface::NumLayers; ++Layer)
		{
			const int32 NumCorners = Reader.Count(6);
			const int32 NumTriangles = Reader.Count(6);
			ReadPoints(Reader, NumCorners, OriginX, OriginY, Out.Corners[Layer]);
			Reader.ReadArray(Out.Triangles[Layer], NumTriangles * 3);
			for (const uint16 Corner : Out.Triangles[Layer])
			{
				if (Corner >= NumCorners)
				{
					return false;
				}
			}
		}
		for (TArray<FVector3f>* Edges : { &Out.SoftEdges, &Out.Railings })
		{
			ReadPoints(Reader, Reader.Count(24) * 4, OriginX, OriginY, *Edges);
		}
		return !Reader.IsBroken();
	}
}

bool FIslandData::Parse(const uint8* Bytes, int64 NumBytes)
{
	FByteReader Reader(Bytes, NumBytes);
	Size = Reader.Read<int32>();
	Cell = Reader.Read<float>();
	Border = Reader.Read<float>();
	SeaLevel = Reader.Read<float>();
	const float StartX = Reader.Read<float>();
	const float StartY = Reader.Read<float>();
	const float StartZ = Reader.Read<float>();
	Start = FVector(StartX, StartY, StartZ);
	if (Size < TileCells + 1 || Size > 8193 || (Size - 1) % (TileCells * BlockTiles) != 0 || Cell <= 0.f)
	{
		return false;
	}
	TilesPerSide = (Size - 1) / TileCells;

	if (!ReadHeights(Reader, Size, Ground, -60.f) || !ReadHeights(Reader, Size, Level, NoWater))
	{
		return false;
	}
	Reader.ReadArray(Cover, Size * Size);

	const int32 NumRoads = Reader.Count(20);
	Roads.SetNum(NumRoads);
	for (FIslandRoad& Road : Roads)
	{
		Road.Kind = static_cast<EIslandRoad>(FMath::Min<uint8>(Reader.Read<uint8>(), static_cast<uint8>(EIslandRoad::Rail)));
		Road.bUrban = Reader.Read<uint8>() != 0;
		Road.Ends = Reader.Read<uint8>();
		Reader.Read<uint8>();
		Road.Width = Reader.Read<float>();
		Road.TrimStart = Reader.Read<float>();
		Road.TrimEnd = Reader.Read<float>();
		const int32 NumPoints = Reader.Count(sizeof(FVector3f) + 1);
		Reader.ReadArray(Road.Points, NumPoints);
		Reader.ReadArray(Road.Deck, NumPoints);
		Road.Name = Reader.Text();
		if (Reader.IsBroken() || NumPoints < 2)
		{
			return false;
		}
		Road.Along.SetNumUninitialized(NumPoints);
		Road.Along[0] = 0.f;
		for (int32 Index = 1; Index < NumPoints; ++Index)
		{
			Road.Along[Index] = Road.Along[Index - 1] + (Road.Points[Index] - Road.Points[Index - 1]).Size2D();
		}
	}
	const int32 NumSurfaces = Reader.Count(16);
	Surfaces.SetNum(NumSurfaces);
	SurfaceTiles.SetNum(NumSurfaces);
	for (int32 Index = 0; Index < NumSurfaces; ++Index)
	{
		SurfaceTiles[Index] = Reader.Read<int32>();
		if (SurfaceTiles[Index] < 0 || SurfaceTiles[Index] >= TilesPerSide * TilesPerSide || !ReadSurface(Reader, *this, SurfaceTiles[Index], Surfaces[Index]))
		{
			return false;
		}
	}
	Reader.ReadArray(Buildings, Reader.Count(sizeof(FIslandBuilding)));
	Reader.ReadArray(Trees, Reader.Count(sizeof(FIslandTree)));
	Reader.ReadArray(Things, Reader.Count(sizeof(FIslandThing)));
	Reader.ReadArray(Blocks, Reader.Count(sizeof(FIslandBlock)));

	Places.SetNum(Reader.Count(14));
	for (FIslandPlace& Place : Places)
	{
		Place.X = Reader.Read<float>();
		Place.Y = Reader.Read<float>();
		Place.Radius = Reader.Read<float>();
		Place.Name = Reader.Text();
	}
	if (Reader.IsBroken())
	{
		return false;
	}

	SortIntoTiles();
	return true;
}

void FIslandData::SortIntoTiles()
{
	Tiles.Reset();
	Tiles.SetNum(TilesPerSide * TilesPerSide);
	const auto At = [this](double X, double Y) -> FIslandTile& { return Tiles[TileOf(Y) * TilesPerSide + TileOf(X)]; };

	for (int32 RoadIndex = 0; RoadIndex < Roads.Num(); ++RoadIndex)
	{
		const TArray<FVector3f>& Points = Roads[RoadIndex].Points;
		FIslandTile* Current = nullptr;
		for (int32 Index = 0; Index + 1 < Points.Num(); ++Index)
		{
			// A road changes tile between two points; the piece belongs to where its middle is
			const FVector3f Middle = (Points[Index] + Points[Index + 1]) * 0.5f;
			FIslandTile* Here = &At(Middle.X, Middle.Y);
			if (Here != Current)
			{
				Here->Roads.Add(FIslandRoadPiece{ RoadIndex, Index, Index + 1 });
				Current = Here;
			}
			else
			{
				Here->Roads.Last().Last = Index + 1;
			}
		}
	}
	for (int32 Index = 0; Index < SurfaceTiles.Num(); ++Index)
	{
		Tiles[SurfaceTiles[Index]].Surface = Index;
	}
	for (int32 Index = 0; Index < Buildings.Num(); ++Index)
	{
		At(Buildings[Index].X, Buildings[Index].Y).Buildings.Add(Index);
	}
	for (int32 Index = 0; Index < Trees.Num(); ++Index)
	{
		At(Trees[Index].X, Trees[Index].Y).Trees.Add(Index);
	}
	for (int32 Index = 0; Index < Things.Num(); ++Index)
	{
		At(Things[Index].X, Things[Index].Y).Things.Add(Index);
	}
	for (int32 Index = 0; Index < Blocks.Num(); ++Index)
	{
		At(Blocks[Index].X, Blocks[Index].Y).Blocks.Add(Index);
	}
}

float FIslandData::GroundHeight(double X, double Y) const
{
	const double Column = FMath::Clamp((X + Border) / Cell, 0.0, Size - 1.001);
	const double Row = FMath::Clamp((Y + Border) / Cell, 0.0, Size - 1.001);
	const int32 C = static_cast<int32>(Column);
	const int32 R = static_cast<int32>(Row);
	const float U = static_cast<float>(Column - C);
	const float V = static_cast<float>(Row - R);
	return FMath::Lerp(
		FMath::Lerp(GroundAt(C, R), GroundAt(C + 1, R), U),
		FMath::Lerp(GroundAt(C, R + 1), GroundAt(C + 1, R + 1), U), V);
}

float FIslandData::WaterHeight(double X, double Y) const
{
	const int32 C = FMath::Clamp(FMath::RoundToInt32((X + Border) / Cell), 0, Size - 1);
	const int32 R = FMath::Clamp(FMath::RoundToInt32((Y + Border) / Cell), 0, Size - 1);
	const float Ground0 = GroundHeight(X, Y);
	if (LevelAt(C, R) > NoWater && LevelAt(C, R) > Ground0)
	{
		return LevelAt(C, R);
	}
	return Ground0 < SeaLevel ? SeaLevel : NoWater;
}

bool FIslandData::NearestRoad(double X, double Y, FVector& OutPoint, float& OutYaw) const
{
	const int32 TileX = TileOf(X);
	const int32 TileY = TileOf(Y);
	double Best = TNumericLimits<double>::Max();
	for (int32 Ring = 0; Ring <= 6; ++Ring)
	{
		for (int32 Ty = FMath::Max(TileY - Ring, 0); Ty <= FMath::Min(TileY + Ring, TilesPerSide - 1); ++Ty)
		{
			for (int32 Tx = FMath::Max(TileX - Ring, 0); Tx <= FMath::Min(TileX + Ring, TilesPerSide - 1); ++Tx)
			{
				if (FMath::Max(FMath::Abs(Tx - TileX), FMath::Abs(Ty - TileY)) != Ring)
				{
					continue;
				}
				for (const FIslandRoadPiece& Piece : Tile(Tx, Ty).Roads)
				{
					const FIslandRoad& Road = Roads[Piece.Road];
					if (Road.Kind == EIslandRoad::Motorway || Road.Kind == EIslandRoad::Link || Road.Kind == EIslandRoad::Rail)
					{
						continue;
					}
					for (int32 Index = Piece.First; Index < Piece.Last; ++Index)
					{
						const FVector Point(Road.Points[Index]);
						const double Distance = FMath::Square(Point.X - X) + FMath::Square(Point.Y - Y);
						if (Distance < Best && !Road.Deck[Index])
						{
							Best = Distance;
							OutPoint = Point;
							const FVector3f Way = Road.Points[Index + 1] - Road.Points[Index];
							OutYaw = FMath::Atan2(Way.Y, Way.X);
						}
					}
				}
			}
		}
		// Everything in the next ring is further away than this
		if (Best < FMath::Square(Ring * TileSize()))
		{
			break;
		}
	}
	return Best < TNumericLimits<double>::Max();
}

FString FIslandData::RoadName(double X, double Y) const
{
	double Best = TNumericLimits<double>::Max();
	FString Name;
	for (const FIslandRoadPiece& Piece : Tile(TileOf(X), TileOf(Y)).Roads)
	{
		const FIslandRoad& Road = Roads[Piece.Road];
		for (int32 Index = Piece.First; Index <= Piece.Last && Road.Kind != EIslandRoad::Rail; ++Index)
		{
			// The points are 5 m apart
			const double Distance = FMath::Square(Road.Points[Index].X - X) + FMath::Square(Road.Points[Index].Y - Y);
			if (Distance < Best && Distance < FMath::Square(Road.Width / 2 + 5.0))
			{
				Best = Distance;
				Name = Road.Name;
			}
		}
	}
	return Name;
}
