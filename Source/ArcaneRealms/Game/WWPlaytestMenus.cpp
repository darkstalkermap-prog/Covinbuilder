// Arcane Realms: The Worldweaver
// The menus playtest:
//   -WWPlaytestSet=menus   The title screen, its settings, the new-world page and the pause menu, worked with the mouse
//                          as a player would (clicks and drags through Slate) and with the keys the game reads:
//                          the title opens with the wizard seen from the front and the world running behind it;
//                          Settings: dragging the master and music sliders sets the mixer, the mouse speed slider and
//                          the inverted-mouse tick change how the mouse looks round, the field-of-view slider changes
//                          the camera, a graphics level button changes the level; Esc goes back a page; Credits;
//                          New world: "A woman" puts a woman's look on the wizard, "A man" a man's, "Ashroad" him, Back
//                          puts the old look back; weaving a world as a woman makes a new world with a woman in it;
//                          Esc in the world opens the pause menu and stops the world; Save saves; "Save and go to the
//                          title" shows the title with Continue; Continue goes back; every setting is put back as it
//                          was; Esc + Enter saves and quits.
#include "Game/WWPlaytest.h"

#include "ArcaneRealms.h"
#include "Audio/WWAudioDirector.h"
#include "Camera/CameraComponent.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/Slider.h"
#include "Engine/SkeletalMesh.h"
#include "Game/WWGameMode.h"
#include "Game/WWGraphics.h"
#include "Game/WWSettings.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Player/WWWizardCharacter.h"
#include "Textiles/WWDresser.h"
#include "Textiles/WWWardrobeComponent.h"
#include "UI/WWMenuWidget.h"
#include "World/WWTerrain.h"

namespace
{
	// The player's settings as they were: put back at the end (playtests share the settings file with the game).
	float GMnMaster = 1.f;
	float GMnMusic = 1.f;
	WWSettings::FControls GMnControls;
	WWGraphics::EPreset GMnPreset = WWGraphics::EPreset::High;
	FString GMnLook;
	int32 GMnSeed = 0;
	float GMnPitch = 0.f;
}

void AWWPlaytest::TickMenus(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	APlayerController* PC = Controller();
	AWWGameMode* Mode = AWWGameMode::Get(this);
	AWWAudioDirector* Audio = Mode ? Mode->GetAudio() : nullptr;
	if (!W || !PC || !Mode || !Audio || !W->GetWardrobe())
	{
		return;
	}
	SubClock += DeltaSeconds;
	UWWMenuWidget* M = W->GetMenuScreen();
	const bool bShown = M && M->IsInViewport();
	auto Fail = [this](const FString& Why) { Finish(false, Why); PhaseClock = 0.0; };
	auto Step = [this](int32 Next) { SubStep = Next; SubClock = 0.0; };
	auto Click = [&](FName Id) -> bool
	{
		UButton* B = M ? M->GetButton(Id) : nullptr;
		// A page just opened gets its place on the screen at its first paint, which can come late with the game window in
		// the background (seen once in a battery): wait for it, up to 3 s, before calling the click failed.
		if (B && SubClock < 3.0 && !UiPlaced(B))
		{
			return false;
		}
		if (!B || !UiClick(B)) { Fail(FString::Printf(TEXT("could not click \"%s\""), *Id.ToString())); return false; }
		return true;
	};
	// Drags a slider's handle from one end to a share of its length (the handle sits at the current value first).
	auto Drag = [&](FName Id, float To) -> bool
	{
		USlider* S = M ? M->GetSlider(Id) : nullptr;
		if (!S) { Fail(FString::Printf(TEXT("no slider \"%s\""), *Id.ToString())); return false; }
		const float From = (S->GetValue() - S->GetMinValue()) / FMath::Max(0.001f, S->GetMaxValue() - S->GetMinValue());
		TArray<FVector2D> Points;
		for (int32 I = 0; I <= 8; ++I)
		{
			Points.Add(FVector2D(FMath::Lerp(From, To, I / 8.f), 0.5f));
		}
		if (!UiDrag(S, Points)) { Fail(FString::Printf(TEXT("could not drag \"%s\""), *Id.ToString())); return false; }
		return true;
	};
	const FWWLook& Look = W->GetWardrobe()->GetLook();
	auto Who = [&]() { return FString::Printf(TEXT("body form %.2f, chest %.2f, %s hair, %s"), Look.Get(0), Look.Get(5),
		FWWLook::HairNames().IsValidIndex(Look.Hair) ? *FWWLook::HairNames()[Look.Hair] : TEXT("no"),
		Look.Beard >= 0 && FWWLook::BeardNames().IsValidIndex(Look.Beard) ? *(FWWLook::BeardNames()[Look.Beard] + TEXT(" beard")) : TEXT("no beard")); };

	switch (Phase)
	{
	case 0:
	{
		double Settle = 6.0;
		FParse::Value(FCommandLine::Get(), TEXT("WWPlaytestSettle="), Settle);
		if (PhaseClock < Settle)
		{
			return;
		}
		GMnMaster = Audio->GetMasterVolume();
		GMnMusic = Audio->GetCategoryVolume(EWWAudioCategory::Music);
		GMnControls = WWSettings::Controls();
		GMnPreset = WWGraphics::Current();
		GMnLook = Look.ToText();
		GMnSeed = Mode->GetTerrain()->GetSeed();
		Note(FString::Printf(TEXT("settings now: master %.2f, music %.2f, mouse %.2f, inverted %d, field of view %.0f, graphics %s; the wizard: %s"),
			GMnMaster, GMnMusic, GMnControls.MouseSpeed, GMnControls.bInvertY ? 1 : 0, GMnControls.FieldOfView, WWGraphics::Name(GMnPreset), *Who()));
		Check(!UWWWardrobeComponent::IsWomanLook(Look) && Look.Beard >= 0 && Look.Hair == 1,
			FString::Printf(TEXT("a first wizard is plainly a man: %s"), *Who()));
		W->OpenTitle(false);
		break;
	}
	case 1:
		if (bShown && PhaseClock > 1.5)
		{
			const float Facing = FMath::Abs(FRotator::NormalizeAxis(PC->GetControlRotation().Yaw - W->GetActorRotation().Yaw));
			Check(W->IsTitleOpen() && M->GetKind() == UWWMenuWidget::EKind::Title && M->GetPage() == UWWMenuWidget::EPage::Main
				&& PC->bShowMouseCursor && !UGameplayStatics::IsGamePaused(this) && Facing > 150.f,
				FString::Printf(TEXT("the title opens with the mouse, the world running, the camera at the wizard's front (%.0f degrees round)"), Facing));
		}
		else if (PhaseClock > 5.0)
		{
			Fail(TEXT("the title did not open"));
		}
		break;
	case 2:
		if (SubStep == 0)
		{
			if (Click(TEXT("Settings"))) { Step(1); }
		}
		else if (SubStep == 1 && SubClock > 0.5)
		{
			if (Click(TEXT("Sound"))) { Step(2); }
		}
		else if (SubStep == 2 && SubClock > 0.5)
		{
			Check(M->GetPage() == UWWMenuWidget::EPage::Settings && M->GetTab() == UWWMenuWidget::ETab::Sound,
				TEXT("Settings, then Sound, shows the sound page"));
		}
		break;
	case 3:
		if (SubStep == 0)
		{
			if (Drag(TEXT("Master"), 0.3f)) { Step(1); }
		}
		else if (SubStep == 1 && SubClock > 0.4)
		{
			if (Drag(TEXT("Music"), 0.6f)) { Step(2); }
		}
		else if (SubStep == 2 && SubClock > 0.6)
		{
			const float Master = Audio->GetMasterVolume(), Music = Audio->GetCategoryVolume(EWWAudioCategory::Music);
			Check(FMath::Abs(Master - 0.3f) < 0.12f && FMath::Abs(Music - 0.6f) < 0.12f && M->GetShown(TEXT("Master")) == FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Master * 100.f)),
				FString::Printf(TEXT("dragging the sliders sets the mixer: master %.2f (shown %s), music %.2f"), Master, *M->GetShown(TEXT("Master")), Music));
		}
		break;
	case 4:
		if (SubStep == 0)
		{
			if (Click(TEXT("Controls"))) { Step(1); }
		}
		else if (SubStep == 1 && SubClock > 0.5)
		{
			// The mouse speed slider runs 0.25 .. 3: 0.6 of the way is about 1.9.
			if (Drag(TEXT("MouseSpeed"), 0.6f)) { Step(2); }
		}
		else if (SubStep == 2 && SubClock > 0.4)
		{
			UCheckBox* Invert = M->GetTick(TEXT("InvertY"));
			if (!Invert || !UiClick(Invert)) { Fail(TEXT("could not tick \"Invert mouse\"")); break; }
			Step(3);
		}
		else if (SubStep == 3 && SubClock > 0.5)
		{
			const WWSettings::FControls& C = WWSettings::Controls();
			Check(C.MouseSpeed > 1.4f && C.MouseSpeed < 2.4f && C.bInvertY == !GMnControls.bInvertY,
				FString::Printf(TEXT("the mouse speed slider and the inverted-mouse tick change the controls (speed %.2f, inverted %d)"), C.MouseSpeed, C.bInvertY ? 1 : 0));
		}
		break;
	case 5:
		if (SubStep == 0)
		{
			if (Click(TEXT("Display"))) { Step(1); }
		}
		else if (SubStep == 1 && SubClock > 0.5)
		{
			// 60 .. 110 degrees: 0.8 of the way is 100.
			if (Drag(TEXT("FieldOfView"), 0.8f)) { Step(2); }
		}
		else if (SubStep == 2 && SubClock > 0.4)
		{
			const TCHAR* Other = GMnPreset == WWGraphics::EPreset::Medium ? TEXT("Low") : TEXT("Medium");
			if (Click(Other)) { Step(3); }
		}
		else if (SubStep == 3 && SubClock > 1.0)
		{
			const UCameraComponent* Cam = W->FindComponentByClass<UCameraComponent>();
			const float Fov = Cam ? Cam->FieldOfView : 0.f;
			const WWGraphics::EPreset Now = WWGraphics::Current();
			Check(Fov > 93.f && Fov < 107.f && FMath::IsNearlyEqual(Fov, WWSettings::Controls().FieldOfView, 0.5f) && Now != GMnPreset
				&& M->GetShown(TEXT("Resolution")).Contains(TEXT(" x ")),
				FString::Printf(TEXT("the field-of-view slider sets the camera (%.0f degrees), a graphics button sets the level (%s), the resolution reads %s"),
					Fov, WWGraphics::Name(Now), *M->GetShown(TEXT("Resolution"))));
		}
		break;
	case 6:
		if (SubStep == 0)
		{
			Tap(EKeys::Escape);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.6)
		{
			if (M->GetPage() != UWWMenuWidget::EPage::Main) { Fail(TEXT("Esc did not go back from the settings")); break; }
			if (Click(TEXT("Credits"))) { Step(2); }
		}
		else if (SubStep == 2 && SubClock > 0.6)
		{
			const bool bCredits = M->GetPage() == UWWMenuWidget::EPage::Credits;
			Tap(EKeys::Escape);
			Step(bCredits ? 3 : 4);
		}
		else if (SubStep >= 3 && SubClock > 0.6)
		{
			Check(SubStep == 3 && M->GetPage() == UWWMenuWidget::EPage::Main && W->IsTitleOpen(),
				TEXT("Esc goes back from the settings to the title; Credits opens the credits, Esc goes back"));
		}
		break;
	case 7:
		if (SubStep == 0)
		{
			if (Click(TEXT("NewWorld"))) { Step(1); }
		}
		else if (SubStep == 1 && SubClock > 0.8)
		{
			if (M->GetPage() != UWWMenuWidget::EPage::NewWorld || UWWWardrobeComponent::IsWomanLook(Look)) { Fail(TEXT("New world did not open its page with a man")); break; }
			if (Click(TEXT("Woman"))) { Step(2); }
		}
		else if (SubStep == 2 && SubClock > 1.5)
		{
			// A frame of her from the front is taken here (the frames run all along).
			const UWWDresserComponent* Dresser = W->GetDresser();
			const bool bWoman = UWWWardrobeComponent::IsWomanLook(Look) && Look.Beard < 0 && Look.Get(5) > 0.3f && M->IsWoman();
			// Her body is shorter and her head smaller: the hat must come down onto it (it floated 14 cm up before).
			const bool bHatFits = Dresser && Dresser->GetHeadDrop() > 10.f && Dresser->GetHeadScale() < 0.95f;
			Note(FString::Printf(TEXT("\"A woman\": %s; her hat set %.1f cm lower, at %.0f%%"), *Who(),
				Dresser ? Dresser->GetHeadDrop() : 0.f, Dresser ? Dresser->GetHeadScale() * 100.f : 0.f));
			if (!bWoman || !bHatFits) { Fail(TEXT("\"A woman\" did not put a woman's look on the wizard, with her hat on her head")); break; }
			if (Click(TEXT("Man"))) { Step(3); }
		}
		else if (SubStep == 3 && SubClock > 1.5)
		{
			Note(FString::Printf(TEXT("\"A man\": %s"), *Who()));
			if (UWWWardrobeComponent::IsWomanLook(Look) || Look.Beard < 0) { Fail(TEXT("\"A man\" did not put a man's look back on")); break; }
			// Ashroad too, when his files are installed (his own playtest looks at him closely).
			if (M->GetButton(TEXT("Ashroad"))) { if (Click(TEXT("Ashroad"))) { Step(5); } }
			else if (Click(TEXT("NewWorldBack"))) { Step(4); }
		}
		else if (SubStep == 5 && SubClock > 3.0)
		{
			const UWWDresserComponent* Dresser = W->GetDresser();
			const USkeletalMeshComponent* Body = Dresser ? Dresser->GetBody() : nullptr;
			const FString Mesh = Body && Body->GetSkeletalMeshAsset() ? Body->GetSkeletalMeshAsset()->GetName() : FString();
			Note(FString::Printf(TEXT("\"Ashroad\": %s, body %s"), Dresser ? *Dresser->GetNamed().ToString() : TEXT("-"), *Mesh));
			if (!Dresser || Dresser->GetNamed() != FName(TEXT("Ashroad")) || Mesh != TEXT("SKM_Ashroad_Body")) { Fail(TEXT("\"Ashroad\" did not put him on the wizard")); break; }
			if (Click(TEXT("NewWorldBack"))) { Step(4); }
		}
		else if (SubStep == 4 && SubClock > 0.8)
		{
			const UWWDresserComponent* Dresser = W->GetDresser();
			const USkeletalMeshComponent* Body = Dresser ? Dresser->GetBody() : nullptr;
			const bool bShared = Dresser && Dresser->GetNamed().IsNone() && Body && Body->GetSkeletalMeshAsset() && Body->GetSkeletalMeshAsset()->GetName() == TEXT("SKM_Human_Body");
			Check(M->GetPage() == UWWMenuWidget::EPage::Main && Look.ToText() == GMnLook && bShared,
				TEXT("on the new-world page \"A woman\" shows a woman, \"A man\" a man, \"Ashroad\" Ashroad, and Back puts the wizard's own look and body back"));
		}
		break;
	case 8:
		if (SubStep == 0)
		{
			if (Click(TEXT("NewWorld"))) { Step(1); }
		}
		else if (SubStep == 1 && SubClock > 0.6)
		{
			if (Click(TEXT("Woman"))) { Step(2); }
		}
		else if (SubStep == 2 && SubClock > 0.6)
		{
			if (Click(TEXT("Weave"))) { Step(3); }
		}
		else if (SubStep == 3 && SubClock > 3.0)
		{
			const int32 Seed = Mode->GetTerrain()->GetSeed();
			Note(FString::Printf(TEXT("woven: seed %d (was %d); the wizard: %s"), Seed, GMnSeed, *Who()));
			Check(!W->IsTitleOpen() && !bShown && !PC->bShowMouseCursor && Seed != GMnSeed && UWWWardrobeComponent::IsWomanLook(Look) && Look.Beard < 0,
				TEXT("weaving a world as a woman: the title closes on a new world with a woman in it"));
		}
		break;
	case 9:
		// The mouse with the inverted tick on: pushing it forward (up the screen) looks down.
		if (SubStep == 0)
		{
			GMnPitch = FRotator::NormalizeAxis(PC->GetControlRotation().Pitch);
			Step(1);
		}
		else if (SubStep == 1)
		{
			MouseMove(0.f, 6.f);
			if (SubClock > 0.4) { Step(2); }
		}
		else if (SubStep == 2 && SubClock > 0.3)
		{
			const float Pitch = FRotator::NormalizeAxis(PC->GetControlRotation().Pitch);
			const bool bInverted = WWSettings::Controls().bInvertY;
			Check(bInverted ? Pitch < GMnPitch - 2.f : Pitch > GMnPitch + 2.f,
				FString::Printf(TEXT("with the mouse %s, pushing it forward looks %s (pitch %.1f -> %.1f)"),
					bInverted ? TEXT("inverted") : TEXT("as normal"), bInverted ? TEXT("down") : TEXT("up"), GMnPitch, Pitch));
		}
		break;
	case 10:
		if (SubStep == 0)
		{
			Tap(EKeys::Escape);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.8)
		{
			if (!bShown || !W->IsPauseMenuOpen() || !UGameplayStatics::IsGamePaused(this) || M->GetKind() != UWWMenuWidget::EKind::Pause)
			{
				Fail(TEXT("Esc in the world did not open the pause menu with the world stopped"));
				break;
			}
			if (Click(TEXT("Save"))) { Step(2); }
		}
		else if (SubStep == 2 && SubClock > 1.0)
		{
			Check(M->GetStatus() == TEXT("The world is saved."),
				FString::Printf(TEXT("Esc opens the pause menu and stops the world; Save saves (\"%s\")"), *M->GetStatus()));
		}
		break;
	case 11:
		if (SubStep == 0)
		{
			if (Click(TEXT("ToTitle"))) { Step(1); }
		}
		else if (SubStep == 1 && SubClock > 1.0)
		{
			UButton* Continue = M->GetButton(TEXT("Continue"));
			if (!W->IsTitleOpen() || UGameplayStatics::IsGamePaused(this) || !Continue) { Fail(TEXT("\"Save and go to the title\" did not show the title")); break; }
			if (UiClick(Continue)) { Step(2); } else { Fail(TEXT("could not click Continue")); }
		}
		else if (SubStep == 2 && SubClock > 1.0)
		{
			Check(!W->IsTitleOpen() && !bShown && !PC->bShowMouseCursor && !UGameplayStatics::IsGamePaused(this),
				TEXT("\"Save and go to the title\" saves and shows the title; Continue goes back into the world"));
		}
		break;
	case 12:
	{
		// Every setting back as the player had it.
		Audio->SetMasterVolume(GMnMaster);
		Audio->SetCategoryVolume(EWWAudioCategory::Music, GMnMusic);
		WWSettings::SetMouseSpeed(GMnControls.MouseSpeed);
		WWSettings::SetInvertY(GMnControls.bInvertY);
		WWSettings::SetFieldOfView(GMnControls.FieldOfView);
		WWGraphics::Apply(GMnPreset);
		const WWSettings::FControls& C = WWSettings::Controls();
		Check(FMath::IsNearlyEqual(Audio->GetMasterVolume(), GMnMaster) && FMath::IsNearlyEqual(C.MouseSpeed, GMnControls.MouseSpeed)
			&& C.bInvertY == GMnControls.bInvertY && FMath::IsNearlyEqual(C.FieldOfView, GMnControls.FieldOfView) && WWGraphics::Current() == GMnPreset,
			TEXT("every setting put back as it was"));
		break;
	}
	case 13:
		if (SubStep == 0)
		{
			Note(FString::Printf(TEXT("%d checks passed, %d failed; Esc then Enter to save and quit"), Passed, Failures));
			Tap(EKeys::Escape);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.8)
		{
			if (!W->IsPauseMenuOpen()) { Fail(TEXT("Esc did not open the pause menu the second time")); break; }
			Finish(Failures == 0, FString::Printf(TEXT("%d checks passed, %d failed"), Passed, Failures));
			Tap(EKeys::Enter);
			Step(2);
		}
		break;
	default:
		break;
	}
}
