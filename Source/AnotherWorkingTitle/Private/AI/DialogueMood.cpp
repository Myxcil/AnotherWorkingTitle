// (c) 2025 MK

#include "AI/DialogueMood.h"

#include "Settlers/Emotions.h"
#include "Settlers/Needs.h"
#include "Settlers/NeedsComponent.h"
#include "Settlers/SettlerCharacter.h"
#include "Settlers/SocialComponent.h"

//------------------------------------------------------------------------------------------------------------------------------------------------------------
namespace
{
	const TCHAR* GetNeedInstruction(const ENeedType NeedType, const bool bCritical)
	{
		switch (NeedType)
		{
		case ENeedType::Hunger:
			return bCritical ? TEXT("You are starving. You can hardly think of anything but food.") : TEXT("You are hungry and a little impatient.");
		case ENeedType::Thirst:
			return bCritical ? TEXT("You are desperately thirsty. Your voice is hoarse and every word is an effort.") : TEXT("Your throat is dry and you would love something to drink.");
		case ENeedType::Cold:
			return bCritical ? TEXT("You are freezing. Your teeth chatter and getting warm is all you can think about.") : TEXT("You are cold and would rather keep moving than stand around.");
		case ENeedType::Fatigue:
			return bCritical ? TEXT("You are exhausted. You mumble a few words and just want to lie down.") : TEXT("You are tired and a bit slow to answer.");
		case ENeedType::Damage:
			return bCritical ? TEXT("You are badly hurt and afraid that you won't make it.") : TEXT("You are in pain and on edge.");
		default:
			return nullptr;
		}
	}
	
	const TCHAR* GetEmotionInstruction(const EPrimaryEmotionAxis Axis, const bool bPositive)
	{
		switch (Axis)
		{
		case EPrimaryEmotionAxis::JoySadness:
			return bPositive ? TEXT("You are warm, cheerful and quick to joke.") : TEXT("You speak quietly and see little to be glad about.");
		case EPrimaryEmotionAxis::TrustDisgust:
			return bPositive ? TEXT("You are open and kind.") : TEXT("You are curt and let your dislike show.");
		case EPrimaryEmotionAxis::FearAnger:
			return bPositive ? TEXT("You are nervous, hesitate and look for reassurance.") : TEXT("You are irritable, blunt and quick to snap.");
		case EPrimaryEmotionAxis::SurpriseAnticipation:
			return bPositive ? TEXT("You are distracted and lose your thread.") : TEXT("You are wide awake, eager and want to know what comes next.");
		}
		return TEXT("");
	}
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
FString FDialogueMood::Describe(const ASettlerCharacter& Speaker, const ASettlerCharacter* Listener)
{
	FString Result;
	
	// Who is starving or freezing isn't in the mood for jokes, a critical need drowns out the emotion
	if (!DescribeNeeds(Result, Speaker))
	{
		DescribeEmotion(Result, Speaker);
	}
	DescribeRelationship(Result, Speaker, Listener);
	return Result;
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
bool FDialogueMood::DescribeNeeds(FString& Out, const ASettlerCharacter& Speaker)
{
	const UNeedsComponent* Needs = Speaker.GetNeedsComponent();
	if (!Needs)
		return false;
	
	// Only the strongest need, a small model can't act out several at once
	ENeedType StrongestNeed = ENeedType::Unknown;
	float StrongestValue = 0.0f;
	for (const ENeedType NeedType : TEnumRange<ENeedType>())
	{
		const float Value = Needs->GetNeedValue(NeedType);
		if (Value > StrongestValue && Needs->CalculateSeverity(NeedType) != ENeedSeverity::Normal)
		{
			StrongestNeed = NeedType;
			StrongestValue = Value;
		}
	}
	
	if (StrongestNeed == ENeedType::Unknown)
		return false;
	
	const bool bCritical = Needs->CalculateSeverity(StrongestNeed) == ENeedSeverity::Critical;
	Out.Appendf(TEXT("%s\n"), GetNeedInstruction(StrongestNeed, bCritical));
	return bCritical;
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
void FDialogueMood::DescribeEmotion(FString& Out, const ASettlerCharacter& Speaker)
{
	const USocialComponent* Social = Speaker.GetSocialComponent();
	if (!Social)
		return;
	
	const FEmotionSummary& Summary = Social->GetEmotionSummary();
	const EEmotionalLevel Level = Summary.MaxEmotionLevel;
	if (Level == EEmotionalLevel::Neutral)
	{
		Out.Append(TEXT("You are calm and matter-of-fact.\n"));
		return;
	}
	
	const TCHAR* Intensity = TEXT("It shows.");
	if (Level == EEmotionalLevel::Bad || Level == EEmotionalLevel::Good)
	{
		Intensity = TEXT("It only shows a little.");
	}
	else if (Level == EEmotionalLevel::Worst || Level == EEmotionalLevel::Best)
	{
		Intensity = TEXT("You can't hide it at all.");
	}
	
	const bool bPositive = Level > EEmotionalLevel::Neutral;
	Out.Appendf(TEXT("You feel %s. %s %s\n"), *GetEmotionDescription(Summary.MaxEmotion, Level), GetEmotionInstruction(Summary.MaxEmotion, bPositive), Intensity);
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
void FDialogueMood::DescribeRelationship(FString& Out, const ASettlerCharacter& Speaker, const ASettlerCharacter* Listener)
{
	const USocialComponent* Social = Speaker.GetSocialComponent();
	const USocialComponent* ListenerSocial = Listener ? Listener->GetSocialComponent() : nullptr;
	
	FString Relationship;
	if (!Social || !ListenerSocial || !Social->QueryRelationship(Relationship, ListenerSocial) || Relationship == TEXT("neutral"))
	{
		Out.Append(TEXT("You haven't made up your mind about the person you are talking to.\n"));
	}
	else
	{
		Out.Appendf(TEXT("You feel %s toward the person you are talking to. Let them notice.\n"), *Relationship);
	}
}
