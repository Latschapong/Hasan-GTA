// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HasanChute.generated.h"

class AHasanCharacter;
class UProceduralMeshComponent;
class UWaterSoundComponent;

/**
 * Hasan and a parachute. As long as he falls he can steer with his body, under the cloth with the brakes.
 * Shortly before the ground he pulls both of them: then he lands softly. Too early, and the cloth stops flying.
 */
UCLASS(ClassGroup = (Automechatroniker))
class AUTOMECHATRONIKER_API UHasanChuteComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;

	/** Called by Hasan every frame. */
	void Update(float DeltaSeconds);

	/** He has one on his back, or hangs on it */
	bool IsWorn() const { return bWorn; }
	void PutOn();
	/** Gone, wherever it is */
	void TakeOff();

	/** He falls or flies, and nothing else may move him */
	bool IsFlying() const { return Step != EStep::None; }
	bool IsOpen() const { return Step == EStep::Hangs; }
	/** The jump button, pressed and released. True: it was meant for the parachute */
	bool Press();
	void Release() { bPulls = false; }
	/** The door button: he lets go of the cloth. False: there is none */
	bool CutLoose();
	void SetStick(const FVector2D& NewStick) { Stick = NewStick; }

	/** 0..1: how far the camera stays behind */
	float GetView() const { return View; }
	/** What the screen says. Empty: nothing */
	FString GetHint() const;
	/** cm between his feet and whatever is below him */
	double GetHeight() const { return Height; }

private:
	enum class EStep : uint8
	{
		None,
		/** Belly down, arms out */
		Falls,
		/** Below the cloth */
		Hangs
	};

	double MeasureHeight() const;
	void StartFall();
	void Fall(float DeltaSeconds);
	void Hang(float DeltaSeconds);
	void Land();
	/** The cloth is gone. bHeap: it lies on the ground */
	void DropCloth(bool bHeap);
	void Stop();
	void ShowPose(float DeltaSeconds);

	UPROPERTY(Transient)
	TObjectPtr<AHasanCharacter> Hasan;
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Pack;
	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> Cloth;
	UPROPERTY(Transient)
	TObjectPtr<UWaterSoundComponent> Wind;

	EStep Step = EStep::None;
	bool bWorn = false;
	bool bPulls = false;
	FVector2D Stick = FVector2D::ZeroVector;
	FVector Speed = FVector::ZeroVector;
	double Yaw = 0.0;
	float TurnRate = 0.f;
	double Height = 0.0;
	double Highest = 0.0;
	float StepTime = 0.f;
	float FlightTime = 0.f;
	/** 0..1: how far the cloth is open */
	float Opened = 0.f;
	/** 0..1: both brakes, and for how long */
	float Flare = 0.f;
	float FlareTime = 0.f;
	/** Seconds until the cloth flies again after it has hit something, or after too much brake */
	float Folded = 0.f;
	/** Seconds that something below has held him: a slope, a roof, a tree */
	float Held = 0.f;
	/** He swings below it (degrees) */
	FVector2D Swing = FVector2D::ZeroVector;
	FVector2D SwingSpeed = FVector2D::ZeroVector;
	float View = 0.f;
	float Amount = 0.f;
	float Hanging = 0.f;
	float Dive = 0.f;
	float Clock = 0.f;
	bool bWarned = false;
};
