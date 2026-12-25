// Grand Theft Automechatroniker

#include "PersonRagdoll.h"
#include "PersonModels.h"

#include "Engine/World.h"

namespace
{
	constexpr double RagdollStep = 1.0 / 120.0;
	constexpr double RagdollGravity = -1050.0;
	constexpr int32 RagdollRounds = 7;

	/** How thick the body is around each point (cm), and how heavy it is */
	const double PointRadius[] = { 11.0, 11.0, 9.0, 9.0, 8.0, 7.5, 5.0, 5.0, 4.0, 4.0, 6.5, 6.5, 5.5, 5.5, 4.0, 4.0 };
	const double PointWeight[] = { 6.0, 6.0, 4.0, 4.0, 3.0, 2.2, 1.2, 1.2, 0.8, 0.8, 2.2, 2.2, 1.0, 1.0, 0.5, 0.5 };

	/** Sticks between two points. Stiff: 1 = bone, less = belly and neck */
	struct FRagdollStick
	{
		int32 A;
		int32 B;
		double Stiff;
		/** Only pushes: the two never get nearer than this part of the drawn distance */
		double Least;
	};
	using R = FPersonRagdoll;
	const FRagdollStick Sticks[] = {
		{ R::HipL, R::HipR, 1.0, 0.0 }, { R::ShoulderL, R::ShoulderR, 1.0, 0.0 }, { R::ShoulderL, R::Neck, 1.0, 0.0 }, { R::ShoulderR, R::Neck, 1.0, 0.0 },
		{ R::HipL, R::ShoulderL, 0.45, 0.0 }, { R::HipR, R::ShoulderR, 0.45, 0.0 }, { R::HipL, R::ShoulderR, 0.35, 0.0 }, { R::HipR, R::ShoulderL, 0.35, 0.0 },
		{ R::HipL, R::Neck, 0.35, 0.0 }, { R::HipR, R::Neck, 0.35, 0.0 },
		{ R::Neck, R::HeadTop, 1.0, 0.0 }, { R::HeadTop, R::ShoulderL, 0.5, 0.78 }, { R::HeadTop, R::ShoulderR, 0.5, 0.78 },
		{ R::HipL, R::HeadTop, 0.5, 0.85 }, { R::HipR, R::HeadTop, 0.5, 0.85 },
		{ R::ShoulderL, R::ElbowL, 1.0, 0.0 }, { R::ElbowL, R::WristL, 1.0, 0.0 }, { R::ShoulderR, R::ElbowR, 1.0, 0.0 }, { R::ElbowR, R::WristR, 1.0, 0.0 },
		{ R::HipL, R::KneeL, 1.0, 0.0 }, { R::KneeL, R::AnkleL, 1.0, 0.0 }, { R::HipR, R::KneeR, 1.0, 0.0 }, { R::KneeR, R::AnkleR, 1.0, 0.0 },
		{ R::AnkleL, R::ToeL, 1.0, 0.0 }, { R::AnkleR, R::ToeR, 1.0, 0.0 }, { R::KneeL, R::ToeL, 0.6, 0.86 }, { R::KneeR, R::ToeR, 0.6, 0.86 },
		{ R::ShoulderL, R::WristL, 1.0, 0.34 }, { R::ShoulderR, R::WristR, 1.0, 0.34 }, { R::HipL, R::AnkleL, 1.0, 0.36 }, { R::HipR, R::AnkleR, 1.0, 0.36 },
		{ R::KneeL, R::ShoulderL, 0.6, 0.34 }, { R::KneeR, R::ShoulderR, 0.6, 0.34 }, { R::KneeL, R::KneeR, 1.0, 0.72 }, { R::AnkleL, R::AnkleR, 1.0, 0.5 },
		{ R::KneeL, R::HipR, 0.6, 0.86 }, { R::KneeR, R::HipL, 0.6, 0.86 }, { R::ElbowL, R::ShoulderR, 0.5, 0.62 }, { R::ElbowR, R::ShoulderL, 0.5, 0.62 }
	};

	/** Which bone carries which point, in the order of EPoint. Joints 13 and 14 are the wrists. */
	const int32 PointBone[] = { 7, 10, 3, 5, 2, 2, 4, 6, 4, 6, 8, 11, 9, 12, 9, 12 };

	FVector DrawnPoint(const FPersonModel& Model, int32 Point)
	{
		switch (Point)
		{
		case R::HeadTop: return FVector(Model.Joints[2]) + FVector(1.0, 0.0, 22.0);
		case R::WristL: return FVector(Model.Joints[PersonModels::LeftWrist]);
		case R::WristR: return FVector(Model.Joints[PersonModels::RightWrist]);
		case R::ToeL: return FVector(Model.Joints[9]) + FVector(13.0, 0.0, -5.0);
		case R::ToeR: return FVector(Model.Joints[12]) + FVector(13.0, 0.0, -5.0);
		default: return FVector(Model.Joints[PointBone[Point]]);
		}
	}
}

void FPersonRagdoll::Start(const FPersonModel& Model, float Size, const FQuat* BoneRotation, const FVector* BonePosition, const FVector& Velocity)
{
	Who = &Model;
	Scale = Size;
	for (int32 Point = 0; Point < NumPoints; ++Point)
	{
		const int32 Bone = PointBone[Point];
		Drawn[Point] = DrawnPoint(Model, Point);
		Points[Point] = BonePosition[Bone] + BoneRotation[Bone].RotateVector((Drawn[Point] - FVector(Model.Joints[Bone])) * Scale);
		// Nobody falls like a plank: everything gets a slightly different speed
		const FVector Loose(FMath::FRandRange(-25.0, 25.0), FMath::FRandRange(-25.0, 25.0), FMath::FRandRange(-10.0, 10.0));
		Before[Point] = Points[Point] - (Velocity + Loose) * RagdollStep;
		bFloor[Point] = false;
	}
	StepBehind = 0.0;
	Rest = 0.f;
	Age = 0.f;
	Inside = GetMiddle() + FVector(0.0, 0.0, 6.0);
	Impact = 0.f;
}

double FPersonRagdoll::GetRadius(int32 Point) const
{
	// A belly is in the way of the floor
	return PointRadius[Point] * Scale * (1.0 + (Point <= HeadTop ? 0.6 : 0.3) * Who->Weight);
}

void FPersonRagdoll::Push(const FVector& Place, const FVector& Speed, double Radius)
{
	for (int32 Point = 0; Point < NumPoints; ++Point)
	{
		const double Near = 1.0 - (Points[Point] - Place).Size() / Radius;
		if (Near > 0.0)
		{
			Before[Point] -= Speed * (Near * RagdollStep);
		}
	}
	WakeUp();
}

void FPersonRagdoll::Hold(const FVector& Hips, const FVector& Right, const FVector& Axis, double Height)
{
	// Belly down and head behind him: the left hip is on his right side
	const FVector Half = Right * (0.5 * (Drawn[HipR] - Drawn[HipL]).Size() * Scale);
	if (!bHeld)
	{
		bHeld = true;
		HeldBefore[0] = Points[HipL];
		HeldBefore[1] = Points[HipR];
	}
	HeldHips[0] = Hips + Half;
	HeldHips[1] = Hips - Half;
	HeldAxis = Axis;
	HeldHeight = Height;
	Rest = 0.f;
	Age = 0.f;
}

void FPersonRagdoll::PushAll(const FVector& Speed)
{
	for (FVector& Point : Before)
	{
		Point -= Speed * RagdollStep;
	}
	WakeUp();
}

void FPersonRagdoll::SetSpeed(EPoint Point, const FVector& Speed)
{
	Before[Point] = Points[Point] - Speed * RagdollStep;
	WakeUp();
}

double FPersonRagdoll::GetSpeed() const
{
	return ((Points[HipL] - Before[HipL]) + (Points[Neck] - Before[Neck])).Size() * 0.5 / RagdollStep;
}

float FPersonRagdoll::GetImpact(FVector& OutPlace, FVector& OutNormal) const
{
	OutPlace = ImpactPlace;
	OutNormal = ImpactNormal;
	return Impact;
}

FVector FPersonRagdoll::GetFront() const
{
	const FVector Up = Points[Neck] - GetMiddle();
	const FVector Right = (Points[ShoulderR] - Points[ShoulderL]) + (Points[HipR] - Points[HipL]);
	return FVector::CrossProduct(Right, Up).GetSafeNormal();
}

bool FPersonRagdoll::LiesOnBelly() const
{
	return GetFront().Z < 0.0;
}

void FPersonRagdoll::Update(UWorld* World, float DeltaTime, const AActor* Ignored)
{
	Impact = 0.f;
	if (!Who || !World || IsResting())
	{
		return;
	}
	Age = bHeld ? 0.f : Age + DeltaTime;

	// ---- What is below and in front of every point ----
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(Ragdoll), /*bTraceComplex*/ false, Ignored);
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	for (int32 Point = 0; Point < NumPoints; ++Point)
	{
		const double Radius = GetRadius(Point);
		const FVector Way = (Points[Point] - Before[Point]) * (DeltaTime / RagdollStep);
		FHitResult Hit;
		bFloor[Point] = World->LineTraceSingleByObjectType(Hit, Points[Point] + FVector(0.0, 0.0, 45.0), Points[Point] - FVector(0.0, 0.0, 60.0 + FMath::Max(0.0, -Way.Z)), Objects, TraceParams);
		if (bFloor[Point])
		{
			FloorPlace[Point] = Hit.ImpactPoint;
			FloorNormal[Point] = Hit.ImpactNormal;
		}
		// Seen from the hips, which are never inside a wall: whatever is between them and this point keeps it out
		const FVector Out = Points[Point] + Way - Inside;
		const double Far = Out.Size();
		bWall[Point] = false;
		if (Far > 1.0)
		{
			FHitResult Wall;
			if (World->LineTraceSingleByObjectType(Wall, Inside, Inside + Out * ((Far + Radius + 4.0) / Far), Objects, TraceParams) && Wall.ImpactNormal.Z < 0.6)
			{
				bWall[Point] = true;
				WallPlace[Point] = Wall.ImpactPoint;
				WallNormal[Point] = Wall.ImpactNormal;
			}
		}
	}

	// ---- Small steps of always the same length: falls the same at every frame rate ----
	const FVector Middle = GetMiddle();
	const FVector Head = Points[HeadTop];
	const FVector Hand = Points[WristL];
	StepBehind = FMath::Min(StepBehind + DeltaTime, 0.1);
	const int32 NumSteps = FMath::FloorToInt32(StepBehind / RagdollStep);
	int32 StepsDone = 0;
	while (StepBehind >= RagdollStep)
	{
		StepBehind -= RagdollStep;
		for (int32 Point = 0; Point < NumPoints; ++Point)
		{
			const FVector Speed = (Points[Point] - Before[Point]) * 0.9985;
			Before[Point] = Points[Point];
			Points[Point] += Speed + FVector(0.0, 0.0, RagdollGravity * RagdollStep * RagdollStep);
		}
		for (int32 Round = 0; Round < RagdollRounds; ++Round)
		{
			Solve();
			if (bHeld)
			{
				const double Part = (StepsDone + 1.0) / FMath::Max(1, NumSteps);
				Points[HipL] = FMath::Lerp(HeldBefore[0], HeldHips[0], Part);
				Points[HipR] = FMath::Lerp(HeldBefore[1], HeldHips[1], Part);
				// The head goes to his back, the legs to his chest: turned round while he lifts it up
				const FVector Ahead = FVector::CrossProduct((HeldHips[0] - HeldHips[1]).GetSafeNormal(), FVector(0.0, 0.0, 1.0));
				const FVector Hips = GetMiddle();
				for (const int32 Point : { Neck, KneeL, KneeR })
				{
					const double Way = Point == Neck ? -1.0 : 1.0;
					if (FVector::DotProduct(Points[Point] - Hips, Ahead) * Way < 16.0)
					{
						Points[Point] = FMath::Lerp(Points[Point], Hips + Ahead * (Way * 32.0) - FVector(0.0, 0.0, 14.0), 0.12);
					}
				}
			}
		}
		++StepsDone;
		for (int32 Point = 0; bHeld && Point < NumPoints; ++Point)
		{
			// Around the back and the chest of the one who carries
			FVector Out = Points[Point] - HeldAxis;
			if (Point > HipR && Out.Z < HeldHeight)
			{
				Out.Z = 0.0;
				const double Deep = 19.0 + 0.7 * GetRadius(Point) - Out.Size();
				if (Deep > 0.0)
				{
					Points[Point] += Out.GetSafeNormal() * Deep;
				}
			}
			// Swings less than somebody who falls
			Before[Point] = FMath::Lerp(Before[Point], Points[Point], 0.02);
		}
		for (int32 Point = 0; Point < NumPoints; ++Point)
		{
			if (bWall[Point])
			{
				KeepOut(Point, WallPlace[Point], WallNormal[Point]);
			}
			if (bFloor[Point])
			{
				KeepOut(Point, FloorPlace[Point], FloorNormal[Point]);
			}
		}
	}
	if (bHeld && NumSteps > 0)
	{
		HeldBefore[0] = HeldHips[0];
		HeldBefore[1] = HeldHips[1];
	}
	const double Moved = (GetMiddle() - Middle).Size() + (Points[HeadTop] - Head).Size() + (Points[WristL] - Hand).Size();
	Rest = Moved < 22.0 * DeltaTime ? Rest + DeltaTime : 0.f;

	// The hips may only move on if nothing is in between
	const FVector NewInside = GetMiddle() + FVector(0.0, 0.0, 6.0);
	FHitResult Between;
	if (!World->LineTraceSingleByObjectType(Between, Inside, NewInside, Objects, TraceParams))
	{
		Inside = NewInside;
	}
}

void FPersonRagdoll::KeepOut(int32 Point, const FVector& Place, const FVector& Normal)
{
	const double Deep = GetRadius(Point) - FVector::DotProduct(Points[Point] - Place, Normal);
	if (Deep <= 0.0)
	{
		return;
	}
	FVector Speed = Points[Point] - Before[Point];
	const double Into = FMath::Max(0.0, -FVector::DotProduct(Speed, Normal));
	if (Into / RagdollStep > Impact)
	{
		Impact = static_cast<float>(Into / RagdollStep);
		ImpactPlace = Points[Point] - Normal * GetRadius(Point);
		ImpactNormal = Normal;
	}
	Points[Point] += Normal * Deep;
	// Clothes on asphalt: it slides a bit when it is fast, and stops
	Speed += Normal * Into;
	const double Sliding = Speed.Size();
	const double Grip = 0.018 + 0.10 * Into;
	Before[Point] = Points[Point] - Speed * (Sliding > Grip ? 1.0 - Grip / Sliding : 0.0) * 0.985;
}

void FPersonRagdoll::Solve()
{
	for (const FRagdollStick& Stick : Sticks)
	{
		const double Length = (Drawn[Stick.A] - Drawn[Stick.B]).Size() * Scale;
		const FVector Way = Points[Stick.B] - Points[Stick.A];
		const double Now = FMath::Max(0.01, Way.Size());
		const double Wanted = Stick.Least > 0.0 ? Length * Stick.Least : Length;
		if (Stick.Least > 0.0 && Now >= Wanted)
		{
			continue;
		}
		const double HeavyA = PointWeight[Stick.A];
		const double HeavyB = PointWeight[Stick.B];
		const FVector Fix = Way * ((Now - Wanted) / Now * Stick.Stiff / (HeavyA + HeavyB));
		Points[Stick.A] += Fix * HeavyB;
		Points[Stick.B] -= Fix * HeavyA;
	}

	// Knees only bend to the front, elbows only to the back
	const FVector Front = GetFront();
	auto OneWay = [this](int32 From, int32 Joint, int32 To, const FVector& Way)
	{
		const double Wrong = -FVector::DotProduct(Points[Joint] - (Points[From] + Points[To]) * 0.5, Way);
		if (Wrong > 0.0)
		{
			Points[Joint] += Way * (Wrong * 0.5);
			Points[From] -= Way * (Wrong * 0.12);
			Points[To] -= Way * (Wrong * 0.38);
		}
	};
	OneWay(HipL, KneeL, AnkleL, Front);
	OneWay(HipR, KneeR, AnkleR, Front);
	OneWay(ShoulderL, ElbowL, WristL, -Front);
	OneWay(ShoulderR, ElbowR, WristR, -Front);
}

FQuat FPersonRagdoll::GetFrame(bool bChest, const FVector* From) const
{
	const FVector Hips = (From[HipL] + From[HipR]) * 0.5;
	const FVector Up = From[Neck] - Hips;
	const FVector Right = bChest ? From[ShoulderR] - From[ShoulderL] : From[HipR] - From[HipL];
	return FRotationMatrix::MakeFromZX(Up, FVector::CrossProduct(Right, Up)).ToQuat();
}

void FPersonRagdoll::GetBones(FQuat* BoneRotation, FVector* BonePosition) const
{
	const auto Aim = [this](const FQuat& Parent, int32 From, int32 To)
	{
		return FQuat::FindBetweenNormals(Parent.RotateVector(Drawn[To] - Drawn[From]).GetSafeNormal(), (Points[To] - Points[From]).GetSafeNormal()) * Parent;
	};
	const FQuat Pelvis = GetFrame(false, Points) * GetFrame(false, Drawn).Inverse();
	const FQuat Chest = GetFrame(true, Points) * GetFrame(true, Drawn).Inverse();
	BoneRotation[0] = Pelvis;
	BoneRotation[1] = Chest;
	BoneRotation[2] = Aim(Chest, Neck, HeadTop);
	BoneRotation[3] = Aim(Chest, ShoulderL, ElbowL);
	BoneRotation[4] = Aim(BoneRotation[3], ElbowL, WristL);
	BoneRotation[5] = Aim(Chest, ShoulderR, ElbowR);
	BoneRotation[6] = Aim(BoneRotation[5], ElbowR, WristR);
	BoneRotation[7] = Aim(Pelvis, HipL, KneeL);
	BoneRotation[8] = Aim(BoneRotation[7], KneeL, AnkleL);
	BoneRotation[9] = Aim(BoneRotation[8], AnkleL, ToeL);
	BoneRotation[10] = Aim(Pelvis, HipR, KneeR);
	BoneRotation[11] = Aim(BoneRotation[10], KneeR, AnkleR);
	BoneRotation[12] = Aim(BoneRotation[11], AnkleR, ToeR);

	const FVector DrawnHips = (Drawn[HipL] + Drawn[HipR]) * 0.5;
	BonePosition[0] = GetMiddle() + Pelvis.RotateVector((FVector(Who->Joints[0]) - DrawnHips) * Scale);
	const FVector DrawnNeck = Drawn[Neck];
	BonePosition[1] = Points[Neck] + Chest.RotateVector((FVector(Who->Joints[1]) - DrawnNeck) * Scale);
	BonePosition[2] = Points[Neck];
	const int32 Places[] = { ShoulderL, ElbowL, ShoulderR, ElbowR, HipL, KneeL, AnkleL, HipR, KneeR, AnkleR };
	for (int32 Bone = 3; Bone < FHasanPose::NumBones; ++Bone)
	{
		BonePosition[Bone] = Points[Places[Bone - 3]];
	}
}
