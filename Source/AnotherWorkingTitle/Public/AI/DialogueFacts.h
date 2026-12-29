// (c) 2025 MK

#pragma once

#include "CoreMinimal.h"

class ASettlerCharacter;
class UWorld;

//------------------------------------------------------------------------------------------------------------------------------------------------------------
// Describes everything a settler knows about the settlement for the LLM.
// The model invents whatever it is asked for but not told, so this also lists what is missing (e.g. "no stone")
class ANOTHERWORKINGTITLE_API FDialogueFacts
{
public:
	static FString Describe(const ASettlerCharacter& Speaker, const ASettlerCharacter* Listener);

private:
	static void DescribePeople(FString& Out, const ASettlerCharacter& Speaker, const ASettlerCharacter* Listener);
	static void DescribeBuildings(FString& Out);
	static void DescribeResources(FString& Out, const ASettlerCharacter& Speaker);
	static void DescribeTime(FString& Out, const UWorld& World);
};
