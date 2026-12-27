// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"

class AActor;
class AHUD;
class AHasanCharacter;
class APlayerController;
class UFont;
class UWorld;

enum class EListKey : uint8
{
	None,
	Up,
	Down,
	Left,
	Right,
	Ok,
	Back
};

enum class EListLook : uint8
{
	Normal,
	/** Already his, or done */
	Grey,
	/** Costs more than he has */
	Red
};

struct FListRow
{
	FString Name;
	/** On the right: a price, or how it is now */
	FString State;
	EListLook Look = EListLook::Normal;
};

/** One beat that comes towards the line: press when it is there */
struct FListBeat
{
	/** Seconds until then, below 0 = over */
	float In = 0.f;
	/** -1 left, 0 the button, 1 right */
	int32 Lane = 0;
	/** 0 = still to come, 1 = hit, 2 = missed */
	int32 State = 0;
};

/** A list on the left of the picture where he chooses something: guns, gipfeli, trousers. Whoever has one fills it, shows it, and reads the keys. */
class FListMenu
{
public:
	FString Title;
	/** What he has with him, on the right of the title */
	FString Purse;
	TArray<FListRow> Rows;
	int32 Row = 0;
	/** What the chosen one is good for */
	FString Text;
	/** Somebody who stands beside it says something. In a box of its own below the list */
	FString Said;
	FString Keys;
	/** False: only the black picture before and after it */
	bool bList = true;
	/** Nothing else is on the screen, only what somebody says */
	bool bAlone = false;
	/** Something to press in rhythm, at the bottom of the picture */
	bool bBeats = false;
	TArray<FListBeat> Beats;
	/** 0..1: how much strength he has left for it */
	float Power = 1.f;
	/** 1 = has just hit one, -1 = has just missed one, fading to 0 */
	float Flash = 0.f;

	/** 0..1: how black everything is */
	float Dark = 0.f;

	void Step(int32 Way);
	/** Unit: pixels per line of a 1080 screen. Wide: the screen in those lines */
	void Draw(AHUD& NewHud, UFont* Font, float FontHeight, float Unit, float Wide) const;

	static EListKey ReadKey(const APlayerController& Player);
	/** The same, but he also leaves when he lies on the ground or when the police see him */
	static EListKey ReadKeyOrLeave(const AHasanCharacter& Hasan);

	/** From now on this one is on the screen, as long as its owner exists. Null: none */
	static void Show(const AActor* Owner, const FListMenu* Menu);
	static const FListMenu* GetShown(const UWorld* World);
};
