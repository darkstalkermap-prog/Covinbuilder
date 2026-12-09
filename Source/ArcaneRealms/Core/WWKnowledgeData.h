// Arcane Realms: The Worldweaver
// The catalogue of what can be known. Plain data, validated by Tests/Core so the
// design rules (several routes to everything, no circular requirements) cannot
// be broken by adding an entry. Grows with every phase.
#pragma once

#include "WWKnowledgeLogic.h"

namespace WWKnowledge
{
	/** Every discipline a wizard may follow. None is required; the grimoire has a chapter for each. */
	const char* const GDisciplines[] =
	{
		"Elemental magic", "Ancient languages and runes", "Archaeology and history", "Astronomy and celestial magic",
		"Alchemy and potion brewing", "Herbalism and botany", "Architecture and magical construction", "Healing and medicine",
		"Enchanting and artifact creation", "Magical zoology", "Necromancy and spirit magic", "Illusion and transformation",
		"Weather manipulation", "Dimensional and portal magic", "Divination", "Farming and animal husbandry",
		"Cooking and baking", "Blacksmithing and jewelry making", "Music and enchanted instruments", "Commerce and settlement management",
	};
	const int32_t GNumDisciplines = static_cast<int32_t>(sizeof(GDisciplines) / sizeof(GDisciplines[0]));

	const FTopic GTopics[] =
	{
		// --- Elemental magic: the five elements and what they make together.
		{ "Element.Fire", "Elemental magic", "The nature of fire",
			"Fire is not a thing but a hunger: it lives only while it is fed and has air to breathe. To call it, give your will something to consume.",
			{}, Observation | Instruction | Book | Puzzle, false },
		{ "Element.Water", "Elemental magic", "The nature of water",
			"Water keeps no shape of its own and seeks the lowest place. It cannot be pushed, only led.",
			{}, Observation | Instruction | Book | Puzzle, false },
		{ "Element.Earth", "Elemental magic", "The nature of earth",
			"Earth remembers. It is slow to move and slow to stop, and holds whatever form it is patiently given.",
			{}, Observation | Instruction | Book | Practice, false },
		{ "Element.Air", "Elemental magic", "The nature of air",
			"Air is everywhere there is room for it. It carries sound, scent, seed and flame, and rushes toward emptiness.",
			{}, Observation | Instruction | Book | Practice, false },
		{ "Element.Lightning", "Elemental magic", "The nature of lightning",
			"Where heat climbs fast through moving air, a tension gathers that neither can hold. Lightning is that tension let go.",
			{}, Experiment | Observation | Instruction | Book, false },
		{ "Compound.Steam", "Elemental magic", "Steam",
			"Fire lends water its restlessness. Steam pushes outward on everything that holds it.",
			{}, Experiment | Book | Observation, false },
		{ "Compound.Magma", "Elemental magic", "Molten stone",
			"Given enough fire, earth forgets its shape and flows. Cooling, it remembers a new one.",
			{}, Experiment | Book | Observation, false },
		{ "Compound.Clay", "Alchemy and potion brewing", "Clay and mud",
			"Water loosens earth's memory without erasing it. Wet earth takes a shape and, dried or fired, keeps it.",
			{}, Experiment | Book | Observation, false },
		{ "Compound.Mist", "Weather manipulation", "Mist and cloud",
			"Air can carry water too fine to fall. Cool the air and the water gathers into mist, cloud, then rain.",
			{}, Experiment | Book | Observation, false },
		{ "Compound.Dust", "Weather manipulation", "Dust and sand on the wind",
			"Air lifts what earth lets go of. A wind full of dust scours, buries and uncovers.",
			{}, Experiment | Book | Observation, false },

		// --- Ancient languages and runes.
		{ "Rune.Numerals", "Ancient languages and runes", "The old numerals",
			"The builders counted in bars and dots: a bar is five, a dot is one, an upright stroke is nothing. Each cluster is one digit, read left to right.",
			{}, Observation | Puzzle | Translation | Book, false },

		// --- Archaeology and history: what the old places were for.
		{ "Lore.Vaults", "Archaeology and history", "The rune vaults",
			"The builders locked their vaults with a question, not a key. Anyone who could follow the pattern was thought fit to enter; anyone who could not would never force the stone.",
			{ "Rune.Numerals" }, Puzzle | Book | Instruction, false },
		{ "Lore.Circles", "Archaeology and history", "The elemental circles",
			"Pedestal circles were teaching places. Apprentices woke the bowls in turn to prove they could tell one element from another and count while doing it.",
			{}, Puzzle | Book | Instruction, false },
		{ "Lore.RuneBlocks", "Archaeology and history", "The scattered rune blocks",
			"Each block was cut for one ring and answers only to it. They were boundary markers once; scattered, the boundary sleeps.",
			{}, Puzzle | Book | Instruction, false },
		{ "Lore.SpeakingStones", "Archaeology and history", "The speaking stones",
			"A speaking stone holds one question and has waited longer than the forest around it. It does not know the answer; it only knows when it has heard it.",
			{}, Puzzle | Book | Instruction, false },
		{ "Lore.MirrorHalls", "Archaeology and history", "The halls of mirrors",
			"The builders sent light where they could not send messengers. A beam turned by silvered stone crossed valleys faster than any rider.",
			{}, Puzzle | Book | Instruction, false },

		// --- Astronomy.
		{ "Sky.MoonCarvings", "Astronomy and celestial magic", "Moon-drinking carvings",
			"Some carvings are cut with a pigment that shows only by night. What is blank at noon may be a page of writing under the moon.",
			{}, Observation | Puzzle | Book, false },
	};
	const int32_t GNumTopics = static_cast<int32_t>(sizeof(GTopics) / sizeof(GTopics[0]));

	/** What happens when two elements are woven together. Pairs not listed do not bind. */
	const FReaction GReactions[] =
	{
		{ "Element.Fire", "Element.Air", "Element.Lightning", "The flame stretches thin, the air snaps taut around it, and a bright thread leaps between your hands." },
		{ "Element.Fire", "Element.Water", "Compound.Steam", "The water hisses and swells into a scalding white breath." },
		{ "Element.Fire", "Element.Earth", "Compound.Magma", "The stone dulls, glows, and sags like wax." },
		{ "Element.Water", "Element.Earth", "Compound.Clay", "The soil drinks, darkens, and holds the print of your fingers." },
		{ "Element.Water", "Element.Air", "Compound.Mist", "The air turns pale and cool, and beads on your sleeve." },
		{ "Element.Earth", "Element.Air", "Compound.Dust", "The ground lifts in a dry, stinging spiral." },
		{ "Element.Lightning", "Element.Water", nullptr, "The water takes the charge and carries it everywhere at once. Your fingers go numb. Nothing lasting forms." },
		{ "Element.Lightning", "Element.Earth", nullptr, "The earth swallows the charge without a sound. It is gone as if it had never been." },
		{ "Element.Lightning", "Element.Air", nullptr, "The air crackles and smells of storms, then settles. This is only lightning's own road." },
		{ "Element.Lightning", "Element.Fire", nullptr, "Each feeds the other for an instant and both burn out. A scorch mark, nothing more." },
	};
	const int32_t GNumReactions = static_cast<int32_t>(sizeof(GReactions) / sizeof(GReactions[0]));
}
