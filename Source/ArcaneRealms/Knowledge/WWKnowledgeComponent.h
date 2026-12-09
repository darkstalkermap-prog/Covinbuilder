// Arcane Realms: The Worldweaver
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/WWKnowledgeData.h"
#include "WWKnowledgeComponent.generated.h"

/** How knowledge comes to the wizard. A sandbox setting, changeable at any time. */
enum class EWWKnowledgeMode : uint8
{
	/** Nothing is pointed out. What you notice is what you learn. */
	Natural,
	/** The grimoire suggests where an idea might be learned. */
	Guided,
	/** Everything is already understood. */
	Creative,
	Count
};

/** Something the wizard understands, how they came to understand it, and how practised they are with it. */
USTRUCT()
struct FWWKnowledgeRecord
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	/** WWKnowledge::EPath the understanding came by. */
	UPROPERTY() uint8 Path = 0;
	/** 0..1; refined by meaningful use, limited by how much related theory is understood. */
	UPROPERTY() float Mastery = 0.f;
	/** The wizard's own note on this entry. */
	UPROPERTY() FString Note;
};

/** Everything the grimoire holds, as written to a save game. */
USTRUCT()
struct FWWGrimoireSave
{
	GENERATED_BODY()

	UPROPERTY() TArray<FWWKnowledgeRecord> Records;
	UPROPERTY() TArray<FName> OpenQuestions;
	UPROPERTY() TArray<FString> Experiments;
	UPROPERTY() TArray<FString> Keepsakes;
	UPROPERTY() uint8 Mode = 1;
	UPROPERTY() bool bValid = false;
};

/**
 * The wizard's mind and grimoire. This replaces levels, experience and skill
 * trees: abilities exist because something is understood, and understanding
 * comes from study, observation, experiment, instruction or solving mysteries.
 * The topics and their rules live in Core/WWKnowledgeData.h.
 */
UCLASS()
class ARCANEREALMS_API UWWKnowledgeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWWKnowledgeComponent();

	static const WWKnowledge::FTopic* FindTopic(FName Id);
	static FString TopicTitle(FName Id);

	/** True if understood (always true in Creative mode). */
	bool Knows(FName Id) const;

	/**
	 * The wizard has met this idea by the given route. Returns true if it is
	 * newly understood. If it rests on something not yet understood it becomes
	 * an open question in the grimoire instead.
	 */
	bool Learn(FName Id, WWKnowledge::EPath How);

	/** Call when the technique achieved something. Mastery rises toward what current understanding allows. */
	void Practise(FName Id);
	float GetMastery(FName Id) const;

	/** Weaves two understood things together and records what happened. */
	void Experiment(FName A, FName B);

	void AddKeepsake(const FString& Name);

	EWWKnowledgeMode GetMode() const { return Mode; }
	void CycleMode();
	static const TCHAR* ModeName(EWWKnowledgeMode InMode);

	// Grimoire pages
	bool IsGrimoireOpen() const { return bGrimoireOpen; }
	void ToggleGrimoire() { bGrimoireOpen = !bGrimoireOpen; }
	void TurnPage(int32 Direction);
	/** Title and lines of the open chapter. Chapters exist only for what the wizard has actually written in them. */
	void GetOpenChapter(FString& OutTitle, TArray<FString>& OutLines, int32& OutChapter, int32& OutNumChapters) const;

	void Capture(FWWGrimoireSave& Out) const;
	void Restore(const FWWGrimoireSave& In);

private:
	const FWWKnowledgeRecord* FindRecord(FName Id) const;
	void GetChapterTitles(TArray<FString>& Out) const;
	void Say(const FString& Text, float Duration = 6.f) const;

	TArray<FWWKnowledgeRecord> Records;
	TArray<FName> OpenQuestions;
	TArray<FString> Experiments;
	TArray<FString> Keepsakes;
	EWWKnowledgeMode Mode = EWWKnowledgeMode::Guided;
	bool bGrimoireOpen = false;
	int32 Chapter = 0;
};
