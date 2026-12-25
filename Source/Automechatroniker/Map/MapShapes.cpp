// Grand Theft Automechatroniker

#include "MapShapes.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "RenderUtils.h"

void FMapShapes::Add(TConstArrayView<FCorner> Corners, const FLinearColor& Color)
{
	using FCorners = TArray<FCorner, TInlineAllocator<12>>;
	FCorners Shape(Corners);

	// Cut off what sticks out, one side of the box after the other
	for (const int32 Axis : { 0, 1 })
	{
		for (const double Sign : { 1.0, -1.0 })
		{
			const double Border = Sign > 0.0 ? Box.Min[Axis] : -Box.Max[Axis];
			const auto Inside = [&](const FCorner& Corner) { return Corner.Place[Axis] * Sign - Border; };
			int32 NumOutside = 0;
			for (const FCorner& Corner : Shape)
			{
				NumOutside += Inside(Corner) < 0.0 ? 1 : 0;
			}
			if (NumOutside == Shape.Num())
			{
				return;
			}
			if (NumOutside == 0)
			{
				continue;
			}
			FCorners Rest;
			for (int32 Index = 0; Index < Shape.Num(); ++Index)
			{
				const FCorner& A = Shape[Index];
				const FCorner& B = Shape[(Index + 1) % Shape.Num()];
				const double InA = Inside(A), InB = Inside(B);
				if (InA >= 0.0)
				{
					Rest.Add(A);
				}
				if ((InA >= 0.0) != (InB >= 0.0))
				{
					const double Share = InA / (InA - InB);
					Rest.Add(FCorner{ FMath::Lerp(A.Place, B.Place, Share), FMath::Lerp(A.Alpha, B.Alpha, static_cast<float>(Share)) });
				}
			}
			Shape = MoveTemp(Rest);
		}
	}

	const auto Tint = [&Color](const FCorner& Corner) { return FLinearColor(Color.R, Color.G, Color.B, Color.A * Corner.Alpha); };
	for (int32 Index = 2; Index < Shape.Num(); ++Index)
	{
		FCanvasUVTri& Triangle = Triangles.AddDefaulted_GetRef();
		Triangle.V0_Pos = Shape[0].Place;
		Triangle.V1_Pos = Shape[Index - 1].Place;
		Triangle.V2_Pos = Shape[Index].Place;
		Triangle.V0_Color = Tint(Shape[0]);
		Triangle.V1_Color = Tint(Shape[Index - 1]);
		Triangle.V2_Color = Tint(Shape[Index]);
	}
}

void FMapShapes::Line(TConstArrayView<FVector2D> Points, float Width, const FLinearColor& Color)
{
	if (Points.Num() < 2)
	{
		return;
	}
	const double Core = FMath::Max(Width * 0.5 - 0.5, 0.0);
	const double Outside = Core + 1.0;
	const FLinearColor Tint(Color.R, Color.G, Color.B, Color.A * FMath::Min(Width, 1.f));

	// Beside the box? The corners of a sharp bend reach out a bit further
	const FBox2D Near = Box.ExpandBy(Outside * 1.7);
	const auto IsBeside = [&Near](const FVector2D& A, const FVector2D& B)
	{
		return FMath::Max(A.X, B.X) < Near.Min.X || FMath::Min(A.X, B.X) > Near.Max.X || FMath::Max(A.Y, B.Y) < Near.Min.Y || FMath::Min(A.Y, B.Y) > Near.Max.Y;
	};

	const auto Way = [&Points](int32 Index) { return (Points[Index + 1] - Points[Index]).GetSafeNormal(); };
	// Neighbours share their corners, so that there are no gaps in curves
	const auto Side = [&](int32 Index)
	{
		const FVector2D Before = Way(FMath::Max(Index - 1, 0));
		const FVector2D After = Way(FMath::Min(Index, Points.Num() - 2));
		const FVector2D Middle = (Before + After).GetSafeNormal();
		return FVector2D(-Middle.Y, Middle.X) / FMath::Max(FVector2D::DotProduct(Middle, After), 0.6);
	};
	FVector2D SideA = Side(0);
	for (int32 Index = 0; Index + 1 < Points.Num(); ++Index)
	{
		const FVector2D& A = Points[Index];
		const FVector2D& B = Points[Index + 1];
		const FVector2D SideB = Side(Index + 1);
		if (IsBeside(A, B))
		{
			SideA = SideB;
			continue;
		}
		if (Core > 0.0)
		{
			Add({ { A + SideA * Core, 1.f }, { B + SideB * Core, 1.f }, { B - SideB * Core, 1.f }, { A - SideA * Core, 1.f } }, Tint);
		}
		for (const double Sign : { 1.0, -1.0 })
		{
			Add({ { A + SideA * (Core * Sign), 1.f }, { B + SideB * (Core * Sign), 1.f }, { B + SideB * (Outside * Sign), 0.f }, { A + SideA * (Outside * Sign), 0.f } }, Tint);
		}
		SideA = SideB;
	}
	if (Width > 2.f)
	{
		Disc(Points[0], Width * 0.5f, Color);
		Disc(Points.Last(), Width * 0.5f, Color);
	}
}

void FMapShapes::Polygon(TConstArrayView<FVector2D> Corners, const FLinearColor& Color)
{
	const int32 Num = Corners.Num();
	double Area = 0.0;
	for (int32 Index = 0; Index < Num; ++Index)
	{
		Area += FVector2D::CrossProduct(Corners[Index], Corners[(Index + 1) % Num]);
	}
	if (Num < 3 || FMath::Abs(Area) < 0.1)
	{
		return;
	}
	const double Turn = Area > 0.0 ? 1.0 : -1.0;
	const auto Normal = [&](int32 Index)
	{
		const FVector2D Way = (Corners[(Index + 1) % Num] - Corners[Index % Num]).GetSafeNormal();
		return FVector2D(Way.Y, -Way.X) * Turn;
	};
	TArray<FVector2D, TInlineAllocator<16>> Outer;
	for (int32 Index = 0; Index < Num; ++Index)
	{
		const FVector2D Before = Normal(Index + Num - 1), After = Normal(Index);
		Outer.Add(Corners[Index] + (Before + After) / FMath::Max(1.0 + FVector2D::DotProduct(Before, After), 0.5));
	}
	for (int32 Index = 2; Index < Num; ++Index)
	{
		Add({ { Corners[0], 1.f }, { Corners[Index - 1], 1.f }, { Corners[Index], 1.f } }, Color);
	}
	for (int32 Index = 0; Index < Num; ++Index)
	{
		const int32 Next = (Index + 1) % Num;
		Add({ { Corners[Index], 1.f }, { Corners[Next], 1.f }, { Outer[Next], 0.f }, { Outer[Index], 0.f } }, Color);
	}
}

void FMapShapes::Disc(const FVector2D& Middle, float Radius, const FLinearColor& Color)
{
	if (Middle.X + Radius < Box.Min.X || Middle.X - Radius > Box.Max.X || Middle.Y + Radius < Box.Min.Y || Middle.Y - Radius > Box.Max.Y)
	{
		return;
	}
	TArray<FVector2D, TInlineAllocator<16>> Corners;
	const int32 Num = Radius > 40.f ? 56 : Radius > 7.f ? 16 : Radius > 3.f ? 10 : 6;
	for (int32 Index = 0; Index < Num; ++Index)
	{
		const double Angle = UE_DOUBLE_TWO_PI * Index / Num;
		Corners.Add(Middle + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * FMath::Max(Radius - 0.5, 0.5));
	}
	Polygon(Corners, Color);
}

void FMapShapes::Draw(UCanvas& Canvas)
{
	if (Triangles.Num() > 0)
	{
		FCanvasTriangleItem Item(Triangles[0], GWhiteTexture);
		Item.TriangleList = MoveTemp(Triangles);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas.DrawItem(Item);
		Triangles.Reset();
	}
}
