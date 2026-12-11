// Arcane Realms: The Worldweaver
#include "Knowledge/WWKnowledgeComponent.h"

#include "ArcaneRealms.h"
#include "Core/WWGrimoire.h"
#include "Game/WWGameMode.h"

namespace
{
	const TCHAR* GOpenQuestionsChapter = TEXT("Open questions");
	const TCHAR* GExperimentsChapter = TEXT("Experiments");
	const TCHAR* GKeepsakesChapter = TEXT("Keepsakes");
	const TCHAR* GRecipesChapter = TEXT("Things I can make");

	std::vector<std::string> ToStd(const TArray<FString>& In)
	{
		std::vector<std::string> Out;
		for (const FString& S : In) { Out.push_back(TCHAR_TO_UTF8(*S)); }
		return Out;
	}
}

const TCHAR* UWWKnowledgeComponent::PathPhrase(uint8 Path)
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

const TCHAR* UWWKnowledgeComponent::MasteryPhrase(float Mastery)
{
	// Described in words; the grimoire never shows scores or percentages.
	return Mastery < 0.05f ? TEXT("untried") : Mastery < 0.3f ? TEXT("unsteady") : Mastery < 0.55f ? TEXT("practised")
		: Mastery < 0.8f ? TEXT("assured") : TEXT("effortless");
}

FString UWWKnowledgeComponent::RouteSuggestions(uint32 Paths)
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

UWWKnowledgeComponent::UWWKnowledgeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	for (int32 I = 0; I < WWKnowledge::GNumTopics; ++I)
	{
		if (WWKnowledge::GTopics[I].bStarting)
		{
			Records.AddDefaulted_GetRef().Id = FName(ANSI_TO_TCHAR(WWKnowledge::GTopics[I].Id));
			StartingOffered.Add(FName(ANSI_TO_TCHAR(WWKnowledge::GTopics[I].Id)));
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

void UWWKnowledgeComponent::GetNaturalChapters(TArray<FWWChapterInfo>& Out) const
{
	Out.Reset();
	for (int32 D = 0; D < WWKnowledge::GNumDisciplines; ++D)
	{
		for (const FWWKnowledgeRecord& Record : Records)
		{
			const WWKnowledge::FTopic* Topic = FindTopic(Record.Id);
			if (Topic && FCStringAnsi::Strcmp(Topic->Discipline, WWKnowledge::GDisciplines[D]) == 0)
			{
				const FString Name(ANSI_TO_TCHAR(WWKnowledge::GDisciplines[D]));
				Out.Add({ TEXT("d:") + Name, Name, FWWChapterInfo::Discipline, 0 });
				break;
			}
		}
	}
	if (OpenQuestions.Num() > 0) { Out.Add({ TEXT("questions"), GOpenQuestionsChapter, FWWChapterInfo::Questions, 0 }); }
	if (Experiments.Num() > 0) { Out.Add({ TEXT("experiments"), GExperimentsChapter, FWWChapterInfo::Experiments, 0 }); }
	if (Keepsakes.Num() > 0) { Out.Add({ TEXT("keepsakes"), GKeepsakesChapter, FWWChapterInfo::Keepsakes, 0 }); }
	Out.Add({ TEXT("recipes"), GRecipesChapter, FWWChapterInfo::Recipes, 0 });
	for (const FWWGrimoireChapter& Own : OwnChapters)
	{
		Out.Add({ FString::Printf(TEXT("own:%d"), Own.Id), Own.Title.IsEmpty() ? FString(TEXT("Untitled")) : Own.Title, FWWChapterInfo::Own, Own.Id });
	}
}

void UWWKnowledgeComponent::GetChapters(TArray<FWWChapterInfo>& Out) const
{
	TArray<FWWChapterInfo> Natural;
	GetNaturalChapters(Natural);
	TArray<FString> Keys;
	for (const FWWChapterInfo& C : Natural) { Keys.Add(C.Key); }
	Out.Reset();
	for (const std::string& Key : WWGrimoire::Arrange(ToStd(Keys), ToStd(ChapterOrder)))
	{
		const FString K = UTF8_TO_TCHAR(Key.c_str());
		if (const FWWChapterInfo* C = Natural.FindByPredicate([&K](const FWWChapterInfo& I) { return I.Key == K; }))
		{
			Out.Add(*C);
		}
	}
}

bool UWWKnowledgeComponent::MoveChapter(const FString& Key, int32 Direction)
{
	TArray<FWWChapterInfo> Now;
	GetChapters(Now);
	std::vector<std::string> Order;
	for (const FWWChapterInfo& C : Now) { Order.push_back(TCHAR_TO_UTF8(*C.Key)); }
	if (!WWGrimoire::Move(Order, TCHAR_TO_UTF8(*Key), Direction))
	{
		return false;
	}
	ChapterOrder.Reset();
	for (const std::string& K : Order) { ChapterOrder.Add(UTF8_TO_TCHAR(K.c_str())); }
	return true;
}

void UWWKnowledgeComponent::SetNote(FName Id, const FString& Note)
{
	if (FWWKnowledgeRecord* Record = Records.FindByPredicate([Id](const FWWKnowledgeRecord& R) { return R.Id == Id; }))
	{
		Record->Note = Note.Left(WWGrimoire::MaxNoteChars);
	}
}

FString UWWKnowledgeComponent::GetNote(FName Id) const
{
	const FWWKnowledgeRecord* Record = FindRecord(Id);
	return Record ? Record->Note : FString();
}

int32 UWWKnowledgeComponent::AddOwnChapter()
{
	if (OwnChapters.Num() >= WWGrimoire::MaxOwnChapters)
	{
		return 0;
	}
	FWWGrimoireChapter& Chapter = OwnChapters.AddDefaulted_GetRef();
	Chapter.Id = NextChapterId++;
	Chapter.Title = FString::Printf(TEXT("My notes %d"), OwnChapters.Num());
	return Chapter.Id;
}

bool UWWKnowledgeComponent::RemoveOwnChapter(int32 Id)
{
	ChapterOrder.Remove(FString::Printf(TEXT("own:%d"), Id));
	return OwnChapters.RemoveAll([Id](const FWWGrimoireChapter& C) { return C.Id == Id; }) > 0;
}

const FWWGrimoireChapter* UWWKnowledgeComponent::FindOwnChapter(int32 Id) const
{
	return OwnChapters.FindByPredicate([Id](const FWWGrimoireChapter& C) { return C.Id == Id; });
}

FWWGrimoireChapter* UWWKnowledgeComponent::FindOwnChapterMutable(int32 Id)
{
	return OwnChapters.FindByPredicate([Id](const FWWGrimoireChapter& C) { return C.Id == Id; });
}

void UWWKnowledgeComponent::SetOwnTitle(int32 Id, const FString& Title)
{
	if (FWWGrimoireChapter* C = FindOwnChapterMutable(Id)) { C->Title = Title.Left(WWGrimoire::MaxTitleChars); }
}

void UWWKnowledgeComponent::SetOwnText(int32 Id, const FString& Text)
{
	if (FWWGrimoireChapter* C = FindOwnChapterMutable(Id)) { C->Text = Text.Left(WWGrimoire::MaxTextChars); }
}

bool UWWKnowledgeComponent::AddStroke(int32 Id, const FWWSketchStroke& Stroke)
{
	FWWGrimoireChapter* C = FindOwnChapterMutable(Id);
	if (!C)
	{
		return false;
	}
	int32 Points = 0;
	for (const FWWSketchStroke& S : C->Strokes) { Points += S.Points.Num() / 2; }
	if (!WWGrimoire::StrokeFits(C->Strokes.Num(), Points, Stroke.Points.Num() / 2))
	{
		return false;
	}
	FWWSketchStroke& Added = C->Strokes.Add_GetRef(Stroke);
	Added.Ink = static_cast<uint8>(FMath::Min<int32>(Added.Ink, WWGrimoire::NumInks - 1));
	return true;
}

bool UWWKnowledgeComponent::UndoStroke(int32 Id)
{
	FWWGrimoireChapter* C = FindOwnChapterMutable(Id);
	if (!C || C->Strokes.Num() == 0)
	{
		return false;
	}
	C->Strokes.Pop();
	return true;
}

void UWWKnowledgeComponent::ClearStrokes(int32 Id)
{
	if (FWWGrimoireChapter* C = FindOwnChapterMutable(Id)) { C->Strokes.Reset(); }
}

void UWWKnowledgeComponent::BeginAnew(const TArray<FName>& Known)
{
	Records.Reset();
	for (const FName& Id : Known)
	{
		if (FindTopic(Id) && !FindRecord(Id))
		{
			Records.AddDefaulted_GetRef().Id = Id;
		}
	}
	OpenQuestions.Reset();
	Experiments.Reset();
	Keepsakes.Reset();
	OwnChapters.Reset();
	ChapterOrder.Reset();
	NextChapterId = 1;
	StartingOffered.Reset();
	for (int32 I = 0; I < WWKnowledge::GNumTopics; ++I)
	{
		if (WWKnowledge::GTopics[I].bStarting) { StartingOffered.Add(FName(ANSI_TO_TCHAR(WWKnowledge::GTopics[I].Id))); }
	}
	UE_LOG(LogArcane, Log, TEXT("Knowledge: a new wizard, knowing %d ideas."), Records.Num());
}

void UWWKnowledgeComponent::Capture(FWWGrimoireSave& Out) const
{
	Out.Records = Records;
	Out.OpenQuestions = OpenQuestions;
	Out.Experiments = Experiments;
	Out.Keepsakes = Keepsakes;
	Out.Mode = static_cast<uint8>(Mode);
	Out.Chapters = OwnChapters;
	Out.ChapterOrder = ChapterOrder;
	Out.NextChapterId = NextChapterId;
	Out.StartingOffered = StartingOffered;
	Out.bStartingOffered = true;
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
	OwnChapters = In.Chapters;
	ChapterOrder = In.ChapterOrder;
	NextChapterId = In.NextChapterId;
	for (const FWWGrimoireChapter& C : OwnChapters) { NextChapterId = FMath::Max(NextChapterId, C.Id + 1); }
	Mode = static_cast<EWWKnowledgeMode>(FMath::Min<uint8>(In.Mode, static_cast<uint8>(EWWKnowledgeMode::Count) - 1));
	// Starting ideas added to the game since the save was made (all of them for a save from before this was
	// recorded). Ones this wizard was offered and turned down stay unknown.
	StartingOffered = In.bStartingOffered ? In.StartingOffered : TArray<FName>();
	for (int32 I = 0; I < WWKnowledge::GNumTopics; ++I)
	{
		const FName Id(ANSI_TO_TCHAR(WWKnowledge::GTopics[I].Id));
		if (WWKnowledge::GTopics[I].bStarting && !StartingOffered.Contains(Id))
		{
			StartingOffered.Add(Id);
			if (!FindRecord(Id)) { Records.AddDefaulted_GetRef().Id = Id; }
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
