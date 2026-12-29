// (c) 2025 MK

#pragma once

#include "CoreMinimal.h"

class ASettlerCharacter;

//------------------------------------------------------------------------------------------------------------------------------------------------------------
// Turns needs, emotions and relationship of a settler into acting instructions for the LLM.
// Small models ignore plain values like "Mood: angry", but follow "You are irritable and quick to snap"
class ANOTHERWORKINGTITLE_API FDialogueMood
{
public:
	static FString Describe(const ASettlerCharacter& Speaker, const ASettlerCharacter* Listener);

private:
	static bool DescribeNeeds(FString& Out, const ASettlerCharacter& Speaker);
	static void DescribeEmotion(FString& Out, const ASettlerCharacter& Speaker);
	static void DescribeRelationship(FString& Out, const ASettlerCharacter& Speaker, const ASettlerCharacter* Listener);
};
