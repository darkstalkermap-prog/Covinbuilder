// Arcane Realms: The Worldweaver
// The Ashroad playtests:
//   -WWPlaytestSet=ashroad      The title's New world page with the mouse: "Ashroad" puts him on the wizard (his own body,
//                               face, painted skin, strand hair, beard and moustache, his mantle and robes, hat and boots over
//                               dark wool trousers); weaving a world keeps him; he walks; in the wardrobe (I, Enter) his robes
//                               come off and a linen tunic goes on and back; in the mirror (P) another skin, hair or beard
//                               replaces his (his brows stay) and going back brings his own; first person (V) hides all of him from his own eyes;
//                               Esc + Enter saves and quits.
//   -WWPlaytestSet=ashroadload  The save brings him back as himself, dressed as he was.
#include "Game/WWPlaytest.h"

#include "ArcaneRealms.h"
#include "Components/Button.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture.h"
#include "Game/WWGameMode.h"
#include "GameFramework/PlayerController.h"
#include "GroomComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/WWWizardCharacter.h"
#include "Textiles/WWDresser.h"
#include "Textiles/WWWardrobeComponent.h"
#include "UI/WWMenuWidget.h"
#include "World/WWTerrain.h"

namespace
{
	const FName GAshroadName(TEXT("Ashroad"));
	int32 GAsSeed = 0;
	double GAsWalkSeconds = 0.0;
	int32 GAsWalkFrames = 0;

	FString ShownMesh(const USkeletalMeshComponent* C)
	{
		return C && C->IsVisible() && C->GetSkeletalMeshAsset() ? C->GetSkeletalMeshAsset()->GetName() : FString(TEXT("-"));
	}

	/** The picture on his body's skin material (his own is T_Ashroad_Skin_D). */
	FString SkinPicture(const USkeletalMeshComponent* Body)
	{
		for (int32 I = 0; Body && I < Body->GetNumMaterials(); ++I)
		{
			const UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Body->GetMaterial(I));
			UTexture* Tex = nullptr;
			if (MID && MID->GetMaterial() && MID->GetMaterial()->GetName().Contains(TEXT("Skin"))
				&& MID->GetTextureParameterValue(FHashedMaterialParameterInfo(TEXT("SkinTexture")), Tex) && Tex)
			{
				return Tex->GetName();
			}
		}
		return TEXT("-");
	}

	/** Is Ashroad on the wizard as the game dresses him? Say: what is on him, for the result. bClothes: his own clothes too. */
	bool AshroadOn(const AWWWizardCharacter* W, FString& Say, bool bClothes = true)
	{
		const UWWDresserComponent* D = W ? W->GetDresser() : nullptr;
		const USkeletalMeshComponent* Body = D ? D->GetBody() : nullptr;
		if (!Body)
		{
			Say = TEXT("no dresser");
			return false;
		}
		int32 Strands = 0;
		for (int32 I = 0; I < 4; ++I)
		{
			const UGroomComponent* G = D->GetNamedGroom(I);
			Strands += G && G->IsVisible() && G->GroomAsset ? 1 : 0;
		}
		const UGroomComponent* Hair = D->GetNamedGroom(0);
		const bool bBound = Hair && Hair->GetAttachSocketName().IsNone() && Hair->BindingAsset;
		int32 Pieces = 0;
		for (const USkeletalMeshComponent* P : D->GetNamedParts()) { Pieces += P && P->IsVisible() ? 1 : 0; }
		const float Face = Body->GetMorphTarget(TEXT("AshroadFace"));
		const FString BodyMesh = ShownMesh(Body);
		const FString Skin = SkinPicture(Body);
		const FString Outer = ShownMesh(D->GetGarment(WWTextiles::SlotOuter)), Hat = ShownMesh(D->GetGarment(WWTextiles::SlotHead));
		const FString Feet = ShownMesh(D->GetGarment(WWTextiles::SlotFeet)), Legs = ShownMesh(D->GetGarment(WWTextiles::SlotLegs));
		Say = FString::Printf(TEXT("%s; body %s, face morph %.2f, skin %s; %d of 4 strand grooms shown (hair %s), %d braid; outer %s, hat %s, feet %s, legs %s"),
			*D->GetNamed().ToString(), *BodyMesh, Face, *Skin, Strands, bBound ? TEXT("bound to his skin") : TEXT("NOT bound"), Pieces, *Outer, *Hat, *Feet, *Legs);
		const bool bHim = D->GetNamed() == GAshroadName && BodyMesh == TEXT("SKM_Ashroad_Body") && Face > 0.99f && Skin == TEXT("T_Ashroad_Skin_D")
			&& Strands == 4 && bBound && Pieces == 1;
		return bHim && (!bClothes || (Outer == TEXT("SKM_Ashroad_Robes") && Hat == TEXT("SKM_Ashroad_OHat") && Feet == TEXT("SKM_Ashroad_OBoots")
			&& Legs == TEXT("SKM_Garment_Trousers")));
	}

	/** The card hair the wizard wears and the material it is drawn with ("SKM_Hair_Long with MI_WW_Hair_Long"). */
	FString CardHair(const AWWWizardCharacter* W)
	{
		TArray<USkeletalMeshComponent*> Comps;
		W->GetComponents<USkeletalMeshComponent>(Comps);
		for (const USkeletalMeshComponent* C : Comps)
		{
			const FString Mesh = C && C->IsVisible() && C->GetSkeletalMeshAsset() ? C->GetSkeletalMeshAsset()->GetName() : FString();
			if (Mesh.StartsWith(TEXT("SKM_Hair_")))
			{
				const UMaterialInstance* MI = Cast<UMaterialInstance>(C->GetMaterial(0));
				return FString::Printf(TEXT("%s with %s"), *Mesh, MI && MI->Parent ? *MI->Parent->GetName() : TEXT("-"));
			}
		}
		return TEXT("-");
	}

	/** The line of the open panel whose label is Label (or holds it), or -1. */
	int32 FindRow(const UWWWardrobeComponent* Wardrobe, const FString& Label, bool bExact)
	{
		TArray<FWWPanelRow> Rows;
		FString Title, Help;
		Wardrobe->BuildRows(Rows, Title, Help);
		for (int32 I = 0; I < Rows.Num(); ++I)
		{
			if (Rows[I].bSelectable && (bExact ? Rows[I].Label == Label : Rows[I].Label.Contains(Label)))
			{
				return I;
			}
		}
		return -1;
	}

	int32 FindGarment(const UWWWardrobeComponent* Wardrobe, const FString& Name)
	{
		const WWTextiles::FInventory& Inv = Wardrobe->GetInventory();
		for (int32 I = 0; I < static_cast<int32>(Inv.Garments.size()); ++I)
		{
			if (FString(UTF8_TO_TCHAR(Inv.Garments[I].Name.c_str())) == Name) { return I; }
		}
		return -1;
	}
}

void AWWPlaytest::TickAshroad(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	APlayerController* PC = Controller();
	AWWGameMode* Mode = AWWGameMode::Get(this);
	if (!W || !PC || !Mode || !W->GetWardrobe() || !W->GetDresser() || !Mode->GetTerrain())
	{
		return;
	}
	SubClock += DeltaSeconds;
	UWWMenuWidget* M = W->GetMenuScreen();
	UWWWardrobeComponent* Wardrobe = W->GetWardrobe();
	UWWDresserComponent* D = W->GetDresser();
	const bool bShown = M && M->IsInViewport();
	auto Fail = [this](const FString& Why) { Finish(false, Why); PhaseClock = 0.0; };
	auto Step = [this](int32 Next) { SubStep = Next; SubClock = 0.0; };
	auto Click = [&](FName Id) -> bool
	{
		UButton* B = M ? M->GetButton(Id) : nullptr;
		// As in the menus set: a page just opened can be laid out late with the game window in the background.
		if (B && SubClock < 3.0 && !UiPlaced(B))
		{
			return false;
		}
		if (!B || !UiClick(B)) { Fail(FString::Printf(TEXT("could not click \"%s\""), *Id.ToString())); return false; }
		return true;
	};
	// Chooses a line of the open panel and presses Enter on it, as the keys do (Up/Down choose, Enter does).
	auto Press = [&](const FString& Label, bool bExact, const FKey& Key) -> bool
	{
		const int32 R = FindRow(Wardrobe, Label, bExact);
		if (R < 0) { Fail(FString::Printf(TEXT("no line \"%s\" in the panel"), *Label)); return false; }
		Wardrobe->SetSelectedRow(R);
		Tap(Key);
		return true;
	};
	FString Say;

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
		GAsSeed = Mode->GetTerrain()->GetSeed();
		Check(Wardrobe->GetWizard().IsNone() && D->GetNamed().IsNone() && UWWDresserComponent::HasNamedFiles(GAshroadName),
			TEXT("a fresh world starts with a wizard of the player's own making, and Ashroad's files are installed"));
		W->OpenTitle(false);
		break;
	}
	case 1:
		if (SubStep == 0 && bShown && PhaseClock > 1.5)
		{
			if (Click(TEXT("NewWorld"))) { Step(1); }
		}
		else if (SubStep == 1 && SubClock > 0.8)
		{
			if (!M->GetButton(TEXT("Ashroad"))) { Fail(TEXT("the New world page has no \"Ashroad\"")); break; }
			if (Click(TEXT("Ashroad"))) { Step(2); }
		}
		else if (SubStep == 2 && SubClock > 3.0)
		{
			// A frame of him from the front is taken here (the frames run all along; the camera faces him).
			const bool bOn = AshroadOn(W, Say);
			Note(FString::Printf(TEXT("\"Ashroad\": %s"), *Say));
			Check(bOn && M->GetWho() == EWWWho::Ashroad && Wardrobe->GetWizard() == GAshroadName,
				TEXT("\"Ashroad\" on the New world page puts him on the wizard: his body, face, skin, strand hair, beard and moustache, his own clothes"));
		}
		else if (PhaseClock > 15.0)
		{
			Fail(TEXT("the New world page did not open"));
		}
		break;
	case 2:
		if (SubStep == 0)
		{
			if (Click(TEXT("Weave"))) { Step(1); }
		}
		else if (SubStep == 1 && SubClock > 3.0)
		{
			const int32 Seed = Mode->GetTerrain()->GetSeed();
			const bool bOn = AshroadOn(W, Say);
			int32 WornCount = 0;
			const int32 Owned = static_cast<int32>(Wardrobe->GetInventory().Garments.size());
			for (int32 I = 0; I < Owned; ++I) { WornCount += Wardrobe->IsWorn(I) ? 1 : 0; }
			Note(FString::Printf(TEXT("woven: seed %d (was %d); %d garments, %d worn; %s"), Seed, GAsSeed, Owned, WornCount, *Say));
			Check(!W->IsTitleOpen() && !bShown && Seed != GAsSeed && bOn && Owned == 6 && WornCount == 4,
				TEXT("weaving a world as Ashroad: a new world with him in it, his robes, hat, boots and trousers worn, a spare tunic and belt"));
		}
		break;
	case 3:
		// He walks for a while (the frames show his hair and robes in motion).
		if (SubStep == 0)
		{
			Hold(EKeys::W);
			GAsWalkSeconds = 0.0;
			GAsWalkFrames = 0;
			Step(1);
		}
		else if (SubStep == 1)
		{
			GAsWalkSeconds += DeltaSeconds;
			++GAsWalkFrames;
			if (SubClock > 6.0)
			{
				Let(EKeys::W);
				Step(2);
			}
		}
		else if (SubStep == 2 && SubClock > 1.0)
		{
			const bool bOn = AshroadOn(W, Say);
			Note(FString::Printf(TEXT("walked %d frames, %.1f ms a frame on average (frames are being saved); %s"), GAsWalkFrames,
				GAsWalkFrames > 0 ? 1000.0 * GAsWalkSeconds / GAsWalkFrames : 0.0, *Say));
			Check(bOn, TEXT("he walks in the world as himself, every piece of him still on"));
		}
		break;
	case 4:
		// The wardrobe: his robes off and a linen tunic on, then back.
		if (SubStep == 0)
		{
			Tap(EKeys::I);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 1.2)
		{
			if (Wardrobe->GetPanel() != EWWPanel::Wardrobe) { Fail(TEXT("I did not open the wardrobe")); break; }
			if (Press(TEXT("Ashroad's mantle and robes"), false, EKeys::Enter)) { Step(2); }
		}
		else if (SubStep == 2 && SubClock > 0.6)
		{
			if (Press(TEXT("Linen tunic"), false, EKeys::Enter)) { Step(3); }
		}
		else if (SubStep == 3 && SubClock > 1.5)
		{
			const FString Outer = ShownMesh(D->GetGarment(WWTextiles::SlotOuter)), Tunic = ShownMesh(D->GetGarment(WWTextiles::SlotBody));
			Note(FString::Printf(TEXT("robes off, tunic on: outer %s, body %s"), *Outer, *Tunic));
			if (Outer != TEXT("-") || Tunic != TEXT("SKM_Garment_Tunic")) { Fail(TEXT("the wardrobe did not swap his robes for the tunic")); break; }
			if (Press(TEXT("Linen tunic"), false, EKeys::Enter)) { Step(4); }
		}
		else if (SubStep == 4 && SubClock > 0.6)
		{
			if (Press(TEXT("Ashroad's mantle and robes"), false, EKeys::Enter)) { Step(5); }
		}
		else if (SubStep == 5 && SubClock > 1.0)
		{
			const bool bOn = AshroadOn(W, Say);
			const bool bTunicOff = ShownMesh(D->GetGarment(WWTextiles::SlotBody)) == TEXT("-");
			const int32 Robes = FindGarment(Wardrobe, TEXT("Ashroad's mantle and robes"));
			Note(FString::Printf(TEXT("robes back on: %s"), *Say));
			Tap(EKeys::I);
			Check(bOn && bTunicOff && Robes >= 0 && Wardrobe->IsWorn(Robes),
				TEXT("in the wardrobe his robes come off and a linen tunic goes on like any clothes, and both go back"));
		}
		break;
	case 5:
		// The mirror: another skin, a hair style and a beard replace his own (his brows stay); going back brings his own again.
		if (SubStep == 0 && PhaseClock > 0.8)
		{
			Tap(EKeys::P);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 1.2)
		{
			if (Wardrobe->GetPanel() != EWWPanel::Looks) { Fail(TEXT("P did not open the mirror")); break; }
			if (Press(TEXT("Skin"), true, EKeys::Right)) { Step(2); }
		}
		else if (SubStep == 2 && SubClock > 0.8)
		{
			Number = SkinPicture(D->GetBody()) != TEXT("T_Ashroad_Skin_D") && D->GetBody()->GetMorphTarget(TEXT("AshroadFace")) > 0.99f ? 1.f : 0.f;
			Note(FString::Printf(TEXT("another skin: %s, face morph %.2f"), *SkinPicture(D->GetBody()), D->GetBody()->GetMorphTarget(TEXT("AshroadFace"))));
			if (Press(TEXT("Skin"), true, EKeys::Left)) { Step(3); }
		}
		else if (SubStep == 3 && SubClock > 0.8)
		{
			if (Press(TEXT("Hair"), true, EKeys::Right)) { Step(4); }
		}
		else if (SubStep == 4 && SubClock > 0.8)
		{
			const UGroomComponent* Hair = D->GetNamedGroom(0);
			const int32 Style = Wardrobe->GetLook().Hair;
			const FString Cards = CardHair(W);
			// the style's own cards, drawn with its own material (a style change once kept the last style's)
			const bool bSwapped = Hair && !Hair->IsVisible() && Style >= 0
				&& Cards == FString::Printf(TEXT("SKM_Hair_%s with MI_WW_Hair_%s"), *FWWLook::HairNames()[Style], *FWWLook::HairNames()[Style]);
			Note(FString::Printf(TEXT("a hair style from the mirror: %s (%s), his own strands %s"), Style >= 0 ? *FWWLook::HairNames()[Style] : TEXT("none"), *Cards,
				Hair && Hair->IsVisible() ? TEXT("shown") : TEXT("hidden")));
			Number += bSwapped ? 1.f : 0.f;
			if (Press(TEXT("Hair"), true, EKeys::Left)) { Step(5); }
		}
		else if (SubStep == 5 && SubClock > 0.8)
		{
			if (Press(TEXT("Beard"), true, EKeys::Right)) { Step(6); }
		}
		else if (SubStep == 6 && SubClock > 0.8)
		{
			const UGroomComponent* Beard = D->GetNamedGroom(1);
			const UGroomComponent* Brows = D->GetNamedGroom(3);
			const bool bSwapped = Wardrobe->GetLook().Beard >= 0 && Beard && !Beard->IsVisible() && Brows && Brows->IsVisible();
			Note(FString::Printf(TEXT("a beard from the mirror: %s; his own beard %s, his brows %s"), Wardrobe->GetLook().Beard >= 0 ? *FWWLook::BeardNames()[Wardrobe->GetLook().Beard] : TEXT("none"),
				Beard && Beard->IsVisible() ? TEXT("shown") : TEXT("hidden"), Brows && Brows->IsVisible() ? TEXT("shown") : TEXT("hidden")));
			Number += bSwapped ? 1.f : 0.f;
			if (Press(TEXT("Beard"), true, EKeys::Left)) { Step(7); }
		}
		else if (SubStep == 7 && SubClock > 0.8)
		{
			const bool bOn = AshroadOn(W, Say);
			Note(FString::Printf(TEXT("back to his own: %s"), *Say));
			Tap(EKeys::P);
			Check(Number > 2.5f && bOn && Wardrobe->GetLook().Hair < 0 && Wardrobe->GetLook().Beard < 0,
				TEXT("in the mirror another skin, hair or beard takes the place of his own (another beard leaves his brows), and going back brings his own again"));
		}
		break;
	case 6:
		// First person: none of him in his own eyes.
		if (SubStep == 0 && PhaseClock > 0.8)
		{
			Tap(EKeys::V);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.8)
		{
			bool bAllHidden = W->IsFirstPerson() && D->GetBody()->bOwnerNoSee;
			for (int32 I = 0; I < 4; ++I) { bAllHidden = bAllHidden && D->GetNamedGroom(I) && D->GetNamedGroom(I)->bOwnerNoSee; }
			for (const USkeletalMeshComponent* P : D->GetNamedParts()) { bAllHidden = bAllHidden && P && P->bOwnerNoSee; }
			Number = bAllHidden ? 1.f : 0.f;
			Tap(EKeys::V);
			Step(2);
		}
		else if (SubStep == 2 && SubClock > 0.8)
		{
			const UGroomComponent* Hair = D->GetNamedGroom(0);
			Check(Number > 0.5f && !W->IsFirstPerson() && Hair && !Hair->bOwnerNoSee,
				TEXT("first person (V) hides his body, hair, beard, moustache, brows and braid from his own eyes; V again shows them"));
		}
		break;
	case 7:
		if (SubStep == 0)
		{
			Note(FString::Printf(TEXT("%d checks passed, %d failed; Esc then Enter to save and quit"), Passed, Failures));
			Tap(EKeys::Escape);
			Step(1);
		}
		else if (SubStep == 1 && SubClock > 0.8)
		{
			if (!W->IsPauseMenuOpen()) { Fail(TEXT("Esc did not open the pause menu")); break; }
			Finish(Failures == 0, FString::Printf(TEXT("%d checks passed, %d failed"), Passed, Failures));
			Tap(EKeys::Enter);
			Step(2);
		}
		break;
	default:
		break;
	}
}

void AWWPlaytest::TickAshroadLoad(float DeltaSeconds)
{
	AWWWizardCharacter* W = Wizard();
	if (!W || !W->GetWardrobe() || Phase != 0)
	{
		return;
	}
	double Settle = 6.0;
	FParse::Value(FCommandLine::Get(), TEXT("WWPlaytestSettle="), Settle);
	if (PhaseClock < Settle)
	{
		return;
	}
	FString Say;
	const bool bOn = AshroadOn(W, Say);
	const UWWWardrobeComponent* Wardrobe = W->GetWardrobe();
	const int32 Robes = FindGarment(Wardrobe, TEXT("Ashroad's mantle and robes"));
	const int32 Tunic = FindGarment(Wardrobe, TEXT("Linen tunic"));
	Note(FString::Printf(TEXT("loaded: %s"), *Say));
	Check(bOn && Wardrobe->GetWizard() == GAshroadName && Robes >= 0 && Wardrobe->IsWorn(Robes) && Tunic >= 0 && !Wardrobe->IsWorn(Tunic),
		TEXT("the save brings Ashroad back as himself, dressed as he was"));
	Finish(Failures == 0, FString::Printf(TEXT("%d checks passed, %d failed"), Passed, Failures));
}
