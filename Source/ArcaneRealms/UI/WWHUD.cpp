// Arcane Realms: The Worldweaver
#include "UI/WWHUD.h"

#include "Audio/WWAudioDirector.h"
#include "Audio/WWFootstepComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Game/WWAssets.h"
#include "Game/WWGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Magic/WWSpellbookComponent.h"
#include "Knowledge/WWKnowledgeComponent.h"
#include "Player/WWWizardCharacter.h"
#include "Puzzle/WWPuzzle.h"
#include "Puzzle/WWPuzzleManager.h"
#include "World/WWEnvironment.h"

namespace
{
	const FLinearColor GHudText(0.92f, 0.90f, 0.82f);
	const FLinearColor GHudDim(0.62f, 0.60f, 0.55f);
	const FLinearColor GHudPanel(0.f, 0.f, 0.f, 0.45f);
	const FLinearColor GHudGold(1.f, 0.82f, 0.42f);
}

void AWWHUD::DrawLabel(const FString& Text, float X, float Y, const FLinearColor& TextColor, float Scale)
{
	// Soft shadow for legibility over bright scenery.
	DrawText(Text, FLinearColor(0.f, 0.f, 0.f, 0.8f), X + 1.f, Y + 1.f, GEngine->GetSmallFont(), Scale);
	DrawText(Text, TextColor, X, Y, GEngine->GetSmallFont(), Scale);
}

void AWWHUD::DrawCentered(const FString& Text, float CenterX, float Y, const FLinearColor& TextColor, float Scale)
{
	float Width = 0.f, Height = 0.f;
	GetTextSize(Text, Width, Height, GEngine->GetSmallFont(), Scale);
	DrawLabel(Text, CenterX - Width * 0.5f, Y, TextColor, Scale);
}

void AWWHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas || !GEngine)
	{
		return;
	}

	const float W = Canvas->ClipX, H = Canvas->ClipY;
	const float CX = W * 0.5f, CY = H * 0.5f;
	const float UI = FMath::Clamp(H / 1080.f, 0.75f, 2.f) * 1.25f;

	const AWWGameMode* GameMode = AWWGameMode::Get(this);
	const AWWWizardCharacter* Wizard = Cast<AWWWizardCharacter>(GetOwningPawn());

	// Crosshair.
	DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.85f), CX - 1.5f, CY - 1.5f, 3.f, 3.f);

	// World status, top left.
	float Y = 18.f;
	DrawLabel(TEXT("ARCANE REALMS: THE WORLDWEAVER   prototype 0.1"), 20.f, Y, GHudGold, UI);
	Y += 20.f * UI;
	if (GameMode)
	{
		const AWWEnvironment* Environment = GameMode->GetEnvironment();
		FString Line = FString::Printf(TEXT("%s   |   %s"), Environment ? *Environment->GetClockText() : TEXT("--:--"), WWNames::Ruleset(GameMode->GetRuleset()));
		if (Wizard)
		{
			Line += Wizard->GetCharacterMovement()->IsFlying() ? TEXT("   |   Flying") : TEXT("");
			Line += FString::Printf(TEXT("   |   %s"), WWNames::Surface(Wizard->GetFootsteps()->GetCurrentSurface()));
		}
		DrawLabel(Line, 20.f, Y, GHudText, UI);
		Y += 20.f * UI;
	}
	if (!WWAssets::HasProjectMaterials())
	{
		DrawLabel(TEXT("Materials not generated yet: in the editor run Tools > Execute Python Script > Content/Python/init_unreal.py, then press Play again."), 20.f, Y, FLinearColor(1.f, 0.45f, 0.3f), UI);
		Y += 20.f * UI;
	}

	// Controls, top right.
	static const TCHAR* Controls[] = {
		TEXT("WASD move   Shift sprint   Space jump"),
		TEXT("F fly (Space / Ctrl up, down)   X blink"),
		TEXT("V first / third person   1-6 spells"),
		TEXT("R interact   B study   J grimoire   K learning mode"),
		TEXT("H hint   Shift+H hints on / off"),
		TEXT("T +1 hour   [ ] time speed   M game mode"),
		TEXT("O sound mixer   F5 save   F6 load   F7 new world"),
	};
	float ControlsY = 18.f;
	for (const TCHAR* Line : Controls)
	{
		float TextW = 0.f, TextH = 0.f;
		GetTextSize(Line, TextW, TextH, GEngine->GetSmallFont(), UI);
		DrawLabel(Line, W - TextW - 20.f, ControlsY, GHudDim, UI);
		ControlsY += 18.f * UI;
	}

	if (GameMode && GameMode->GetAudio() && GameMode->GetAudio()->IsMixerOpen())
	{
		DrawMixer(W - 20.f, ControlsY + 14.f);
	}

	// Notice, upper centre.
	FString Message;
	if (GameMode && GameMode->GetActiveMessage(Message))
	{
		DrawCentered(Message, CX, H * 0.16f, GHudGold, UI * 1.25f);
	}

	// What the interact key would do, just under the crosshair.
	if (Wizard && !Wizard->GetAimPrompt().IsEmpty())
	{
		DrawCentered(Wizard->GetAimPrompt(), CX, CY + 26.f * UI, GHudText, UI * 1.1f);
	}
	if (GameMode && GameMode->GetPuzzles() && GameMode->GetPuzzles()->GetOpenRiddle())
	{
		DrawRiddle(GameMode->GetPuzzles()->GetOpenRiddle(), UI);
	}
	if (Wizard && Wizard->GetKnowledge()->IsGrimoireOpen())
	{
		DrawGrimoire(Wizard->GetKnowledge(), UI);
	}

	// Spellbook, bottom centre.
	const UWWSpellbookComponent* Book = Wizard ? Wizard->GetSpellbook() : nullptr;
	if (!Book)
	{
		return;
	}
	const TArray<TObjectPtr<UWWSpell>>& Spells = Book->GetSpells();
	const float SlotW = 190.f * UI, SlotH = 44.f * UI, Gap = 8.f * UI;
	const float TotalW = Spells.Num() * SlotW + FMath::Max(0, Spells.Num() - 1) * Gap;
	const float BarY = H - SlotH - 56.f * UI;
	float X = CX - TotalW * 0.5f;
	for (int32 I = 0; I < Spells.Num(); ++I)
	{
		const UWWSpell* Spell = Spells[I];
		const bool bSelected = I == Book->GetSelectedIndex();
		DrawRect(bSelected ? FLinearColor(0.f, 0.f, 0.f, 0.7f) : GHudPanel, X, BarY, SlotW, SlotH);
		if (Spell)
		{
			DrawRect(Spell->Color * (bSelected ? 1.f : 0.35f), X, BarY + SlotH - 3.f * UI, SlotW, 3.f * UI);
			DrawLabel(FString::Printf(TEXT("%d  %s"), I + 1, *Spell->DisplayName), X + 8.f * UI, BarY + 5.f * UI, bSelected ? GHudText : GHudDim, UI);
			DrawLabel(WWNames::School(Spell->School), X + 8.f * UI, BarY + 23.f * UI, bSelected ? Spell->Color : GHudDim, UI * 0.85f);
		}
		X += SlotW + Gap;
	}

	// Mana.
	const float ManaW = TotalW, ManaH = 7.f * UI;
	const float ManaY = BarY + SlotH + 8.f * UI;
	const float ManaFraction = Book->GetMaxMana() > 0.f ? Book->GetMana() / Book->GetMaxMana() : 0.f;
	DrawRect(GHudPanel, CX - ManaW * 0.5f, ManaY, ManaW, ManaH);
	DrawRect(FLinearColor(0.25f, 0.5f, 1.f, 0.9f), CX - ManaW * 0.5f, ManaY, ManaW * FMath::Clamp(ManaFraction, 0.f, 1.f), ManaH);

	// Selected spell: status above the bar, controls below it.
	if (const UWWSpell* Selected = Book->GetSelectedSpell())
	{
		DrawCentered(Selected->GetStatusText(), CX, BarY - 26.f * UI, Selected->Color, UI * 1.1f);
		DrawCentered(Selected->GetHelpText(), CX, ManaY + ManaH + 6.f * UI, GHudDim, UI * 0.9f);
	}
}

void AWWHUD::DrawMixer(float Right, float Top)
{
	const AWWGameMode* GameMode = AWWGameMode::Get(this);
	const AWWAudioDirector* Audio = GameMode ? GameMode->GetAudio() : nullptr;
	if (!Audio)
	{
		return;
	}

	const float UI = FMath::Clamp(Canvas->ClipY / 1080.f, 0.75f, 2.f) * 1.25f;
	const float PanelW = 400.f * UI, RowH = 24.f * UI;
	const int32 Rows = AWWAudioDirector::NumMixerRows();
	const float PanelH = (Rows + 4) * RowH;
	const float Left = Right - PanelW;

	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.72f), Left, Top, PanelW, PanelH);
	DrawLabel(TEXT("SOUND MIXER    Up/Down select    Left/Right adjust"), Left + 12.f * UI, Top + 6.f * UI, GHudGold, UI);

	for (int32 Row = 0; Row < Rows; ++Row)
	{
		const float Y = Top + (Row + 1.4f) * RowH;
		const bool bSelected = Row == Audio->GetMixerRow();
		const float Value = Audio->GetMixerRowValue(Row);
		const float BarX = Left + 140.f * UI, BarW = 190.f * UI;
		DrawLabel((bSelected ? TEXT("> ") : TEXT("  ")) + Audio->GetMixerRowLabel(Row), Left + 12.f * UI, Y, bSelected ? GHudText : GHudDim, UI);
		DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.12f), BarX, Y + 5.f * UI, BarW, 8.f * UI);
		DrawRect(bSelected ? GHudGold : FLinearColor(0.7f, 0.7f, 0.65f, 0.9f), BarX, Y + 5.f * UI, BarW * Value, 8.f * UI);
		DrawLabel(FString::Printf(TEXT("%3d%%"), FMath::RoundToInt(Value * 100.f)), BarX + BarW + 10.f * UI, Y, bSelected ? GHudText : GHudDim, UI);
	}

	const float InfoY = Top + (Rows + 1.6f) * RowH;
	DrawLabel(FString::Printf(TEXT("Acoustic space: %s    shelter %d%%"), *Audio->GetAcousticSpaceName(), FMath::RoundToInt(Audio->GetEnclosure() * 100.f)),
		Left + 12.f * UI, InfoY, GHudDim, UI * 0.9f);
	const int32 Total = AWWAudioDirector::GetEventTable().Num();
	const int32 Installed = Audio->GetInstalledEventCount();
	DrawLabel(Installed >= Total
			? FString::Printf(TEXT("All %d sound events have audio installed."), Total)
			: FString::Printf(TEXT("%d of %d sound events have audio. See docs/AUDIO_ASSETS.md"), Installed, Total),
		Left + 12.f * UI, InfoY + RowH * 0.9f, Installed >= Total ? GHudDim : FLinearColor(1.f, 0.55f, 0.35f), UI * 0.9f);
}

float AWWHUD::DrawWrapped(const FString& Text, float X, float Y, float MaxWidth, const FLinearColor& TextColor, float Scale)
{
	TArray<FString> Words;
	Text.ParseIntoArray(Words, TEXT(" "), false);
	FString Line;
	float LineHeight = 16.f * Scale;
	auto Flush = [&]()
	{
		if (!Line.IsEmpty())
		{
			DrawLabel(Line, X, Y, TextColor, Scale);
			Y += LineHeight;
			Line.Reset();
		}
	};
	for (const FString& Word : Words)
	{
		const FString Candidate = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
		float Width = 0.f, Height = 0.f;
		GetTextSize(Candidate, Width, Height, GEngine->GetSmallFont(), Scale);
		LineHeight = FMath::Max(LineHeight, Height + 2.f);
		if (Width > MaxWidth && !Line.IsEmpty())
		{
			Flush();
			// Keep the indent of a wrapped entry.
			Line = (Text.StartsWith(TEXT("   ")) ? TEXT("   ") : TEXT("")) + Word;
		}
		else
		{
			Line = Candidate;
		}
	}
	Flush();
	return Y;
}

void AWWHUD::DrawRiddle(const AWWPuzzle* SpeakingStone, float UI)
{
	const FWWRiddle* Riddle = SpeakingStone ? SpeakingStone->GetRiddle() : nullptr;
	if (!Riddle)
	{
		return;
	}
	const float PanelW = FMath::Min(Canvas->ClipX - 80.f, 760.f * UI);
	const float Left = (Canvas->ClipX - PanelW) * 0.5f, Top = Canvas->ClipY * 0.24f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.78f), Left, Top, PanelW, 230.f * UI);
	float Y = Top + 14.f * UI;
	DrawLabel(TEXT("THE STONE SPEAKS"), Left + 18.f * UI, Y, GHudGold, UI);
	Y = DrawWrapped(Riddle->Question, Left + 18.f * UI, Y + 26.f * UI, PanelW - 36.f * UI, GHudText, UI * 1.15f) + 12.f * UI;
	TArray<FString> Options;
	SpeakingStone->GetRiddleOptions(Options);
	for (int32 I = 0; I < Options.Num(); ++I)
	{
		DrawLabel(FString::Printf(TEXT("[%d]  %s"), I + 1, *Options[I]), Left + 34.f * UI, Y, GHudText, UI * 1.1f);
		Y += 24.f * UI;
	}
	DrawLabel(TEXT("[R] or walk away to leave it unanswered"), Left + 18.f * UI, Y + 6.f * UI, GHudDim, UI * 0.9f);
}

void AWWHUD::DrawGrimoire(const UWWKnowledgeComponent* Knowledge, float UI)
{
	FString Title;
	TArray<FString> Lines;
	int32 Chapter = 0, NumChapters = 0;
	Knowledge->GetOpenChapter(Title, Lines, Chapter, NumChapters);

	const float PanelW = FMath::Min(Canvas->ClipX * 0.42f, 720.f * UI), PanelH = Canvas->ClipY * 0.62f;
	const float Left = 20.f, Top = Canvas->ClipY * 0.14f;
	DrawRect(FLinearColor(0.035f, 0.025f, 0.015f, 0.88f), Left, Top, PanelW, PanelH);
	float Y = Top + 12.f * UI;
	DrawLabel(TEXT("GRIMOIRE"), Left + 16.f * UI, Y, GHudGold, UI);
	DrawLabel(Title, Left + 16.f * UI, Y + 22.f * UI, GHudText, UI * 1.25f);
	Y += 56.f * UI;
	for (const FString& Line : Lines)
	{
		if (Y > Top + PanelH - 60.f * UI)
		{
			DrawLabel(TEXT("..."), Left + 16.f * UI, Y, GHudDim, UI);
			break;
		}
		const bool bBody = Line.StartsWith(TEXT("   "));
		Y = DrawWrapped(Line, Left + 16.f * UI, Y, PanelW - 32.f * UI, bBody ? GHudDim : GHudText, bBody ? UI * 0.95f : UI * 1.05f) + (bBody ? 8.f * UI : 2.f * UI);
	}
	// Which chapter is open, without any count of what remains unknown.
	const FString Footer = NumChapters > 1 ? TEXT("Left / Right turn to another chapter     [J] close") : TEXT("[J] close");
	DrawLabel(Footer, Left + 16.f * UI, Top + PanelH - 44.f * UI, GHudDim, UI * 0.9f);
	DrawLabel(FString::Printf(TEXT("Learning: %s   [K] change"), UWWKnowledgeComponent::ModeName(Knowledge->GetMode())), Left + 16.f * UI, Top + PanelH - 24.f * UI, GHudDim, UI * 0.9f);
}
