// Grand Theft Automechatroniker

#include "ListMenu.h"
#include "AutoPlayerSettings.h"
#include "HasanBodyComponent.h"
#include "HasanCharacter.h"
#include "Police.h"

#include "Engine/Font.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

namespace
{
	TWeakObjectPtr<const AActor> ShownListOwner;
	const FListMenu* ShownList = nullptr;
}

void FListMenu::Show(const AActor* Owner, const FListMenu* Menu)
{
	ShownListOwner = Owner;
	ShownList = Menu;
}

const FListMenu* FListMenu::GetShown(const UWorld* World)
{
	return ShownList && ShownListOwner.IsValid() && ShownListOwner->GetWorld() == World ? ShownList : nullptr;
}

void FListMenu::Step(int32 Way)
{
	Row = Rows.Num() > 0 ? (Row + Way + Rows.Num()) % Rows.Num() : 0;
}

EListKey FListMenu::ReadKey(const APlayerController& Player)
{
	const auto IsPressed = [&Player](std::initializer_list<FKey> KeysToTry)
	{
		for (const FKey& Key : KeysToTry)
		{
			if (Player.WasInputKeyJustPressed(Key))
			{
				return true;
			}
		}
		return false;
	};
	return IsPressed({ EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up }) ? EListKey::Up
		: IsPressed({ EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down }) ? EListKey::Down
		: IsPressed({ EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left }) ? EListKey::Left
		: IsPressed({ EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right }) ? EListKey::Right
		: IsPressed({ EKeys::Enter, EKeys::E, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom }) ? EListKey::Ok
		: IsPressed({ EKeys::BackSpace, EKeys::F, EKeys::RightMouseButton, EKeys::Gamepad_FaceButton_Right }) ? EListKey::Back
		: EListKey::None;
}

EListKey FListMenu::ReadKeyOrLeave(const AHasanCharacter& Hasan)
{
	// Behind the wheel the player has the car, and not him
	const APlayerController* Player = Hasan.Body->IsSitting() ? Hasan.GetWorld()->GetFirstPlayerController() : Cast<APlayerController>(Hasan.GetController());
	const APolice* Police = APolice::Find(Hasan.GetWorld());
	return Player && Hasan.GetDownTime() < 0.f && !(Police && Police->IsSeen()) ? ReadKey(*Player) : EListKey::Back;
}

void FListMenu::Draw(AHUD& NewHud, UFont* Font, float FontHeight, float Unit, float Wide) const
{
	const FLinearColor White(0.95f, 0.95f, 0.95f, 1.f);
	const FLinearColor Grey(0.55f, 0.57f, 0.6f, 1.f);
	const FLinearColor Black(0.02f, 0.02f, 0.025f, 1.f);
	const FLinearColor Gold = UAutoPlayerSettings::Get()->GetInk(EInk::Mark);
	const FLinearColor Bad = UAutoPlayerSettings::Get()->GetInk(EInk::Bad);
	const auto Box = [&](const FLinearColor& Color, float X, float Y, float Width, float Height)
	{
		NewHud.DrawRect(Color, X * Unit, Y * Unit, Width * Unit, Height * Unit);
	};
	const auto Measure = [&](const FString& Words, float Size)
	{
		float TextWidth = 0.f;
		float TextHeight = 0.f;
		NewHud.GetTextSize(Words, TextWidth, TextHeight, Font, Size * Unit / FontHeight);
		return TextWidth / Unit;
	};
	const auto Write = [&](const FString& Words, const FLinearColor& Color, float X, float Y, float Size)
	{
		NewHud.DrawText(Words, Color, X * Unit, Y * Unit, Font, Size * Unit / FontHeight);
	};
	if (bList)
	{
		constexpr float Left = 70.f;
		constexpr float Width = 600.f;
		constexpr float Top = 130.f;
		constexpr float RowHigh = 60.f;
		constexpr float Inside = 24.f;
		const float Bottom = Top + 104.f + RowHigh * Rows.Num() + 150.f;
		Box(FLinearColor(0.012f, 0.013f, 0.016f, 0.86f), Left, Top, Width, Bottom - Top);
		Box(Gold, Left, Top, Width, 5.f);
		Write(Title, White, Left + Inside, Top + 24.f, 38.f);
		Write(Purse, Gold, Left + Width - Inside - Measure(Purse, 26.f), Top + 34.f, 26.f);

		float Y = Top + 90.f;
		for (int32 Index = 0; Index < Rows.Num(); ++Index, Y += RowHigh)
		{
			const FListRow& Each = Rows[Index];
			const bool bChosen = Index == Row;
			if (bChosen)
			{
				Box(Gold, Left + 10.f, Y, Width - 20.f, RowHigh - 6.f);
			}
			Write(Each.Name, bChosen ? Black : White, Left + Inside, Y + 12.f, 28.f);
			Write(Each.State, bChosen ? Black : Each.Look == EListLook::Red ? Bad : Each.Look == EListLook::Grey ? Grey : White, Left + Width - Inside - Measure(Each.State, 25.f), Y + 14.f, 25.f);
		}

		// ---- What it is, in as many lines as it takes ----
		const auto WriteLines = [&](const FString& All, const FLinearColor& Color, float LineY)
		{
			TArray<FString> Words;
			All.ParseIntoArray(Words, TEXT(" "));
			FString Line;
			for (const FString& Word : Words)
			{
				const FString Longer = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
				if (!Line.IsEmpty() && Measure(Longer, 23.f) > Width - 2.f * Inside)
				{
					Write(Line, Color, Left + Inside, LineY, 23.f);
					LineY += 30.f;
					Line = Word;
				}
				else
				{
					Line = Longer;
				}
			}
			Write(Line, Color, Left + Inside, LineY, 23.f);
		};
		WriteLines(Text, Grey, Y + 12.f);
		if (!Said.IsEmpty())
		{
			Box(FLinearColor(0.012f, 0.013f, 0.016f, 0.86f), Left, Bottom + 14.f, Width, 90.f);
			Box(White, Left, Bottom + 14.f, 5.f, 90.f);
			WriteLines(Said, White, Bottom + 28.f);
		}
		Write(Keys, White, Left + Inside, Bottom - 36.f, 20.f);
	}
	if (Dark > 0.f)
	{
		Box(FLinearColor(0.f, 0.f, 0.f, Dark), 0.f, 0.f, Wide, 1081.f);
	}
}
