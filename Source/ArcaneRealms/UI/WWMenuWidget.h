// Arcane Realms: The Worldweaver
// The game's menus, one screen with pages:
//   Title   (at start): Continue / Begin, New world (a man or a woman, a seed), Settings, Credits, Quit.
//   Pause   (Esc in the world): Resume, Save, Settings, Save and go to the title, Save and quit, Quit without saving.
//   Settings (from either): Display (graphics quality, window, resolution, vertical sync, frame limit, field of view),
//            Sound (master and the six channels of the mixer), Controls (mouse speed, inverted mouse, the keys).
// Every setting applies at once and is saved at once (Game/WWSettings, Game/WWGraphics, Audio/WWAudioDirector).
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Slider.h"
#include "Game/WWTypes.h"
#include "WWMenuWidget.generated.h"

class UButton;
class UCheckBox;
class UEditableTextBox;
class UTextBlock;
class UVerticalBox;
class UWidgetSwitcher;
class UWWUIRelay;

/** A slider that never takes the keyboard (the menu keeps Esc and Enter). */
UCLASS()
class ARCANEREALMS_API UWWSlider : public USlider
{
	GENERATED_BODY()

public:
	UWWSlider(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) { IsFocusable = false; }
};

UCLASS()
class ARCANEREALMS_API UWWMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	enum class EKind : uint8 { Title, Pause };
	enum class EPage : uint8 { Main, Settings, NewWorld, Credits };
	enum class ETab : uint8 { Display, Sound, Controls };

	// What the buttons do (the wizard fills these in).
	TFunction<void()> OnResume;
	TFunction<void()> OnSave;
	TFunction<void()> OnToTitle;
	TFunction<void(bool bSave)> OnQuit;
	TFunction<void(int32 Seed, EWWWho Who)> OnWeave;
	/** Shows a man, a woman or Ashroad on the wizard while the new-world page is open (the camera faces him or her). */
	TFunction<void(EWWWho Who)> OnPreviewLook;
	/** Back to the look the wizard had before the new-world page (Back pressed). */
	TFunction<void()> OnCancelLook;

	/** Opens on the main page. bHasSave: the title offers Continue (a saved world was loaded) or Begin (a fresh one). */
	void Open(EKind InKind, bool bHasSave);
	EKind GetKind() const { return Kind; }
	EPage GetPage() const { return Page; }
	ETab GetTab() const { return Tab; }
	void ShowPage(EPage InPage);
	void ShowTab(ETab InTab);
	/** Keys from the game (the playtests press them there): Esc goes back a page or resumes. */
	bool HandleKey(const FKey& Key);

	// For the playtests: buttons by name (title: "Continue", "NewWorld", "Settings", "Credits", "Quit"; pause: "Resume",
	// "Save", "PauseSettings", "ToTitle", "SaveQuit", "QuitNoSave"; new world: "Man", "Woman", "Ashroad" (when his files are
	// installed), "Another", "Weave",
	// "NewWorldBack"; settings: "SettingsBack", "Display", "Sound", "Controls", "Low" ..
	// "Cinematic", "Fullscreen", "Borderless", "Windowed", "ResPrev", "ResNext", "FpsPrev", "FpsNext"), sliders ("Master",
	// "Environment", "Dialogue", "Combat", "Magic", "Weather", "Music", "MouseSpeed", "FieldOfView"), ticks ("VSync",
	// "InvertY"), and the text shown beside a slider or chooser ("Master", "Resolution", "FrameLimit", ...).
	UButton* GetButton(FName Id) const;
	USlider* GetSlider(FName Id) const;
	UCheckBox* GetTick(FName Id) const;
	FString GetShown(FName Id) const;
	bool IsWoman() const { return Who == EWWWho::Woman; }
	EWWWho GetWho() const { return Who; }
	/** A line under the buttons of the title and the pause menu ("The world is saved."); empty hides it. */
	void SetStatus(const FString& Status);
	FString GetStatus() const { return StatusText; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	void Build();
	UWidget* BuildMain(bool bTitle);
	UWidget* BuildSettings();
	UWidget* BuildNewWorld();
	UWidget* BuildCredits();
	UWidget* BuildDisplayTab();
	UWidget* BuildSoundTab();
	UWidget* BuildControlsTab();
	/** Shows every setting as it stands now. */
	void Refresh();
	void Back();
	UWWUIRelay* Relay();
	UButton* AddButton(UPanelWidget* Box, FName Id, const FString& Label, int32 Size, bool bOnLeather, bool bPrimary, TFunction<void()> Do, const FMargin& Pad = FMargin(0.f, 0.f, 0.f, 10.f), bool bFill = false);
	UPanelWidget* SettingRow(UVerticalBox* Box, const FString& Label);
	USlider* AddSlider(UPanelWidget* Row, FName Id, float Min, float Max, float Step, TFunction<void(float)> Set);

	EKind Kind = EKind::Title;
	EPage Page = EPage::Main;
	ETab Tab = ETab::Display;
	bool bHasSave = false;
	EWWWho Who = EWWWho::Man;
	bool bLookPreviewed = false;

	UPROPERTY() TArray<TObjectPtr<UWWUIRelay>> Relays;
	UPROPERTY() TMap<FName, TObjectPtr<UButton>> Buttons;
	UPROPERTY() TMap<FName, TObjectPtr<USlider>> Sliders;
	UPROPERTY() TMap<FName, TObjectPtr<UCheckBox>> Ticks;
	UPROPERTY() TMap<FName, TObjectPtr<UTextBlock>> Shown;
	UPROPERTY() TObjectPtr<UWidgetSwitcher> Pages;
	UPROPERTY() TObjectPtr<UWidgetSwitcher> TitleOrPause;
	UPROPERTY() TObjectPtr<UWidgetSwitcher> Tabs;
	UPROPERTY() TObjectPtr<UTextBlock> ContinueLabel;
	UPROPERTY() TObjectPtr<UTextBlock> WhoLine;
	UPROPERTY() TObjectPtr<UEditableTextBox> SeedBox;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> StatusLines;
	FString StatusText;
	/** True while a slider or tick is being set from Refresh (not by the player). */
	bool bRefreshing = false;
};
