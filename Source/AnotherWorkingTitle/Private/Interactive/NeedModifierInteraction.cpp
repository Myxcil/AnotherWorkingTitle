// (c) 2025 MK


#include "Interactive/NeedModifierInteraction.h"

#include "Settlers/NeedsComponent.h"
#include "Settlers/SettlerCharacter.h"

//------------------------------------------------------------------------------------------------------------------------------------------------------------
namespace 
{
	TArray<ANeedModifierInteraction*> AllNeedInteractions;
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
const TArray<ANeedModifierInteraction*>& ANeedModifierInteraction::GetInstances()
{
	return AllNeedInteractions;
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
ANeedModifierInteraction::ANeedModifierInteraction()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
void ANeedModifierInteraction::BeginPlay()
{
	Super::BeginPlay();
	AllNeedInteractions.Add(this);
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
void ANeedModifierInteraction::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	AllNeedInteractions.Remove(this);
	Super::EndPlay(EndPlayReason);
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
void ANeedModifierInteraction::BeginInteraction_Implementation(ASettlerCharacter* SettlerCharacter)
{
	// Takes over from an NPC if necessary. The character ticks this interaction, so the actor must not do it as well
	CurrentUser = SettlerCharacter;
	SetActorTickEnabled(false);
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
void ANeedModifierInteraction::EndInteraction_Implementation(ASettlerCharacter* SettlerCharacter)
{
	StopInteraction();
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
bool ANeedModifierInteraction::TickInteraction_Implementation(ASettlerCharacter* SettlerCharacter, float DeltaTime)
{
	return UpdateInteraction();
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
bool ANeedModifierInteraction::StartInteraction(ASettlerCharacter* Settler)
{
	if (!Settler || CurrentUser.IsValid())
		return false;
	
	CurrentUser = Settler;
	SetActorTickEnabled(true);
	return true;
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
void ANeedModifierInteraction::StopInteraction()
{
	CurrentUser.Reset();
	if (IsActorTickEnabled())
	{
		SetActorTickEnabled(false);
	}
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
void ANeedModifierInteraction::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	
	if (!UpdateInteraction())
	{
		StopInteraction();
	}
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
bool ANeedModifierInteraction::UpdateInteraction()
{
	const ASettlerCharacter* User = CurrentUser.Get();
	if (!User)
		return false;
	
	UNeedsComponent* NeedsComponent = User->GetNeedsComponent();
	check(NeedsComponent);
	
	NeedsComponent->ChangeNeedValue(AffectedType, NeedsValueDelta * GetDeltaTimeHour());
	
	const float NeedValue = NeedsComponent->GetNeedValue(AffectedType);
	return NeedsValueDelta < 0 ? NeedValue > SatisfiedThreshold : NeedValue < 1.0f;
}
