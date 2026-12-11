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

/** One line of a drawing in the grimoire: points as shares of the drawing's width and height (x, y pairs, 0..65535). */
USTRUCT()
struct FWWSketchStroke
{
	GENERATED_BODY()

	UPROPERTY() TArray<uint16> Points;
	/** 0 ink, 1 red ochre, 2 woad blue. */
	UPROPERTY() uint8 Ink = 0;
};

/** A chapter the wizard wrote: a title, free text and a drawing. */
USTRUCT()
struct FWWGrimoireChapter
{
	GENERATED_BODY()

	UPROPERTY() int32 Id = 0;
	UPROPERTY() FString Title;
	UPROPERTY() FString Text;
	UPROPERTY() TArray<FWWSketchStroke> Strokes;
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
	UPROPERTY() TArray<FWWGrimoireChapter> Chapters;
	/** The chapters in the order the wizard arranged them (keys as in UWWKnowledgeComponent::GetChapters); empty = natural order. */
	UPROPERTY() TArray<FString> ChapterOrder;
	UPROPERTY() int32 NextChapterId = 1;
	/**
	 * The starting ideas this wizard was offered when they began, whether or not they took them. A starting idea
	 * added to the game later is given on load; one the wizard turned down is not. Older saves have none listed.
	 */
	UPROPERTY() TArray<FName> StartingOffered;
	UPROPERTY() bool bStartingOffered = false;
};

/** A chapter of the grimoire as the grimoire screen lists it. */
struct FWWChapterInfo
{
	enum EKind : uint8 { Discipline, Questions, Experiments, Keepsakes, Recipes, Own };
	/** Stable name used to remember the chapter's place: "d:<discipline>", "questions", "experiments", "keepsakes", "recipes", "own:<id>". */
	FString Key;
	FString Title;
	EKind Kind = Discipline;
	int32 OwnId = 0;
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

	// The grimoire (drawn by UI/WWGrimoireWidget)
	bool IsGrimoireOpen() const { return bGrimoireOpen; }
	void ToggleGrimoire() { bGrimoireOpen = !bGrimoireOpen; }
	void SetGrimoireOpen(bool bOpen) { bGrimoireOpen = bOpen; }
	/** The chapters, in the wizard's order. A discipline has a chapter only once something is understood in it. */
	void GetChapters(TArray<FWWChapterInfo>& Out) const;
	/** Moves a chapter one place up (-1) or down (+1). */
	bool MoveChapter(const FString& Key, int32 Direction);
	const TArray<FWWKnowledgeRecord>& GetRecords() const { return Records; }
	const TArray<FName>& GetOpenQuestions() const { return OpenQuestions; }
	const TArray<FString>& GetExperiments() const { return Experiments; }
	const TArray<FString>& GetKeepsakes() const { return Keepsakes; }
	/** The wizard's own note on something understood. */
	void SetNote(FName Id, const FString& Note);
	FString GetNote(FName Id) const;
	/** A new chapter of the wizard's own; returns its id, or 0 if the grimoire is full. */
	int32 AddOwnChapter();
	bool RemoveOwnChapter(int32 Id);
	const FWWGrimoireChapter* FindOwnChapter(int32 Id) const;
	const TArray<FWWGrimoireChapter>& GetOwnChapters() const { return OwnChapters; }
	void SetOwnTitle(int32 Id, const FString& Title);
	void SetOwnText(int32 Id, const FString& Text);
	/** Adds a line to a chapter's drawing; false if it would not fit. */
	bool AddStroke(int32 Id, const FWWSketchStroke& Stroke);
	bool UndoStroke(int32 Id);
	void ClearStrokes(int32 Id);
	/** A new wizard: knows exactly these ideas, with a blank grimoire. The learning mode is kept. */
	void BeginAnew(const TArray<FName>& Known);

	static const TCHAR* PathPhrase(uint8 Path);
	static const TCHAR* MasteryPhrase(float Mastery);
	/** Where an idea might be met, for Guided mode. */
	static FString RouteSuggestions(uint32 Paths);

	void Capture(FWWGrimoireSave& Out) const;
	void Restore(const FWWGrimoireSave& In);

private:
	const FWWKnowledgeRecord* FindRecord(FName Id) const;
	FWWGrimoireChapter* FindOwnChapterMutable(int32 Id);
	/** The chapters that exist now, in their natural order. */
	void GetNaturalChapters(TArray<FWWChapterInfo>& Out) const;
	void Say(const FString& Text, float Duration = 6.f) const;

	TArray<FWWKnowledgeRecord> Records;
	TArray<FName> OpenQuestions;
	TArray<FString> Experiments;
	TArray<FString> Keepsakes;
	TArray<FWWGrimoireChapter> OwnChapters;
	TArray<FString> ChapterOrder;
	TArray<FName> StartingOffered;
	int32 NextChapterId = 1;
	EWWKnowledgeMode Mode = EWWKnowledgeMode::Guided;
	bool bGrimoireOpen = false;
};
