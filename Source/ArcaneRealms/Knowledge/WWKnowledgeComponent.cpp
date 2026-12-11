// Arcane Realms: The Worldweaver
#include "Knowledge/WWKnowledgeComponent.h"

#include "ArcaneRealms.h"
#include "Game/WWGameMode.h"

namespace
{
	const TCHAR* GOpenQuestionsChapter = TEXT("Open questions");
	const TCHAR* GExperimentsChapter = TEXT("Experiments");
	const TCHAR* GKeepsakesChapter = TEXT("Keepsakes");

	const TCHAR* PathPhrase(uint8 Path)
	{
		switch (Path)
		{
		case WWKnowledge::Book: return TEXT("read");
		case WWKnowledge::Observation: return TEXT("observed");
		case WWKnowledge::Experiment: return TEXT("found by experiment");
		case WWKnowledge::Instruction: return TEXT("taught");
		case WWKnowledge::Puzzle: return TEXT("won from a mystery");
		case WWKnowledge::Practice: return TEXT("learned by doing");
		case WWKnowledge::Translation: return TEXT("translated");
		default: return TEXT("known from the start");
		}
	}

	const TCHAR* MasteryPhrase(float Mastery)
	{
		// Described in words; the grimoire never shows scores or percentages.
		return Mastery < 0.05f ? TEXT("untried") : Mastery < 0.3f ? TEXT("unsteady") : Mastery < 0.55f ? TEXT("practised")
			: Mastery < 0.8f ? TEXT("assured") : TEXT("effortless");
	}

	/** Where an idea might be met, for Guided mode. */
	FString RouteSuggestions(uint32 Paths)
	{
		TArray<FString> Routes;
		if (Paths & WWKnowledge::Observation) { Routes.Add(TEXT("watching it in the world")); }
		if (Paths & WWKnowledge::Experiment) { Routes.Add(TEXT("experiment")); }
		if (Paths & WWKnowledge::Puzzle) { Routes.Add(TEXT("the old mysteries")); }
		if (Paths & WWKnowledge::Practice) { Routes.Add(TEXT("working with it")); }
		if (Paths & WWKnowledge::Book) { Routes.Add(TEXT("books")); }
		if (Paths & WWKnowledge::Instruction) { Routes.Add(TEXT("a teacher")); }
		if (Paths & WWKnowledge::Translation) { Routes.Add(TEXT("translation")); }
		return FString::Join(Routes, TEXT(", "));
	}
}

UWWKnowledgeComponent::UWWKnowledgeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	for (int32 I = 0; I < WWKnowledge::GNumTopics; ++I)
	{
		if (WWKnowledge::GTopics[I].bStarting)
		{
			Records.AddDefaulted_GetRef().Id = FName(ANSI_TO_TCHAR(WWKnowledge::GTopics[I].Id));
		}
	}
}

const WWKnowledge::FTopic* UWWKnowledgeComponent::FindTopic(FName Id)
{
	const int32 Index = WWKnowledge::FindTopic(WWKnowledge::GTopics, WWKnowledge::GNumTopics, TCHAR_TO_ANSI(*Id.ToString()));
	return Index >= 0 ? &WWKnowledge::GTopics[Index] : nullptr;
}

FString UWWKnowledgeComponent::TopicTitle(FName Id)
{
	const WWKnowledge::FTopic* Topic = FindTopic(Id);
	return Topic ? FString(ANSI_TO_TCHAR(Topic->Title)) : Id.ToString();
}

const FWWKnowledgeRecord* UWWKnowledgeComponent::FindRecord(FName Id) const
{
	return Records.FindByPredicate([Id](const FWWKnowledgeRecord& Record) { return Record.Id == Id; });
}

bool UWWKnowledgeComponent::Knows(FName Id) const
{
	return Mode == EWWKnowledgeMode::Creative || FindRecord(Id) != nullptr;
}

bool UWWKnowledgeComponent::Learn(FName Id, WWKnowledge::EPath How)
{
	const WWKnowledge::FTopic* Topic = FindTopic(Id);
	if (!Topic || FindRecord(Id))
	{
		return false;
	}
	// An idea that rests on another cannot be grasped yet; it is noted as a question to return to.
	for (const char* Prereq : Topic->Prereqs)
	{
		const FName Needed = Prereq ? FName(ANSI_TO_TCHAR(Prereq)) : NAME_None;
		if (!Needed.IsNone() && !FindRecord(Needed))
		{
			OpenQuestions.AddUnique(Id);
			Say(Mode == EWWKnowledgeMode::Natural
				? FString(TEXT("There is meaning here that you cannot yet follow."))
				: FString::Printf(TEXT("There is meaning here that you cannot yet follow. It rests on \"%s\". Noted in your grimoire."), *TopicTitle(Needed)));
			return false;
		}
	}

	FWWKnowledgeRecord& Record = Records.AddDefaulted_GetRef();
	Record.Id = Id;
	Record.Path = static_cast<uint8>(How);
	OpenQuestions.Remove(Id);
	Say(FString::Printf(TEXT("You understand something new: %s.%s"), ANSI_TO_TCHAR(Topic->Title),
		Mode == EWWKnowledgeMode::Guided ? TEXT("  [J] grimoire") : TEXT("")));
	UE_LOG(LogArcane, Log, TEXT("Knowledge: learned %s (%s)."), *Id.ToString(), PathPhrase(Record.Path));

	// Anything that was waiting only on this can now be understood.
	const TArray<FName> Waiting = OpenQuestions;
	for (const FName& Question : Waiting)
	{
		if (const WWKnowledge::FTopic* Other = FindTopic(Question))
		{
			bool bReady = true;
			for (const char* Prereq : Other->Prereqs)
			{
				bReady = bReady && (!Prereq || FindRecord(FName(ANSI_TO_TCHAR(Prereq))) != nullptr);
			}
			if (bReady)
			{
				FWWKnowledgeRecord& Resolved = Records.AddDefaulted_GetRef();
				Resolved.Id = Question;
				Resolved.Path = static_cast<uint8>(How);
				OpenQuestions.Remove(Question);
			}
		}
	}
	return true;
}

void UWWKnowledgeComponent::Practise(FName Id)
{
	FWWKnowledgeRecord* Record = Records.FindByPredicate([Id](const FWWKnowledgeRecord& Entry) { return Entry.Id == Id; });
	const WWKnowledge::FTopic* Topic = FindTopic(Id);
	if (!Record || !Topic)
	{
		return;
	}
	// Related theory: everything else understood in the same discipline.
	int32 Related = 0;
	for (const FWWKnowledgeRecord& Other : Records)
	{
		const WWKnowledge::FTopic* OtherTopic = FindTopic(Other.Id);
		Related += (OtherTopic && OtherTopic != Topic && FCStringAnsi::Strcmp(OtherTopic->Discipline, Topic->Discipline) == 0) ? 1 : 0;
	}
	Record->Mastery = WWKnowledge::Practise(Record->Mastery, Related);
}

float UWWKnowledgeComponent::GetMastery(FName Id) const
{
	if (Mode == EWWKnowledgeMode::Creative)
	{
		return 1.f;
	}
	const FWWKnowledgeRecord* Record = FindRecord(Id);
	return Record ? Record->Mastery : 0.f;
}

void UWWKnowledgeComponent::Experiment(FName A, FName B)
{
	if (A == B || !Knows(A) || !Knows(B))
	{
		Say(TEXT("You need two different things you understand to weave together."), 4.f);
		return;
	}
	const WWKnowledge::FReaction* Reaction = WWKnowledge::FindReaction(WWKnowledge::GReactions, WWKnowledge::GNumReactions,
		TCHAR_TO_ANSI(*A.ToString()), TCHAR_TO_ANSI(*B.ToString()));
	const FString Pair = FString::Printf(TEXT("%s with %s"), *TopicTitle(A), *TopicTitle(B));
	const FString Outcome = Reaction ? FString(ANSI_TO_TCHAR(Reaction->Observation)) : FString(TEXT("They slide past one another. Nothing binds."));
	Experiments.AddUnique(FString::Printf(TEXT("%s: %s"), *Pair, *Outcome));
	Say(Outcome, 7.f);
	if (Reaction && Reaction->Result)
	{
		Learn(FName(ANSI_TO_TCHAR(Reaction->Result)), WWKnowledge::Experiment);
	}
}

void UWWKnowledgeComponent::AddKeepsake(const FString& Name)
{
	Keepsakes.Add(Name);
}

void UWWKnowledgeComponent::CycleMode()
{
	Mode = static_cast<EWWKnowledgeMode>((static_cast<int32>(Mode) + 1) % static_cast<int32>(EWWKnowledgeMode::Count));
	Say(FString::Printf(TEXT("Learning: %s"), ModeName(Mode)), 4.f);
}

const TCHAR* UWWKnowledgeComponent::ModeName(EWWKnowledgeMode InMode)
{
	switch (InMode)
	{
	case EWWKnowledgeMode::Natural: return TEXT("Natural discovery (nothing is pointed out)");
	case EWWKnowledgeMode::Guided: return TEXT("Guided (the grimoire suggests where to look)");
	default: return TEXT("Creative (everything is understood)");
	}
}

// ------------------------------------------------------------------- Grimoire

void UWWKnowledgeComponent::GetChapterTitles(TArray<FString>& Out) const
{
	Out.Reset();
	for (int32 D = 0; D < WWKnowledge::GNumDisciplines; ++D)
	{
		for (const FWWKnowledgeRecord& Record : Records)
		{
			const WWKnowledge::FTopic* Topic = FindTopic(Record.Id);
			if (Topic && FCStringAnsi::Strcmp(Topic->Discipline, WWKnowledge::GDisciplines[D]) == 0)
			{
				Out.Add(ANSI_TO_TCHAR(WWKnowledge::GDisciplines[D]));
				break;
			}
		}
	}
	if (OpenQuestions.Num() > 0) { Out.Add(GOpenQuestionsChapter); }
	if (Experiments.Num() > 0) { Out.Add(GExperimentsChapter); }
	if (Keepsakes.Num() > 0) { Out.Add(GKeepsakesChapter); }
}

void UWWKnowledgeComponent::TurnPage(int32 Direction)
{
	TArray<FString> Titles;
	GetChapterTitles(Titles);
	Chapter = Titles.Num() > 0 ? ((Chapter + Direction) % Titles.Num() + Titles.Num()) % Titles.Num() : 0;
}

void UWWKnowledgeComponent::GetOpenChapter(FString& OutTitle, TArray<FString>& OutLines, int32& OutChapter, int32& OutNumChapters) const
{
	TArray<FString> Titles;
	GetChapterTitles(Titles);
	OutLines.Reset();
	OutNumChapters = Titles.Num();
	OutChapter = FMath::Clamp(Chapter, 0, FMath::Max(0, Titles.Num() - 1));
	if (Titles.Num() == 0)
	{
		OutTitle = TEXT("Blank pages");
		OutLines.Add(TEXT("Nothing is written here yet. The pages fill with what you come to understand, in whatever order you find it."));
		return;
	}
	OutTitle = Titles[OutChapter];

	if (OutTitle == GOpenQuestionsChapter)
	{
		for (const FName& Question : OpenQuestions)
		{
			const WWKnowledge::FTopic* Topic = FindTopic(Question);
			OutLines.Add(FString::Printf(TEXT("? %s"), *TopicTitle(Question)));
			if (Topic && Mode != EWWKnowledgeMode::Natural)
			{
				for (const char* Prereq : Topic->Prereqs)
				{
					if (Prereq && !FindRecord(FName(ANSI_TO_TCHAR(Prereq))))
					{
						OutLines.Add(FString::Printf(TEXT("   Rests on: %s"), *TopicTitle(FName(ANSI_TO_TCHAR(Prereq)))));
						if (const WWKnowledge::FTopic* Needed = FindTopic(FName(ANSI_TO_TCHAR(Prereq))))
						{
							OutLines.Add(FString::Printf(TEXT("   Might be met through: %s"), *RouteSuggestions(Needed->Paths)));
						}
					}
				}
			}
		}
	}
	else if (OutTitle == GExperimentsChapter)
	{
		OutLines = Experiments;
	}
	else if (OutTitle == GKeepsakesChapter)
	{
		OutLines = Keepsakes;
	}
	else
	{
		for (const FWWKnowledgeRecord& Record : Records)
		{
			const WWKnowledge::FTopic* Topic = FindTopic(Record.Id);
			if (!Topic || OutTitle != ANSI_TO_TCHAR(Topic->Discipline))
			{
				continue;
			}
			OutLines.Add(FString::Printf(TEXT("%s   (%s, %s)"), ANSI_TO_TCHAR(Topic->Title), PathPhrase(Record.Path), MasteryPhrase(Record.Mastery)));
			OutLines.Add(FString::Printf(TEXT("   %s"), ANSI_TO_TCHAR(Topic->Text)));
			if (!Record.Note.IsEmpty())
			{
				OutLines.Add(FString::Printf(TEXT("   Note: %s"), *Record.Note));
			}
		}
	}
}

void UWWKnowledgeComponent::Capture(FWWGrimoireSave& Out) const
{
	Out.Records = Records;
	Out.OpenQuestions = OpenQuestions;
	Out.Experiments = Experiments;
	Out.Keepsakes = Keepsakes;
	Out.Mode = static_cast<uint8>(Mode);
	Out.bValid = true;
}

void UWWKnowledgeComponent::Restore(const FWWGrimoireSave& In)
{
	if (!In.bValid)
	{
		return;
	}
	Records = In.Records;
	OpenQuestions = In.OpenQuestions;
	Experiments = In.Experiments;
	Keepsakes = In.Keepsakes;
	Mode = static_cast<EWWKnowledgeMode>(FMath::Min<uint8>(In.Mode, static_cast<uint8>(EWWKnowledgeMode::Count) - 1));
	// What everyone knows from the start, including disciplines added since the save was made.
	for (int32 I = 0; I < WWKnowledge::GNumTopics; ++I)
	{
		const FName Id(ANSI_TO_TCHAR(WWKnowledge::GTopics[I].Id));
		if (WWKnowledge::GTopics[I].bStarting && !FindRecord(Id))
		{
			Records.AddDefaulted_GetRef().Id = Id;
		}
	}
}

void UWWKnowledgeComponent::Say(const FString& Text, float Duration) const
{
	if (AWWGameMode* GameMode = AWWGameMode::Get(this))
	{
		GameMode->ShowMessage(Text, Duration);
	}
}
