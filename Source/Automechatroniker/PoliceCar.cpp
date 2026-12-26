// Grand Theft Automechatroniker

#include "PoliceCar.h"
#include "AutoMaterials.h"
#include "AutoModel.h"
#include "CarDamage.h"
#include "CitizenBodyComponent.h"
#include "GunSounds.h"
#include "HasanCar.h"
#include "PersonModels.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
	/** The bright stripe along the side, and a thin one below it (cm above the road) */
	constexpr double StripeLow = 66.0;
	constexpr double StripeHigh = 78.0;
	constexpr double ThinLow = 61.0;
	constexpr double ThinHigh = 63.5;
	const FLinearColor StripeColors[2] = { FLinearColor(0.95f, 0.22f, 0.02f), FLinearColor(0.01f, 0.025f, 0.12f) };
	const FLinearColor BarBlue(0.01f, 0.06f, 0.55f);
	/** The colours of these parts in Tools/Blender/car.py */
	constexpr uint32 FenderColor = 0x77797c;
	constexpr uint32 RustColor = 0x7a4426;
	/** The legs of the spoiler and the handle of the tailgate */
	constexpr uint32 SpoilerLegColor = 0x24252a;
	/** Two short flashes on one side, then two on the other one */
	constexpr float BlinkRound = 0.8f;
	/** Seats, measured from the middle of the car like AHasanCar::SeatOffset: driver, front passenger, and the back */
	const FVector2D CrewSeats[] = { FVector2D(-22.0, -36.0), FVector2D(-22.0, 36.0), FVector2D(-96.0, -34.0), FVector2D(-96.0, 34.0) };
	constexpr double CrewSeatBottom = -35.0;

	/** Letters as strokes on a field of 2 x 4, from the lower left corner */
	struct FStroke
	{
		float FromX, FromZ, ToX, ToZ;
	};
	const FStroke PoliceLetters[] = {
		{ 0, 0, 0, 4 }, { 0, 4, 2, 4 }, { 2, 4, 2, 2 }, { 2, 2, 0, 2 },
		{ 3, 0, 3, 4 }, { 3, 4, 5, 4 }, { 5, 4, 5, 0 }, { 5, 0, 3, 0 },
		{ 6, 4, 6, 0 }, { 6, 0, 8, 0 },
		{ 9, 0, 9, 4 },
		{ 10, 4, 12, 4 }, { 12, 4, 10, 0 }, { 10, 0, 12, 0 },
		{ 15, 4, 13, 4 }, { 13, 4, 13, 0 }, { 13, 0, 15, 0 }, { 13, 2, 14.6f, 2 },
		{ 16, 0, 16, 4 }
	};
	constexpr double LettersWide = 16.0;
	/** Between the rubber strip and the sill (cm above the road) */
	constexpr double LettersLow = 31.0;

	struct FClipCorner
	{
		FVector Place;
		double Weights[3];
	};

	/** Cuts away what lies below (or above) a height. */
	void ClipAt(TArray<FClipCorner>& Shape, double Height, bool bKeepAbove)
	{
		TArray<FClipCorner> Result;
		for (int32 Index = 0; Index < Shape.Num(); ++Index)
		{
			const FClipCorner& A = Shape[Index];
			const FClipCorner& B = Shape[(Index + 1) % Shape.Num()];
			const double InA = bKeepAbove ? A.Place.Z - Height : Height - A.Place.Z;
			const double InB = bKeepAbove ? B.Place.Z - Height : Height - B.Place.Z;
			if (InA >= 0.0)
			{
				Result.Add(A);
			}
			if ((InA > 0.0 && InB < 0.0) || (InA < 0.0 && InB > 0.0))
			{
				const double Part = InA / (InA - InB);
				FClipCorner Between;
				Between.Place = FMath::Lerp(A.Place, B.Place, Part);
				for (int32 Corner = 0; Corner < 3; ++Corner)
				{
					Between.Weights[Corner] = FMath::Lerp(A.Weights[Corner], B.Weights[Corner], Part);
				}
				Result.Add(Between);
			}
		}
		Shape = Result;
	}

	void AddBarBox(TArray<FVector>& Points, TArray<FVector>& Normals, TArray<int32>& Triangles, const FVector& Middle, const FVector& Half)
	{
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			for (const double Way : { -1.0, 1.0 })
			{
				FVector Out = FVector::ZeroVector;
				Out[Axis] = Way;
				FVector Right = FVector::ZeroVector;
				Right[(Axis + 1) % 3] = 1.0;
				const FVector Up = FVector::CrossProduct(Out, Right);
				const int32 First = Points.Num();
				for (const FVector2D& Corner : { FVector2D(-1.0, -1.0), FVector2D(1.0, -1.0), FVector2D(1.0, 1.0), FVector2D(-1.0, 1.0) })
				{
					Points.Add(Middle + (Out + Right * Corner.X + Up * Corner.Y) * Half);
					Normals.Add(Out);
				}
				for (const int32 Corner : { 0, 2, 1, 0, 3, 2 })
				{
					Triangles.Add(First + Corner);
				}
			}
		}
	}
}

AHasanCar* UPoliceCarComponent::Make(UWorld* World, const FVector& Place, const FRotator& Turn, EPoliceUnit NewUnit)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AHasanCar* Car = World->SpawnActor<AHasanCar>(AHasanCar::StaticClass(), Place, Turn, Params);
	if (Car)
	{
		UPoliceCarComponent* Police = NewObject<UPoliceCarComponent>(Car);
		Police->Unit = NewUnit;
		Police->RegisterComponent();
		Police->Dress();
		Car->PoliceKit = Police;
	}
	return Car;
}

UPoliceCarComponent* UPoliceCarComponent::Of(const AHasanCar* Car)
{
	return Car ? Car->PoliceKit.Get() : nullptr;
}

void UPoliceCarComponent::Dress()
{
	AHasanCar* Car = CastChecked<AHasanCar>(GetOwner());
	Dice.Initialize(static_cast<int32>(Car->GetUniqueID()));
	Loop.At = Dice.FRandRange(0.f, 50000.f);
	const FLinearColor Coat = Unit == EPoliceUnit::Special ? FLinearColor(0.012f, 0.014f, 0.017f) : Unit == EPoliceUnit::Army ? FLinearColor(0.072f, 0.084f, 0.037f) : FLinearColor(0.72f, 0.73f, 0.72f);
	Car->SetBodyColor(Coat);

	// The state pays for a fender in the right colour, and for new sheet metal instead of rust
	const FAutoModel& Model = AutoModels::CarBody();
	for (int32 Section = 0; Section < Model.NumSections; ++Section)
	{
		if (Model.Sections[Section].Color == FenderColor)
		{
			AutoModels::Paint(Car->BodyMesh, Section, Coat);
		}
		else if (Model.Sections[Section].Color == RustColor)
		{
			Car->BodyMesh->SetMeshSectionVisible(Section, false);
		}
	}

	// No spoiler: only its wing is painted on the tailgate
	const FAutoModel& Hatch = AutoModels::CarHatch();
	for (int32 Section = 0; Section < Hatch.NumSections; ++Section)
	{
		if (Section == Hatch.PaintSection || Hatch.Sections[Section].Color == SpoilerLegColor)
		{
			Car->HatchMesh->SetMeshSectionVisible(Section, false);
		}
	}

	if (Unit == EPoliceUnit::Patrol)
	{
		for (const double Side : { -1.0, 1.0 })
		{
			AddLivery(Car->BodyMesh, AutoModels::CarBody().PaintSection, Side, HasanCarShape::GroundHeight, false);
		}
		for (int32 Door = 0; Door < 2; ++Door)
		{
			AddLivery(Car->DoorMeshes[Door], AutoModels::CarDoor(Door).PaintSection, Door == 0 ? -1.0 : 1.0, 0.0, true);
		}
	}
	MakeBar();
}

void UPoliceCarComponent::AddLivery(UProceduralMeshComponent* Source, int32 Section, double Side, double Low, bool bDoor)
{
	const FProcMeshSection* From = Source->GetProcMeshSection(Section);
	if (!From)
	{
		return;
	}
	FLiveryPart Part;
	Part.Source = Source;
	Part.SourceSection = Section;
	Part.Side = Side;
	const TArray<FProcMeshVertex>& Vertices = From->ProcVertexBuffer;
	const TArray<uint32>& Indices = From->ProcIndexBuffer;

	const auto AddShape = [&Part](int32 Color, const TArray<FClipCorner>& Shape, const int32* Corners)
	{
		const int32 First = Part.Points[Color].Num();
		for (const FClipCorner& Corner : Shape)
		{
			FLiveryPoint Point;
			for (int32 Index = 0; Index < 3; ++Index)
			{
				Point.Corners[Index] = Corners[Index];
				Point.Weights[Index] = static_cast<float>(Corner.Weights[Index]);
			}
			Part.Points[Color].Add(Point);
		}
		for (int32 Index = 2; Index < Shape.Num(); ++Index)
		{
			// Seen from outside, whichever way round the sheet metal was drawn
			const FVector Face = FVector::CrossProduct(Shape[Index - 1].Place - Shape[0].Place, Shape[Index].Place - Shape[0].Place);
			const bool bTurned = Face.Y * Part.Side > 0.0;
			Part.Triangles[Color].Add(First);
			Part.Triangles[Color].Add(First + (bTurned ? Index : Index - 1));
			Part.Triangles[Color].Add(First + (bTurned ? Index - 1 : Index));
		}
	};

	// ---- Which triangles are the outside of this side? ----
	TArray<int32> Outside;
	FBox Frame(ForceInit);
	for (int32 Index = 0; Index + 2 < Indices.Num(); Index += 3)
	{
		const FVector& A = Vertices[Indices[Index]].Position;
		const FVector& B = Vertices[Indices[Index + 1]].Position;
		const FVector& C = Vertices[Indices[Index + 2]].Position;
		const FVector Normal = FVector::CrossProduct(C - A, B - A).GetSafeNormal();
		if (Normal.Y * Side > 0.7 && (bDoor || A.Y * Side > 60.0))
		{
			Outside.Add(Index);
			Frame += A;
			Frame += B;
			Frame += C;
		}
	}
	for (const int32 Index : Outside)
	{
		const int32 Corners[3] = { static_cast<int32>(Indices[Index]), static_cast<int32>(Indices[Index + 1]), static_cast<int32>(Indices[Index + 2]) };
		for (int32 Color = 0; Color < 2; ++Color)
		{
			TArray<FClipCorner> Shape;
			for (int32 Corner = 0; Corner < 3; ++Corner)
			{
				FClipCorner& New = Shape.AddDefaulted_GetRef();
				New.Place = Vertices[Corners[Corner]].Position;
				New.Weights[0] = New.Weights[1] = New.Weights[2] = 0.0;
				New.Weights[Corner] = 1.0;
			}
			ClipAt(Shape, Low + (Color == 0 ? StripeLow : ThinLow), true);
			ClipAt(Shape, Low + (Color == 0 ? StripeHigh : ThinHigh), false);
			if (Shape.Num() >= 3)
			{
				AddShape(Color, Shape, Corners);
			}
		}
	}

	// ---- The word on the doors ----
	if (bDoor && Outside.Num() > 0)
	{
		constexpr double Letter = 3.5;
		const double Middle = 0.5 * (Frame.Min.X + Frame.Max.X);
		// Read from outside: on the left side of the car the text goes to the back
		const double Way = Side < 0.0 ? -1.0 : 1.0;
		const auto OnDoor = [&](const FVector2D& Place, FLiveryPoint& Out)
		{
			for (const int32 Index : Outside)
			{
				const FVector& A = Vertices[Indices[Index]].Position;
				const FVector& B = Vertices[Indices[Index + 1]].Position;
				const FVector& C = Vertices[Indices[Index + 2]].Position;
				const double Whole = (B.X - A.X) * (C.Z - A.Z) - (C.X - A.X) * (B.Z - A.Z);
				if (FMath::Abs(Whole) < 0.001)
				{
					continue;
				}
				const double U = ((Place.X - A.X) * (C.Z - A.Z) - (C.X - A.X) * (Place.Y - A.Z)) / Whole;
				const double V = ((B.X - A.X) * (Place.Y - A.Z) - (Place.X - A.X) * (B.Z - A.Z)) / Whole;
				if (U > -0.01 && V > -0.01 && U + V < 1.01)
				{
					Out.Corners[0] = static_cast<int32>(Indices[Index]);
					Out.Corners[1] = static_cast<int32>(Indices[Index + 1]);
					Out.Corners[2] = static_cast<int32>(Indices[Index + 2]);
					Out.Weights[0] = static_cast<float>(1.0 - U - V);
					Out.Weights[1] = static_cast<float>(U);
					Out.Weights[2] = static_cast<float>(V);
					return true;
				}
			}
			return false;
		};
		for (const FStroke& Stroke : PoliceLetters)
		{
			const FVector2D From2D(Middle + Way * (Stroke.FromX - 0.5 * LettersWide) * Letter, Low + LettersLow + Stroke.FromZ * Letter);
			const FVector2D To2D(Middle + Way * (Stroke.ToX - 0.5 * LettersWide) * Letter, Low + LettersLow + Stroke.ToZ * Letter);
			const FVector2D Along = (To2D - From2D).GetSafeNormal() * 0.9;
			const FVector2D Across(-Along.Y, Along.X);
			const int32 First = Part.Points[1].Num();
			FLiveryPoint Corners[4];
			if (OnDoor(From2D - Along - Across, Corners[0]) && OnDoor(To2D + Along - Across, Corners[1])
				&& OnDoor(To2D + Along + Across, Corners[2]) && OnDoor(From2D - Along + Across, Corners[3]))
			{
				Part.Points[1].Append(Corners, 4);
				// Along X and Z this goes round to the left; seen from the left side of the car it is the other way
				const bool bTurned = Side > 0.0;
				for (const int32 Corner : { 0, 1, 2, 0, 2, 3 })
				{
					const int32 Turned = Corner == 0 ? 0 : 4 - Corner;
					Part.Triangles[1].Add(First + (bTurned ? Turned : Corner));
				}
			}
		}
	}

	Part.Mesh = NewObject<UProceduralMeshComponent>(GetOwner());
	Part.Mesh->SetupAttachment(Source);
	Part.Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part.Mesh->SetCastShadow(false);
	Part.Mesh->RegisterComponent();
	LiveryMeshes.Add(Part.Mesh);
	for (int32 Color = 0; Color < 2; ++Color)
	{
		TArray<FVector> Flat;
		Flat.Init(FVector::ZeroVector, Part.Points[Color].Num());
		if (Flat.Num() == 0)
		{
			continue;
		}
		Part.Mesh->CreateMeshSection(Color, Flat, Part.Triangles[Color], Flat, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), false);
		AutoModels::Paint(Part.Mesh, Color, StripeColors[Color]);
	}
	Refresh(Part);
	Parts.Add(Part);
}

void UPoliceCarComponent::Refresh(FLiveryPart& Part)
{
	const FProcMeshSection* From = Part.Source->GetProcMeshSection(Part.SourceSection);
	if (!From)
	{
		return;
	}
	for (int32 Color = 0; Color < 2; ++Color)
	{
		const int32 Num = Part.Points[Color].Num();
		if (Num == 0)
		{
			continue;
		}
		TArray<FVector> Places;
		TArray<FVector> Normals;
		Places.Reserve(Num);
		Normals.Reserve(Num);
		for (const FLiveryPoint& Point : Part.Points[Color])
		{
			const FVector A = From->ProcVertexBuffer[Point.Corners[0]].Position;
			const FVector B = From->ProcVertexBuffer[Point.Corners[1]].Position;
			const FVector C = From->ProcVertexBuffer[Point.Corners[2]].Position;
			FVector Out = FVector::CrossProduct(B - A, C - A).GetSafeNormal();
			Out = Out.Y * Part.Side < 0.0 ? -Out : Out;
			Places.Add(A * Point.Weights[0] + B * Point.Weights[1] + C * Point.Weights[2] + Out * (Color == 0 ? 0.35 : 0.8));
			Normals.Add(Out);
		}
		Part.Mesh->UpdateMeshSection(Color, Places, Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>());
	}
}

void UPoliceCarComponent::MakeBar()
{
	AHasanCar* Car = CastChecked<AHasanCar>(GetOwner());
	// On top of the roof, wherever that is
	TArray<FVector> Points;
	TArray<FVector> Normals;
	AutoModels::ReadSection(AutoModels::CarBody(), AutoModels::CarBody().PaintSection, Points, Normals);
	double Top = 0.0;
	for (const FVector& Point : Points)
	{
		Top = FMath::Max(Top, Point.Z);
	}
	BarPlace = FVector(-32.0, 0.0, Top + 1.0);

	Bar = NewObject<UProceduralMeshComponent>(Car);
	Bar->SetupAttachment(Car->BodyMesh);
	Bar->SetRelativeLocation(BarPlace);
	Bar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bar->RegisterComponent();
	for (int32 Section = 0; Section < 3; ++Section)
	{
		TArray<FVector> Corners;
		TArray<FVector> Outs;
		TArray<int32> Triangles;
		if (Section == 0)
		{
			AddBarBox(Corners, Outs, Triangles, FVector(0.0, 0.0, 1.5), FVector(9.0, 52.0, 1.5));
			AddBarBox(Corners, Outs, Triangles, FVector(0.0, 0.0, 6.0), FVector(8.5, 10.0, 4.5));
		}
		else
		{
			AddBarBox(Corners, Outs, Triangles, FVector(0.0, Section == 1 ? -31.0 : 31.0, 7.0), FVector(9.0, 20.0, 5.0));
		}
		Bar->CreateMeshSection(Section, Corners, Triangles, Outs, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), false);
		AutoModels::Paint(Bar, Section, Section == 0 ? FLinearColor(0.02f, 0.02f, 0.022f) : BarBlue);
	}

	// ---- Shine: one flat glow per lamp, always turned to the camera ----
	UMaterialInterface* Puff = AutoMaterials::SoftPuff();
	for (const double Side : { -31.0, 31.0 })
	{
		UProceduralMeshComponent* Shine = NewObject<UProceduralMeshComponent>(Car);
		Shine->SetupAttachment(Bar);
		Shine->SetRelativeLocation(FVector(0.0, Side, 8.0));
		Shine->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shine->SetCastShadow(false);
		Shine->RegisterComponent();
		TArray<FVector> Corners;
		TArray<FVector> Outs;
		TArray<FVector2D> UVs;
		for (const FVector2D& Corner : { FVector2D(-1.0, -1.0), FVector2D(1.0, -1.0), FVector2D(1.0, 1.0), FVector2D(-1.0, 1.0) })
		{
			Corners.Add(FVector(14.0, Corner.X * 48.0, Corner.Y * 48.0));
			Outs.Add(FVector(1.0, 0.0, 0.0));
			UVs.Add((Corner + FVector2D(1.0, 1.0)) * 0.5);
		}
		Shine->CreateMeshSection(0, Corners, { 0, 1, 2, 0, 2, 3 }, Outs, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
		if (UMaterialInstanceDynamic* Material = Puff ? UMaterialInstanceDynamic::Create(Puff, this) : nullptr)
		{
			Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.35f, 1.6f, 14.f, 0.75f));
			Material->SetScalarParameterValue(TEXT("Soft"), 4.f);
			Shine->SetMaterial(0, Material);
		}
		Shine->SetVisibility(false);
		Shines.Add(Shine);
	}
	Glow = NewObject<UPointLightComponent>(Car);
	Glow->SetupAttachment(Bar);
	Glow->SetRelativeLocation(FVector(0.0, 0.0, 45.0));
	Glow->SetLightColor(FLinearColor(0.12f, 0.3f, 1.f));
	Glow->SetAttenuationRadius(1500.f);
	Glow->SetCastShadows(false);
	Glow->SetIntensity(0.f);
	Glow->RegisterComponent();
}

void UPoliceCarComponent::SetAlarm(bool bNewLights, bool bNewSiren)
{
	bLights = bNewLights;
	bSiren = bNewSiren;
}

void UPoliceCarComponent::SetCrew(int32 Num)
{
	AHasanCar* Car = CastChecked<AHasanCar>(GetOwner());
	Num = FMath::Clamp(Num, 0, static_cast<int32>(UE_ARRAY_COUNT(CrewSeats)));
	while (Crew.Num() > Num)
	{
		Crew.Last()->DestroyComponent();
		Crew.RemoveAt(Crew.Num() - 1);
	}
	while (Crew.Num() < Num)
	{
		const int32 Seat = Crew.Num();
		UCitizenBodyComponent* Body = NewObject<UCitizenBodyComponent>(Car);
		Body->SetupAttachment(Car->Chassis);
		Body->SetRelativeLocation(FVector(CrewSeats[Seat].X, CrewSeats[Seat].Y, CrewSeatBottom));
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Body->SetGenerateOverlapEvents(false);
		Body->PrimaryComponentTick.TickInterval = 0.1f; // sits still
		Body->RegisterComponent();
		const int32 Kind = Unit == EPoliceUnit::Special ? PersonModels::Special : Unit == EPoliceUnit::Army ? PersonModels::Soldier : (Car->GetUniqueID() + Seat) % 2 == 0 ? PersonModels::Police : PersonModels::Policewoman;
		Body->SetPerson(Kind, (Car->GetUniqueID() / 2 + Seat) % PersonModels::Get(Kind).NumLooks, 0.94f);
		Body->Acting.SetAct(EPersonAct::Sit);
		Crew.Add(Body);
	}
}

void UPoliceCarComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	const AHasanCar* Car = CastChecked<AHasanCar>(GetOwner());
	if (Car->IsWrecked())
	{
		SetAlarm(false, false);
		SetCrew(0);
	}
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Blink(DeltaTime);
	const float Damage = Car->Damage->GetAmount();
	if (Damage != LastDamage)
	{
		LastDamage = Damage;
		for (FLiveryPart& Part : Parts)
		{
			Refresh(Part);
		}
	}
}

void UPoliceCarComponent::Blink(float DeltaSeconds)
{
	BlinkTime = bLights ? BlinkTime + DeltaSeconds : 0.f;
	int32 Lamp = -1;
	if (bLights)
	{
		const float Part = FMath::Fmod(BlinkTime, BlinkRound) / BlinkRound;
		const float InHalf = FMath::Fmod(Part, 0.5f) * 2.f;
		const bool bOn = InHalf < 0.28f || (InHalf > 0.42f && InHalf < 0.7f);
		Lamp = bOn ? (Part < 0.5f ? 0 : 1) : -1;
	}
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	for (int32 Index = 0; Index < Shines.Num(); ++Index)
	{
		if (Lamp == Index && Player && Player->PlayerCameraManager)
		{
			const FVector ToEye = Player->PlayerCameraManager->GetCameraLocation() - Shines[Index]->GetComponentLocation();
			Shines[Index]->SetWorldRotation(ToEye.Rotation());
		}
	}
	if (Lamp == ShownLamp)
	{
		return;
	}
	ShownLamp = Lamp;
	for (int32 Index = 0; Index < Shines.Num(); ++Index)
	{
		Shines[Index]->SetVisibility(Lamp == Index);
		AutoModels::Paint(Bar, Index + 1, Lamp == Index ? FLinearColor(0.1f, 0.5f, 1.f) : BarBlue);
	}
	Glow->SetIntensity(Lamp >= 0 ? 9000.f : 0.f);
	Glow->SetRelativeLocation(FVector(0.0, Lamp == 1 ? 40.0 : -40.0, 45.0));
}

bool UPoliceCarComponent::HasSound() const
{
	return bSiren || Loop.Loud > 0.002f;
}

void UPoliceCarComponent::MakeSound(TArray<uint8>& Bytes, int32 NumSamples, float Volume)
{
	static const TArray<uint8> Samples = GunSounds::ReadRecording(TEXT("Siren"));
	Bytes.Reserve(Bytes.Num() + NumSamples * 2);
	for (int32 Index = 0; Index < NumSamples; ++Index)
	{
		const float Level = Loop.Next(Samples, 1.f, bSiren ? 1.f : 0.f, Dice) * 0.6f * Volume * Volume;
		const int16 Sample = static_cast<int16>(FMath::Clamp(Level, -1.f, 1.f) * 32000.f);
		Bytes.Add(static_cast<uint8>(Sample & 0xff));
		Bytes.Add(static_cast<uint8>((Sample >> 8) & 0xff));
	}
}
