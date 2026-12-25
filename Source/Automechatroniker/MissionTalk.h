// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

class AActor;
class AMate;
class UAudioComponent;
class USoundWaveProcedural;

/** Everybody who says something in a mission */
enum class ESpeaker : uint8
{
	Hasan,
	Kevin,
	Buenzli,
	Edi,
	Hufschmid,
	Braendli,
	/** On the phone of the police */
	Dispatcher,
	Radio,
	/** Whoever he works for in a job of the garage */
	Customer,
	/** Of a taxi */
	Driver,
	/** Somebody on the street who has a problem */
	Stranger,
	Num
};

struct FTalkLine
{
	ESpeaker Who;
	const TCHAR* Text;
	/** Seconds, or 0: as long as it takes to read it */
	float Seconds = 0.f;
};

/**
 * What people say in a mission, one after the other, as subtitles. If something comes in between (a crash), they complain first and then begin their sentence again.
 * As soon as there are recordings in Art/Sounds/Voices, they are played: the name of the talk and the number of the line, like NightShiftStart_01.wav.
 */
class FMissionTalk
{
public:
	/** Name: for the recordings. Whatever was said before is over. */
	void Start(const TCHAR* Name, TArrayView<const FTalkLine> NewLines);
	/** The same, after everything that is still to be said */
	void Add(const TCHAR* Name, TArrayView<const FTalkLine> NewLines);
	/** Somebody complains right now, and after that they go on where they were. False: just now somebody else did, or nobody talks */
	bool Interrupt(ESpeaker Who, const TCHAR* Text);
	void Stop();
	/** Owner: where the recordings are played */
	void Update(AActor& Owner, float DeltaSeconds);

	bool IsBusy() const { return Lines.Num() > 0; }
	/** What is said now, or null */
	const FTalkLine* GetLine() const { return Lines.Num() > 0 && Time >= 0.f ? &Lines[0].Line : nullptr; }

	/** Who that is in the world: they look at each other and move. */
	void SetActor(ESpeaker Who, AMate* Actor) { Actors[static_cast<int32>(Who)] = Actor; }

	static const TCHAR* GetName(ESpeaker Who);
	static FLinearColor GetColor(ESpeaker Who);

private:
	struct FQueued
	{
		FTalkLine Line;
		/** Its recording, without ending. Empty: has none */
		FString Voice;
	};

	void Begin(AActor& Owner);
	void Hush();

	TArray<FQueued> Lines;
	/** Into the first line; below 0 = a breath before it */
	float Time = -0.1f;
	float Length = 2.f;
	float ComplainPause = 0.f;
	bool bBegun = false;
	TWeakObjectPtr<AMate> Actors[static_cast<int32>(ESpeaker::Num)];

	TWeakObjectPtr<UAudioComponent> Mouth;
	TWeakObjectPtr<USoundWaveProcedural> Wave;
};
