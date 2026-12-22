// Grand Theft Automechatroniker

#include "AutoPlayerSettings.h"

#include "Engine/Engine.h"

namespace
{
	constexpr int32 NumDistances = 4;

	const FCameraDistance OnFootDistances[NumDistances] = {
		{ TEXT("near"), 260.f, 60.f },
		{ TEXT("normal"), 380.f, 70.f },
		{ TEXT("far"), 560.f, 90.f },
		{ TEXT("very far"), 800.f, 120.f }
	};

	const FCameraDistance InCarDistances[NumDistances] = {
		{ TEXT("near"), 500.f, 125.f },
		{ TEXT("normal"), 650.f, 150.f },
		{ TEXT("far"), 900.f, 190.f },
		{ TEXT("very far"), 1250.f, 250.f }
	};
}

UAutoPlayerSettings* UAutoPlayerSettings::Get()
{
	return GetMutableDefault<UAutoPlayerSettings>();
}

const FCameraDistance& UAutoPlayerSettings::GetCameraOnFoot() const
{
	return OnFootDistances[FMath::Clamp(CameraOnFoot, 0, NumDistances - 1)];
}

const FCameraDistance& UAutoPlayerSettings::GetCameraInCar() const
{
	return InCarDistances[FMath::Clamp(CameraInCar, 0, NumDistances - 1)];
}

void UAutoPlayerSettings::NextCameraOnFoot()
{
	CameraOnFoot = (FMath::Clamp(CameraOnFoot, 0, NumDistances - 1) + 1) % NumDistances;
	ShowAndSave(GetCameraOnFoot());
}

void UAutoPlayerSettings::NextCameraInCar()
{
	CameraInCar = (FMath::Clamp(CameraInCar, 0, NumDistances - 1) + 1) % NumDistances;
	ShowAndSave(GetCameraInCar());
}

void UAutoPlayerSettings::ShowAndSave(const FCameraDistance& Distance)
{
	SaveConfig();
	if (GEngine)
	{
		const FString Text = FString::Printf(TEXT("Camera: %s"), Distance.Name);
		GEngine->AddOnScreenDebugMessage(/*Key*/ 4712, /*Time*/ 1.5f, FColor::White, Text, true, FVector2D(2.f, 2.f));
	}
}
