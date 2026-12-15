// Arcane Realms: The Worldweaver
#include "UI/WWMenuWidget.h"

#include "Audio/WWAudioDirector.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Game/WWGameMode.h"
#include "Game/WWGraphics.h"
#include "Game/WWSettings.h"
#include "Game/WWTypes.h"
#include "Textiles/WWDresser.h"
#include "UI/WWUIKit.h"

using namespace WWUI;

namespace
{
	const TCHAR* GChannelIds[] = { TEXT("Environment"), TEXT("Dialogue"), TEXT("Combat"), TEXT("Magic"), TEXT("Weather"), TEXT("Music") };
	const TCHAR* GPresetIds[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic"), TEXT("Cinematic") };
	const TCHAR* GWindowIds[] = { TEXT("Fullscreen"), TEXT("Borderless"), TEXT("Windowed") };

	AWWAudioDirector* MixerOf(const UObject* Context)
	{
		AWWGameMode* Mode = AWWGameMode::Get(Context);
		return Mode ? Mode->GetAudio() : nullptr;
	}

	FString Percent(float V) { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt(V * 100.f)); }
	FString FrameLimitText(float L) { return L <= 0.f ? FString(TEXT("None")) : FString::Printf(TEXT("%.0f a second"), L); }

	/** Centres a fixed-width child in the 1920 x 1080 frame. */
	UWidget* Centred(UWidgetTree* T, UWidget* Child, float Width, float Height)
	{
		UOverlay* O = T->ConstructWidget<UOverlay>();
		USizeBox* Size = T->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(Width);
		if (Height > 0.f) { Size->SetHeightOverride(Height); }
		Size->AddChild(Child);
		if (UOverlaySlot* S = O->AddChildToOverlay(Size)) { S->SetHorizontalAlignment(HAlign_Center); S->SetVerticalAlignment(VAlign_Center); }
		return O;
	}

	/** A full-height panel down the left of the frame (the world, and the wizard, show on the right). */
	UWidget* LeftColumn(UWidgetTree* T, UWidget* Child, float Width)
	{
		UOverlay* O = T->ConstructWidget<UOverlay>();
		USizeBox* Size = T->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(Width);
		Size->AddChild(Child);
		if (UOverlaySlot* S = O->AddChildToOverlay(Size)) { S->SetHorizontalAlignment(HAlign_Left); S->SetVerticalAlignment(VAlign_Fill); S->SetPadding(FMargin(70.f, 50.f, 0.f, 50.f)); }
		return O;
	}
}

TSharedRef<SWidget> UWWMenuWidget::RebuildWidget()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (!WidgetTree->RootWidget)
	{
		Build();
	}
	return Super::RebuildWidget();
}

UWWUIRelay* UWWMenuWidget::Relay()
{
	UWWUIRelay* R = NewObject<UWWUIRelay>(this);
	Relays.Add(R);
	return R;
}

UButton* UWWMenuWidget::AddButton(UPanelWidget* Box, FName Id, const FString& Label, int32 Size, bool bOnLeather, bool bPrimary, TFunction<void()> Do, const FMargin& Pad, bool bFill)
{
	// Every button has its own name (the playtests find them by it).
	ensureMsgf(!Buttons.Contains(Id), TEXT("Two menu buttons named %s"), *Id.ToString());
	UTextBlock* LabelText = nullptr;
	UButton* B = Button(WidgetTree, Label, Size, bOnLeather, bPrimary, &LabelText);
	AddTo(Box, B, Pad, bFill);
	UWWUIRelay* R = Relay();
	R->OnClick = MoveTemp(Do);
	B->OnClicked.AddDynamic(R, &UWWUIRelay::Clicked);
	Buttons.Add(Id, B);
	if (Id == FName(TEXT("Continue"))) { ContinueLabel = LabelText; }
	return B;
}

UPanelWidget* UWWMenuWidget::SettingRow(UVerticalBox* Box, const FString& Label)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	AddTo(Box, Row, FMargin(0.f, 6.f));
	USizeBox* LabelBox = WidgetTree->ConstructWidget<USizeBox>();
	LabelBox->SetWidthOverride(300.f);
	LabelBox->AddChild(Text(WidgetTree, Label, 19, Ink, false, TEXT("Bold")));
	AddTo(Row, LabelBox);
	return Row;
}

USlider* UWWMenuWidget::AddSlider(UPanelWidget* Row, FName Id, float Min, float Max, float Step, TFunction<void(float)> Set)
{
	UWWSlider* S = WidgetTree->ConstructWidget<UWWSlider>();
	S->SetMinValue(Min);
	S->SetMaxValue(Max);
	S->SetStepSize(Step);
	S->SetSliderBarColor(InkFaint);
	S->SetSliderHandleColor(Rubric);
	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetWidthOverride(460.f);
	Size->SetHeightOverride(30.f);
	Size->AddChild(S);
	AddTo(Row, Size, FMargin(0.f, 0.f, 18.f, 0.f));
	UTextBlock* Value = Text(WidgetTree, TEXT(""), 18, Ink);
	AddTo(Row, Value);
	Shown.Add(Id, Value);
	UWWUIRelay* R = Relay();
	R->OnValue = [this, Set = MoveTemp(Set)](float V) { if (!bRefreshing) { Set(V); Refresh(); } };
	S->OnValueChanged.AddDynamic(R, &UWWUIRelay::ValueChanged);
	Sliders.Add(Id, S);
	return S;
}

void UWWMenuWidget::Build()
{
	SetIsFocusable(true);
	UWidgetTree* T = WidgetTree;
	UPanelWidget* Frame = ScreenFrame(T, 1920.f, 1080.f, 0.f);
	Pages = T->ConstructWidget<UWidgetSwitcher>();
	Frame->AddChild(Pages);

	// Main: the title's column on the left, or the pause menu in the middle.
	TitleOrPause = T->ConstructWidget<UWidgetSwitcher>();
	TitleOrPause->AddChild(BuildMain(true));
	TitleOrPause->AddChild(BuildMain(false));
	Pages->AddChild(TitleOrPause);
	Pages->AddChild(BuildSettings());
	Pages->AddChild(BuildNewWorld());
	Pages->AddChild(BuildCredits());
}

UWidget* UWWMenuWidget::BuildMain(bool bTitle)
{
	UWidgetTree* T = WidgetTree;
	UBorder* Cover = Panel(T, FLinearColor(Leather.R, Leather.G, Leather.B, bTitle ? 0.93f : 0.97f), 14.f, FMargin(44.f, 40.f));
	UVerticalBox* Body = T->ConstructWidget<UVerticalBox>();
	Cover->AddChild(Body);
	if (bTitle)
	{
		AddTo(Body, Text(T, TEXT("Arcane Realms"), 54, Gold, false, TEXT("Bold")));
		AddTo(Body, Text(T, TEXT("The Worldweaver"), 30, Parchment, false, TEXT("Italic")), FMargin(0.f, 0.f, 0.f, 14.f));
		AddTo(Body, Rule(T, Gold * FLinearColor(1.f, 1.f, 1.f, 0.5f)), FMargin(0.f, 0.f, 0.f, 30.f));
		AddButton(Body, TEXT("Continue"), TEXT("Continue"), 26, true, false, [this]() { if (OnResume) { OnResume(); } });
		AddButton(Body, TEXT("NewWorld"), TEXT("New world"), 26, true, false, [this]() { ShowPage(EPage::NewWorld); });
		AddButton(Body, TEXT("Settings"), TEXT("Settings"), 26, true, false, [this]() { ShowPage(EPage::Settings); });
		AddButton(Body, TEXT("Credits"), TEXT("Credits"), 26, true, false, [this]() { ShowPage(EPage::Credits); });
		AddButton(Body, TEXT("Quit"), TEXT("Quit"), 26, true, false, [this]() { if (OnQuit) { OnQuit(false); } });
		StatusLines.Add(Text(T, TEXT(""), 18, Gold, true, TEXT("Italic")));
		AddTo(Body, StatusLines.Last(), FMargin(0.f, 8.f, 0.f, 0.f));
		USpacer* Push = T->ConstructWidget<USpacer>();
		AddTo(Body, Push, FMargin(0.f), true);
		AddTo(Body, Text(T, TEXT("A world to shape: raise the land, grow forests, build, enchant, and find the mysteries hidden in it."), 17, Parchment * FLinearColor(1.f, 1.f, 1.f, 0.75f), true, TEXT("Italic")));
		return LeftColumn(T, Cover, 560.f);
	}
	AddTo(Body, Text(T, TEXT("Paused"), 44, Gold, false, TEXT("Bold")));
	AddTo(Body, Text(T, TEXT("The world waits while you are away."), 19, Parchment, false, TEXT("Italic")), FMargin(0.f, 0.f, 0.f, 12.f));
	AddTo(Body, Rule(T, Gold * FLinearColor(1.f, 1.f, 1.f, 0.5f)), FMargin(0.f, 0.f, 0.f, 22.f));
	AddButton(Body, TEXT("Resume"), TEXT("Resume   (Esc)"), 24, true, false, [this]() { if (OnResume) { OnResume(); } });
	AddButton(Body, TEXT("Save"), TEXT("Save the world   (F5)"), 24, true, false, [this]() { if (OnSave) { OnSave(); } });
	AddButton(Body, TEXT("PauseSettings"), TEXT("Settings"), 24, true, false, [this]() { ShowPage(EPage::Settings); });
	AddButton(Body, TEXT("ToTitle"), TEXT("Save and go to the title"), 24, true, false, [this]() { if (OnToTitle) { OnToTitle(); } });
	AddButton(Body, TEXT("SaveQuit"), TEXT("Save and quit   (Enter)"), 24, true, false, [this]() { if (OnQuit) { OnQuit(true); } });
	AddButton(Body, TEXT("QuitNoSave"), TEXT("Quit without saving"), 20, true, false, [this]() { if (OnQuit) { OnQuit(false); } }, FMargin(0.f, 10.f, 0.f, 0.f));
	StatusLines.Add(Text(T, TEXT(""), 18, Gold, true, TEXT("Italic")));
	AddTo(Body, StatusLines.Last(), FMargin(0.f, 14.f, 0.f, 0.f));
	return Centred(T, Cover, 620.f, 0.f);
}

UWidget* UWWMenuWidget::BuildSettings()
{
	UWidgetTree* T = WidgetTree;
	UBorder* Cover = Panel(T, Leather, 14.f, FMargin(14.f));
	UBorder* Paper = Panel(T, Parchment, 8.f, FMargin(40.f, 28.f));
	Cover->AddChild(Paper);
	UVerticalBox* Body = T->ConstructWidget<UVerticalBox>();
	Paper->AddChild(Body);
	AddTo(Body, Text(T, TEXT("Settings"), 36, Rubric, false, TEXT("Bold")));
	AddTo(Body, Text(T, TEXT("Every change takes effect at once and is kept for next time."), 16, InkFaint, false, TEXT("Italic")), FMargin(0.f, 0.f, 0.f, 14.f));
	UHorizontalBox* TabRow = T->ConstructWidget<UHorizontalBox>();
	AddTo(Body, TabRow, FMargin(0.f, 0.f, 0.f, 10.f));
	AddButton(TabRow, TEXT("Display"), TEXT("Display"), 20, false, false, [this]() { ShowTab(ETab::Display); }, FMargin(0.f, 0.f, 8.f, 0.f));
	AddButton(TabRow, TEXT("Sound"), TEXT("Sound"), 20, false, false, [this]() { ShowTab(ETab::Sound); }, FMargin(0.f, 0.f, 8.f, 0.f));
	AddButton(TabRow, TEXT("Controls"), TEXT("Controls"), 20, false, false, [this]() { ShowTab(ETab::Controls); }, FMargin(0.f, 0.f, 8.f, 0.f));
	AddTo(Body, Rule(T, InkFaint), FMargin(0.f, 0.f, 0.f, 12.f));
	Tabs = T->ConstructWidget<UWidgetSwitcher>();
	AddTo(Body, Tabs, FMargin(0.f), true);
	Tabs->AddChild(BuildDisplayTab());
	Tabs->AddChild(BuildSoundTab());
	Tabs->AddChild(BuildControlsTab());
	UHorizontalBox* Bottom = T->ConstructWidget<UHorizontalBox>();
	AddTo(Body, Bottom, FMargin(0.f, 12.f, 0.f, 0.f));
	AddTo(Bottom, Text(T, TEXT("Esc goes back."), 15, InkFaint), FMargin(0.f), true);
	AddButton(Bottom, TEXT("SettingsBack"), TEXT("Back"), 20, false, true, [this]() { Back(); }, FMargin(0.f));
	return Centred(T, Cover, 1240.f, 860.f);
}

UWidget* UWWMenuWidget::BuildDisplayTab()
{
	UWidgetTree* T = WidgetTree;
	UVerticalBox* Box = T->ConstructWidget<UVerticalBox>();

	UPanelWidget* Quality = SettingRow(Box, TEXT("Graphics quality"));
	for (int32 P = 0; P < static_cast<int32>(WWGraphics::EPreset::Count); ++P)
	{
		AddButton(Quality, GPresetIds[P], WWGraphics::Name(static_cast<WWGraphics::EPreset>(P)), 17, false, false, [this, P]()
		{
			WWGraphics::Apply(static_cast<WWGraphics::EPreset>(P));
			Refresh();
		}, FMargin(0.f, 0.f, 6.f, 0.f));
	}
	UPanelWidget* Window = SettingRow(Box, TEXT("Window"));
	for (int32 I = 0; I < WWSettings::WindowModes().Num(); ++I)
	{
		const EWindowMode::Type Mode = WWSettings::WindowModes()[I];
		AddButton(Window, GWindowIds[I], WWSettings::WindowModeName(Mode), 17, false, false, [this, Mode]()
		{
			WWSettings::SetWindowMode(Mode);
			Refresh();
		}, FMargin(0.f, 0.f, 6.f, 0.f));
	}
	auto Chooser = [this, T](UPanelWidget* Row, FName Id, FName Prev, FName Next, TFunction<void(int32)> Move)
	{
		AddButton(Row, Prev, TEXT("<"), 18, false, false, [this, Move]() { Move(-1); Refresh(); }, FMargin(0.f, 0.f, 8.f, 0.f));
		USizeBox* Size = T->ConstructWidget<USizeBox>();
		Size->SetWidthOverride(220.f);
		UTextBlock* Value = Text(T, TEXT(""), 19, Ink);
		Value->SetJustification(ETextJustify::Center);
		Size->AddChild(Value);
		AddTo(Row, Size, FMargin(0.f, 0.f, 8.f, 0.f));
		Shown.Add(Id, Value);
		AddButton(Row, Next, TEXT(">"), 18, false, false, [this, Move]() { Move(1); Refresh(); }, FMargin(0.f));
	};
	Chooser(SettingRow(Box, TEXT("Resolution")), TEXT("Resolution"), TEXT("ResPrev"), TEXT("ResNext"), [](int32 Delta)
	{
		const TArray<FIntPoint> List = WWSettings::Resolutions();
		const int32 At = FMath::Max(0, List.IndexOfByKey(WWSettings::GetResolution()));
		WWSettings::SetResolution(List[FMath::Clamp(At + Delta, 0, List.Num() - 1)]);
	});
	UPanelWidget* VSyncRow = SettingRow(Box, TEXT("Vertical sync"));
	UCheckBox* VSync = TickBox(T);
	AddTo(VSyncRow, VSync, FMargin(0.f, 0.f, 12.f, 0.f));
	AddTo(VSyncRow, Text(T, TEXT("waits for the screen: no tearing, a little more delay"), 16, InkFaint, false, TEXT("Italic")));
	Ticks.Add(TEXT("VSync"), VSync);
	UWWUIRelay* VSyncRelay = Relay();
	VSyncRelay->OnCheck = [this](bool bOn) { if (!bRefreshing) { WWSettings::SetVSync(bOn); Refresh(); } };
	VSync->OnCheckStateChanged.AddDynamic(VSyncRelay, &UWWUIRelay::Checked);
	Chooser(SettingRow(Box, TEXT("Frame limit")), TEXT("FrameLimit"), TEXT("FpsPrev"), TEXT("FpsNext"), [](int32 Delta)
	{
		const TArray<float>& List = WWSettings::FrameLimits();
		int32 At = List.IndexOfByKey(WWSettings::GetFrameLimit());
		if (At == INDEX_NONE) { At = List.Num() - 1; }
		WWSettings::SetFrameLimit(List[FMath::Clamp(At + Delta, 0, List.Num() - 1)]);
	});
	AddSlider(SettingRow(Box, TEXT("Field of view")), TEXT("FieldOfView"), 60.f, 110.f, 1.f, [](float V) { WWSettings::SetFieldOfView(FMath::RoundToFloat(V)); });
	AddTo(Box, Text(T, TEXT("Low suits small graphics cards and laptops; Epic and Cinematic want a strong card. F8 in the world steps through the same levels."), 15, InkFaint, true, TEXT("Italic")), FMargin(0.f, 16.f, 0.f, 0.f));
	return Box;
}

UWidget* UWWMenuWidget::BuildSoundTab()
{
	UWidgetTree* T = WidgetTree;
	UVerticalBox* Box = T->ConstructWidget<UVerticalBox>();
	AddSlider(SettingRow(Box, TEXT("Master volume")), TEXT("Master"), 0.f, 1.f, 0.05f, [this](float V)
	{
		if (AWWAudioDirector* A = MixerOf(this)) { A->SetMasterVolume(V); }
	});
	static const TCHAR* Labels[] = { TEXT("Surroundings"), TEXT("Voices"), TEXT("Clashes"), TEXT("Spells"), TEXT("Weather"), TEXT("Music") };
	for (int32 C = 0; C < static_cast<int32>(EWWAudioCategory::Count); ++C)
	{
		AddSlider(SettingRow(Box, Labels[C]), GChannelIds[C], 0.f, 1.f, 0.05f, [this, C](float V)
		{
			if (AWWAudioDirector* A = MixerOf(this)) { A->SetCategoryVolume(static_cast<EWWAudioCategory>(C), V); }
		});
	}
	AddTo(Box, Text(T, TEXT("Surroundings are birds, wind, water and footsteps. In the world, O opens the same mixer (arrow keys pick and set a channel)."), 15, InkFaint, true, TEXT("Italic")), FMargin(0.f, 16.f, 0.f, 0.f));
	return Box;
}

UWidget* UWWMenuWidget::BuildControlsTab()
{
	UWidgetTree* T = WidgetTree;
	UHorizontalBox* Columns = T->ConstructWidget<UHorizontalBox>();
	UVerticalBox* Box = T->ConstructWidget<UVerticalBox>();
	AddTo(Columns, Box, FMargin(0.f, 0.f, 30.f, 0.f));
	AddSlider(SettingRow(Box, TEXT("Mouse speed")), TEXT("MouseSpeed"), 0.25f, 3.f, 0.05f, [](float V) { WWSettings::SetMouseSpeed(V); });
	UPanelWidget* InvertRow = SettingRow(Box, TEXT("Invert mouse"));
	UCheckBox* Invert = TickBox(T);
	AddTo(InvertRow, Invert, FMargin(0.f, 0.f, 12.f, 0.f));
	AddTo(InvertRow, Text(T, TEXT("pushing the mouse forward looks down"), 16, InkFaint, false, TEXT("Italic")));
	Ticks.Add(TEXT("InvertY"), Invert);
	UWWUIRelay* InvertRelay = Relay();
	InvertRelay->OnCheck = [this](bool bOn) { if (!bRefreshing) { WWSettings::SetInvertY(bOn); Refresh(); } };
	Invert->OnCheckStateChanged.AddDynamic(InvertRelay, &UWWUIRelay::Checked);

	AddTo(Box, Text(T, TEXT("Keys"), 22, Rubric, false, TEXT("Bold")), FMargin(0.f, 18.f, 0.f, 4.f));
	UScrollBox* Scroll = T->ConstructWidget<UScrollBox>();
	AddTo(Box, Scroll, FMargin(0.f), true);
	static const TCHAR* Keys[][2] = {
		{ TEXT("W A S D, mouse"), TEXT("walk, look") }, { TEXT("Shift / Space"), TEXT("run / jump") }, { TEXT("F"), TEXT("fly (Space up, Ctrl down)") },
		{ TEXT("X"), TEXT("blink to where you look") }, { TEXT("V"), TEXT("first or third person") },
		{ TEXT("1 to 7"), TEXT("spells: Shape the Land, Growth, Conjure, Levitate, Summon, Elements, Enchant") },
		{ TEXT("Left / right button"), TEXT("cast / the other way (lower, clear, dismiss)") }, { TEXT("Mouse wheel"), TEXT("brush size, piece, distance") },
		{ TEXT("Tab"), TEXT("build menu, or the spell's next mode") }, { TEXT("R"), TEXT("use: doors, levers, chests, mysteries") },
		{ TEXT("Q E / Z C"), TEXT("turn / resize what you build") }, { TEXT("B"), TEXT("study what is in front of you") },
		{ TEXT("J"), TEXT("grimoire") }, { TEXT("I / P / U"), TEXT("wardrobe / mirror (your look) / satchel") },
		{ TEXT("H"), TEXT("ask for a hint") }, { TEXT("T, [ ]"), TEXT("an hour on, slower / faster time") },
		{ TEXT("O"), TEXT("sound mixer") }, { TEXT("F5 / F6 / F7"), TEXT("save / load / new world") }, { TEXT("F8"), TEXT("graphics quality") },
		{ TEXT("Esc"), TEXT("close a panel, or this menu") },
	};
	UVerticalBox* KeyList = T->ConstructWidget<UVerticalBox>();
	Scroll->AddChild(KeyList);
	for (const auto& K : Keys)
	{
		UHorizontalBox* Row = T->ConstructWidget<UHorizontalBox>();
		AddTo(KeyList, Row, FMargin(0.f, 2.f));
		USizeBox* KeyBox = T->ConstructWidget<USizeBox>();
		KeyBox->SetWidthOverride(230.f);
		KeyBox->AddChild(Text(T, K[0], 16, Rubric, false, TEXT("Bold")));
		AddTo(Row, KeyBox);
		AddTo(Row, Text(T, K[1], 16, Ink, true), FMargin(0.f), true);
	}
	return Columns;
}

UWidget* UWWMenuWidget::BuildNewWorld()
{
	UWidgetTree* T = WidgetTree;
	UBorder* Cover = Panel(T, FLinearColor(Leather.R, Leather.G, Leather.B, 0.95f), 14.f, FMargin(40.f, 36.f));
	UVerticalBox* Body = T->ConstructWidget<UVerticalBox>();
	Cover->AddChild(Body);
	AddTo(Body, Text(T, TEXT("A new world"), 44, Gold, false, TEXT("Bold")));
	AddTo(Body, Text(T, TEXT("The land is woven afresh from a seed: new hills, rivers, woods and mysteries. The world you have now stays in its save until you save over it."), 17, Parchment, true, TEXT("Italic")), FMargin(0.f, 4.f, 0.f, 22.f));
	AddTo(Body, Text(T, TEXT("Who walks into it?"), 24, Parchment, false, TEXT("Bold")), FMargin(0.f, 0.f, 0.f, 10.f));
	UHorizontalBox* WhoRow = T->ConstructWidget<UHorizontalBox>();
	AddTo(Body, WhoRow, FMargin(0.f, 0.f, 0.f, 8.f));
	auto Choose = [this](EWWWho Chosen) { Who = Chosen; bLookPreviewed = true; if (OnPreviewLook) { OnPreviewLook(Chosen); } Refresh(); };
	// Ashroad, the first of the named wizards, when his files are installed.
	const bool bAshroad = UWWDresserComponent::HasNamedFiles(TEXT("Ashroad"));
	AddButton(WhoRow, TEXT("Man"), TEXT("A man"), 24, true, false, [Choose]() { Choose(EWWWho::Man); }, FMargin(0.f, 0.f, 10.f, 0.f), true);
	AddButton(WhoRow, TEXT("Woman"), TEXT("A woman"), 24, true, false, [Choose]() { Choose(EWWWho::Woman); }, FMargin(0.f, 0.f, bAshroad ? 10.f : 0.f, 0.f), true);
	if (bAshroad)
	{
		AddButton(WhoRow, TEXT("Ashroad"), TEXT("Ashroad"), 24, true, false, [Choose]() { Choose(EWWWho::Ashroad); }, FMargin(0.f), true);
	}
	WhoLine = Text(T, TEXT(""), 17, Parchment * FLinearColor(1.f, 1.f, 1.f, 0.8f), true, TEXT("Italic"));
	AddTo(Body, WhoLine, FMargin(0.f, 0.f, 0.f, 22.f));

	UHorizontalBox* SeedRow = T->ConstructWidget<UHorizontalBox>();
	AddTo(Body, SeedRow, FMargin(0.f, 0.f, 0.f, 26.f));
	AddTo(SeedRow, Text(T, TEXT("Seed"), 20, Parchment, false, TEXT("Bold")), FMargin(0.f, 0.f, 12.f, 0.f));
	SeedBox = LineBox(T, TEXT(""), TEXT("a number"), 18);
	USizeBox* SeedSize = T->ConstructWidget<USizeBox>();
	SeedSize->SetWidthOverride(180.f);
	SeedSize->AddChild(SeedBox);
	AddTo(SeedRow, SeedSize, FMargin(0.f, 0.f, 10.f, 0.f));
	AddButton(SeedRow, TEXT("Another"), TEXT("Another"), 18, true, false, [this]()
	{
		SeedBox->SetText(FText::AsNumber(FMath::RandRange(1, 999999), &FNumberFormattingOptions::DefaultNoGrouping()));
	}, FMargin(0.f));

	AddButton(Body, TEXT("Weave"), TEXT("Weave the world"), 26, false, true, [this]()
	{
		int32 Seed = 0;
		const FString Typed = SeedBox->GetText().ToString().TrimStartAndEnd();
		if (!Typed.IsNumeric() || !LexTryParseString(Seed, *Typed) || Seed <= 0) { Seed = FMath::RandRange(1, 999999); }
		bLookPreviewed = false;
		if (OnWeave) { OnWeave(Seed, Who); }
	});
	AddButton(Body, TEXT("NewWorldBack"), TEXT("Back"), 20, true, false, [this]() { Back(); }, FMargin(0.f));
	USpacer* Push = T->ConstructWidget<USpacer>();
	AddTo(Body, Push, FMargin(0.f), true);
	AddTo(Body, Text(T, TEXT("The look can be changed at any time in the world: P opens the mirror (face, body, hair), I the wardrobe."), 15, Parchment * FLinearColor(1.f, 1.f, 1.f, 0.7f), true, TEXT("Italic")));
	return LeftColumn(T, Cover, 620.f);
}

UWidget* UWWMenuWidget::BuildCredits()
{
	UWidgetTree* T = WidgetTree;
	UBorder* Cover = Panel(T, Leather, 14.f, FMargin(14.f));
	UBorder* Paper = Panel(T, Parchment, 8.f, FMargin(44.f, 30.f));
	Cover->AddChild(Paper);
	UVerticalBox* Body = T->ConstructWidget<UVerticalBox>();
	Paper->AddChild(Body);
	AddTo(Body, Text(T, TEXT("Credits"), 36, Rubric, false, TEXT("Bold")), FMargin(0.f, 0.f, 0.f, 12.f));
	UScrollBox* Scroll = T->ConstructWidget<UScrollBox>();
	AddTo(Body, Scroll, FMargin(0.f), true);
	UVerticalBox* List = T->ConstructWidget<UVerticalBox>();
	Scroll->AddChild(List);
	static const TCHAR* Lines[][2] = {
		{ TEXT("Arcane Realms: The Worldweaver"), TEXT("A wizard's sandbox, made with Unreal Engine 5.") },
		{ TEXT("The wizard"), TEXT("A MakeHuman body (CC0), shaped and fitted with MPFB in Blender; clothes cut by the game's own tailoring.") },
		{ TEXT("Ashroad"), TEXT("His body and face: the MakeHuman body with MakeHuman face targets (CC0), his face painted from his portrait; hair, beard and moustache grown as strands in Blender. His mantle, robes, hat and boots are MACHINE-GENERATED: made with Tencent Hunyuan3D-2 (Tencent Hunyuan 3D 2.0 Community License) from his character sheet, painted with the sheet and fitted in Blender.") },
		{ TEXT("Ground, stone, wood and plants"), TEXT("Scanned surfaces and models from Poly Haven and ambientCG, all CC0.") },
		{ TEXT("Music"), TEXT("Medieval Exploration and Fantasy Rising Moon by RandomMind (CC0), from OpenGameArt.") },
		{ TEXT("Sounds"), TEXT("Recordings by OpenGameArt contributors, all CC0: rubberduck, qubodup, Corsica_S, pyranostudios, isaiah658, TinyWorlds, BMacZero, StarNinjas, Wolfgang_, mieki256, PagDev, JaggedStone, Bashar3A, themightyglider, Thimras, bonebrah, pauliuw, LokiF, artisticdude, Ogrebane, AntumDeluge, SketchMan3 and others. Trimmed, levelled and layered for the game.") },
		{ TEXT("Tawny owl"), TEXT("W.carter, Wikimedia Commons, CC BY 4.0.") },
		{ TEXT("Fonts"), TEXT("The engine's own Roboto (Apache 2.0).") },
		{ TEXT("Full lists"), TEXT("docs/AUDIO_CREDITS.md and docs/ASSET_REGISTRY.md in the game's folder.") },
	};
	for (const auto& L : Lines)
	{
		AddTo(List, Text(T, L[0], 20, Rubric, false, TEXT("Bold")), FMargin(0.f, 8.f, 0.f, 2.f));
		AddTo(List, Text(T, L[1], 17, Ink, true));
	}
	UHorizontalBox* Bottom = T->ConstructWidget<UHorizontalBox>();
	AddTo(Body, Bottom, FMargin(0.f, 12.f, 0.f, 0.f));
	AddTo(Bottom, Text(T, TEXT("Esc goes back."), 15, InkFaint), FMargin(0.f), true);
	AddButton(Bottom, TEXT("CreditsBack"), TEXT("Back"), 20, false, true, [this]() { Back(); }, FMargin(0.f));
	return Centred(T, Cover, 1000.f, 760.f);
}

void UWWMenuWidget::Open(EKind InKind, bool bInHasSave)
{
	if (!WidgetTree || !WidgetTree->RootWidget)
	{
		TakeWidget();
	}
	Kind = InKind;
	bHasSave = bInHasSave;
	Who = EWWWho::Man;
	bLookPreviewed = false;
	SetStatus(FString());
	SeedBox->SetText(FText::AsNumber(FMath::RandRange(1, 999999), &FNumberFormattingOptions::DefaultNoGrouping()));
	ShowTab(ETab::Display);
	ShowPage(EPage::Main);
}

void UWWMenuWidget::ShowPage(EPage InPage)
{
	if (InPage == EPage::NewWorld && Kind != EKind::Title)
	{
		InPage = EPage::Main;
	}
	Page = InPage;
	Pages->SetActiveWidgetIndex(static_cast<int32>(Page));
	TitleOrPause->SetActiveWidgetIndex(Kind == EKind::Title ? 0 : 1);
	if (Page == EPage::NewWorld && !bLookPreviewed && OnPreviewLook)
	{
		bLookPreviewed = true;
		OnPreviewLook(Who);
	}
	Refresh();
}

void UWWMenuWidget::ShowTab(ETab InTab)
{
	Tab = InTab;
	Tabs->SetActiveWidgetIndex(static_cast<int32>(Tab));
	Refresh();
}

void UWWMenuWidget::Back()
{
	if (Page == EPage::NewWorld && bLookPreviewed)
	{
		bLookPreviewed = false;
		if (OnCancelLook) { OnCancelLook(); }
	}
	if (Page != EPage::Main)
	{
		ShowPage(EPage::Main);
	}
	else if (Kind == EKind::Pause && OnResume)
	{
		OnResume();
	}
}

bool UWWMenuWidget::HandleKey(const FKey& Key)
{
	if (Key == EKeys::Escape)
	{
		Back();
		return true;
	}
	return false;
}

void UWWMenuWidget::Refresh()
{
	if (!Pages)
	{
		return;
	}
	TGuardValue<bool> Guard(bRefreshing, true);
	if (ContinueLabel)
	{
		ContinueLabel->SetText(FText::FromString(bHasSave ? TEXT("Continue") : TEXT("Begin")));
	}
	if (UButton* B = GetButton(TEXT("Display"))) { StyleButton(B, false, Tab == ETab::Display); }
	if (UButton* B = GetButton(TEXT("Sound"))) { StyleButton(B, false, Tab == ETab::Sound); }
	if (UButton* B = GetButton(TEXT("Controls"))) { StyleButton(B, false, Tab == ETab::Controls); }
	for (int32 P = 0; P < UE_ARRAY_COUNT(GPresetIds); ++P)
	{
		if (UButton* B = GetButton(GPresetIds[P])) { StyleButton(B, false, static_cast<int32>(WWGraphics::Current()) == P); }
	}
	for (int32 I = 0; I < UE_ARRAY_COUNT(GWindowIds); ++I)
	{
		if (UButton* B = GetButton(GWindowIds[I])) { StyleButton(B, false, WWSettings::WindowModes()[I] == WWSettings::GetWindowMode()); }
	}
	const FIntPoint Res = WWSettings::GetResolution();
	if (UTextBlock* V = Shown.FindRef(TEXT("Resolution"))) { V->SetText(FText::FromString(FString::Printf(TEXT("%d x %d"), Res.X, Res.Y))); }
	if (UButton* B = GetButton(TEXT("ResPrev"))) { B->SetIsEnabled(WWSettings::GetWindowMode() != EWindowMode::WindowedFullscreen); }
	if (UButton* B = GetButton(TEXT("ResNext"))) { B->SetIsEnabled(WWSettings::GetWindowMode() != EWindowMode::WindowedFullscreen); }
	if (UTextBlock* V = Shown.FindRef(TEXT("FrameLimit"))) { V->SetText(FText::FromString(FrameLimitText(WWSettings::GetFrameLimit()))); }
	if (UCheckBox* C = Ticks.FindRef(TEXT("VSync"))) { C->SetIsChecked(WWSettings::GetVSync()); }
	const WWSettings::FControls& Controls = WWSettings::Controls();
	auto SetSlider = [this](FName Id, float Value, const FString& Text)
	{
		if (USlider* S = Sliders.FindRef(Id)) { S->SetValue(Value); }
		if (UTextBlock* V = Shown.FindRef(Id)) { V->SetText(FText::FromString(Text)); }
	};
	SetSlider(TEXT("FieldOfView"), Controls.FieldOfView, FString::Printf(TEXT("%.0f degrees"), Controls.FieldOfView));
	SetSlider(TEXT("MouseSpeed"), Controls.MouseSpeed, Percent(Controls.MouseSpeed));
	if (UCheckBox* C = Ticks.FindRef(TEXT("InvertY"))) { C->SetIsChecked(Controls.bInvertY); }
	if (const AWWAudioDirector* A = MixerOf(this))
	{
		SetSlider(TEXT("Master"), A->GetMasterVolume(), Percent(A->GetMasterVolume()));
		for (int32 C = 0; C < static_cast<int32>(EWWAudioCategory::Count); ++C)
		{
			const float V = A->GetCategoryVolume(static_cast<EWWAudioCategory>(C));
			SetSlider(GChannelIds[C], V, Percent(V));
		}
	}
	if (UButton* B = GetButton(TEXT("Man"))) { StyleButton(B, true, Who == EWWWho::Man); }
	if (UButton* B = GetButton(TEXT("Woman"))) { StyleButton(B, true, Who == EWWWho::Woman); }
	if (UButton* B = GetButton(TEXT("Ashroad"))) { StyleButton(B, true, Who == EWWWho::Ashroad); }
	if (WhoLine)
	{
		WhoLine->SetText(FText::FromString(Who == EWWWho::Woman
			? TEXT("A young witch with long copper hair, in a midnight travelling robe and a wide-brimmed hat.")
			: Who == EWWWho::Ashroad
			? TEXT("Ashroad, an old wandering wizard: long grey hair and a braided beard, a patched charcoal mantle over grey robes, a crooked felt hat.")
			: TEXT("A bearded wizard with his hair cut short, in a midnight travelling robe and a pointed hat.")));
	}
}

FReply UWWMenuWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	SetFocus();
	return FReply::Handled();
}

FReply UWWMenuWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (SeedBox && SeedBox->HasKeyboardFocus() && Key != EKeys::Escape)
	{
		return Super::NativeOnPreviewKeyDown(Geometry, Event);
	}
	if (HandleKey(Key))
	{
		return FReply::Handled();
	}
	if (Key == EKeys::Enter && Kind == EKind::Pause && Page == EPage::Main)
	{
		if (OnQuit) { OnQuit(true); }
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

void UWWMenuWidget::SetStatus(const FString& Status)
{
	StatusText = Status;
	for (UTextBlock* Line : StatusLines)
	{
		if (Line)
		{
			Line->SetText(FText::FromString(Status));
			Line->SetVisibility(Status.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		}
	}
}

UButton* UWWMenuWidget::GetButton(FName Id) const
{
	const TObjectPtr<UButton>* Found = Buttons.Find(Id);
	return Found ? Found->Get() : nullptr;
}

USlider* UWWMenuWidget::GetSlider(FName Id) const
{
	const TObjectPtr<USlider>* Found = Sliders.Find(Id);
	return Found ? Found->Get() : nullptr;
}

UCheckBox* UWWMenuWidget::GetTick(FName Id) const
{
	const TObjectPtr<UCheckBox>* Found = Ticks.Find(Id);
	return Found ? Found->Get() : nullptr;
}

FString UWWMenuWidget::GetShown(FName Id) const
{
	const TObjectPtr<UTextBlock>* Found = Shown.Find(Id);
	return Found && Found->Get() ? Found->Get()->GetText().ToString() : FString();
}
