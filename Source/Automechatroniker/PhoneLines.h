// Grand Theft Automechatroniker

#pragma once

#include "CoreMinimal.h"
#include "Containers/ArrayView.h"

/** Something Hasan did, or that happened to him, and that people write about. */
enum class EDeed : uint8
{
	/** Nothing special: people write anyway */
	Nothing,
	Fight,
	Gun,
	Shot,
	Theft,
	RunOver,
	Blast,
	Kill,
	OfficerHurt,
	OfficerKilled,
	Arrest,
	Knockout,
	Fine,
	/** His car stands in the yard of the police */
	Yard,
	/** They had many stars out for him, and he got away */
	Escape,
	/** Somebody shows him live */
	Stream,
	/** Drives like a snake, with a smell of beer */
	Drunk,
	Num
};

/** Everybody in his phone */
enum class EContact : uint8
{
	Mama,
	Papa,
	Kevin,
	Liam,
	Buenzli,
	Edi,
	Taxi,
	Num
};

/** Blurry pictures that Kevin sends */
enum class EKevinPhoto : uint8
{
	None,
	Thumb,
	Fire,
	Selfie,
	Goat
};

struct FPhoneLine
{
	EContact Who;
	EDeed About;
	const TCHAR* Text;
	/** Seconds, if it is a voice note */
	int32 Voice = 0;
	EKevinPhoto Photo = EKevinPhoto::None;
};

/** What Hasan can answer. Everybody has two of them. */
struct FPhoneReply
{
	EContact Who;
	const TCHAR* Text;
	/** What comes back */
	const TCHAR* Back;
};

/** A post on Tsüri Live, by somebody who stood there. %s is the place. */
struct FLiveLine
{
	EDeed About;
	const TCHAR* Text;
};

/** All texts of the phone. */
namespace PhoneLines
{
	inline constexpr int32 NumContacts = static_cast<int32>(EContact::Num);
	inline constexpr int32 NumDeeds = static_cast<int32>(EDeed::Num);

	const TCHAR* GetName(EContact Who);
	FLinearColor GetColor(EContact Who);

	TArrayView<const FPhoneLine> GetMessages();
	TArrayView<const FPhoneReply> GetReplies();

	/** Mama waits for an answer, step by step. After the last one the whole family is in the chat. */
	TArrayView<const TCHAR* const> GetMamaWaits();
	const TCHAR* GetMamaRelief();
	/** The same after the family has come into the chat */
	const TCHAR* GetMamaBigRelief();

	TArrayView<const FLiveLine> GetPosts();
	/** Below the posts. Some only fit to one kind. */
	TArrayView<const FLiveLine> GetComments();
	/** Beside a stream */
	TArrayView<const TCHAR* const> GetStreamChat();
	/** Everybody who writes on Tsüri Live */
	TArrayView<const TCHAR* const> GetUsers();
}
