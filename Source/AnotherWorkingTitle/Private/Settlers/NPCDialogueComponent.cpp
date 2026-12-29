// (c) 2025 MK

#include "Settlers/NPCDialogueComponent.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "AI/DialogueFacts.h"
#include "AI/GOAPAgentComponent.h"
#include "Settlers/NeedsComponent.h"
#include "Settlers/SettlerCharacter.h"
#include "Settlers/SocialComponent.h"

//--------------------------------------------------------------------------------------------------------------------------------------------------------
UNPCDialogueComponent::UNPCDialogueComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UNPCDialogueComponent::BeginPlay()
{
	Super::BeginPlay();
	
	if (!GlobalPromptAsset)
	{
		UE_LOG(LogLLM, Warning, TEXT("No prompt asset assigned to %s"), *GetPathName());
		DestroyComponent();
		return;
	}

	const AActor* Owner = GetOwner();
	check(Owner);
	
	Social = Owner->GetComponentByClass<USocialComponent>();
	check(Social);
	Needs = Owner->GetComponentByClass<UNeedsComponent>();
	check(Needs);
	Agent = Owner->GetComponentByClass<UGOAPAgentComponent>();
	check(Agent);

	const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	check(PlayerPawn);
	PlayerSocial = PlayerPawn->GetComponentByClass<USocialComponent>();
	check(PlayerSocial);
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UNPCDialogueComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bInDialog)
	{
		OnEndDialog();
	}
	
	Super::EndPlay(EndPlayReason);
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
UDialogueLLMService* UNPCDialogueComponent::GetService() const
{
	if (!GetWorld()) 
		return nullptr;
	
	if (UGameInstance* GI = GetWorld()->GetGameInstance())
	{
		return GI->GetSubsystem<UDialogueLLMService>();
	}
	
	return nullptr;
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UNPCDialogueComponent::OnBeginDialog()
{
	check(!bInDialog);
	bInDialog = true;
	
	OwnedRequestIds.Reset();

	if (UDialogueLLMService* Service = GetService())
	{
		Service->SetListener(this);
	}
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UNPCDialogueComponent::OnEndDialog()
{
	check(bInDialog);
	bInDialog = false;
	
	if (UDialogueLLMService* Service = GetService())
	{
		Service->SetListener(nullptr);
	}
	
	// Forget a line that won't be answered anymore
	if (!History.IsEmpty() && History.Last().Role == EChatTemplateRole::User)
	{
		History.Pop();
	}
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
bool UNPCDialogueComponent::SendPlayerLine(const FString& PlayerText)
{
	if (PlayerText.IsEmpty())
		return false;
	
	// One line at a time, the next prompt has to contain the answer to this one
	if (!OwnedRequestIds.IsEmpty())
		return false;
	
	UDialogueLLMService* Service = GetService();
	if (!Service || !Service->IsReady())
		return false;

	FDialogueRequest Req;
	Req.Messages = BuildMessagesForRequest(PlayerText);
	
	const FGuid RequestId = Service->EnqueueRequest(Req);
	OwnedRequestIds.Add(RequestId);

	History.Add({ EChatTemplateRole::User, PlayerText });
	return true;
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UNPCDialogueComponent::OnTokenGenerated(const FGuid& RequestId, const FString& TokenOrChunk)
{
	if (OwnedRequestIds.Contains(RequestId))
	{
		OnResponseToken.Broadcast(RequestId, TokenOrChunk);
	}
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UNPCDialogueComponent::OnResponseGenerated(const FGuid& RequestId, const FString& FullText)
{
	if (OwnedRequestIds.Contains(RequestId))
	{
		OwnedRequestIds.Remove(RequestId);
		
		History.Add({ EChatTemplateRole::Assistant, FullText });
		PruneHistoryIfNeeded();
		
		OnResponse.Broadcast(RequestId, FullText);
	}
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UNPCDialogueComponent::OnError(const FGuid& RequestId, const FString& ErrorText)
{
	if (OwnedRequestIds.Contains(RequestId))
	{
		OwnedRequestIds.Remove(RequestId);
		
		// This line was never answered
		if (!History.IsEmpty() && History.Last().Role == EChatTemplateRole::User)
		{
			History.Pop();
		}
		
		OnResponseError.Broadcast(RequestId, ErrorText);
	}
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
TArray<FDialogueMessage> UNPCDialogueComponent::BuildMessagesForRequest(const FString& PlayerText) const
{
	// The service starts with an empty context for each request, so always send everything:
	// system prompt (never changes), recent conversation, current facts together with the new line
	TArray<FDialogueMessage> Out;
	Out.Add({ EChatTemplateRole::System, FString::Join(TArray<FString>{ GlobalPromptAsset->Rules, GlobalPromptAsset->Lore, Persona }, TEXT("\n\n")) });
	Out.Append(History);
	Out.Add({ EChatTemplateRole::User, GenerateUserMessage(PlayerText) });
	return Out;
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UNPCDialogueComponent::PruneHistoryIfNeeded()
{
	while (History.Num() > FMath::Max(MaxHistoryMessages, 0))
	{
		History.RemoveAt(0);
	}
	
	// Don't start with an answer to a line that is already gone
	while (!History.IsEmpty() && History[0].Role == EChatTemplateRole::Assistant)
	{
		History.RemoveAt(0);
	}
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UNPCDialogueComponent::TakeWorldSnapshot(FWorldSnapshot& Snapshot) const
{
	Social->QueryEmotionalState(Snapshot.Mood);
	Snapshot.Mood.TrimStartAndEndInline();
	
	Social->QueryRelationship(Snapshot.Relationship, PlayerSocial);
	Snapshot.Relationship.TrimStartAndEndInline();
	
	Needs->QueryState(Snapshot.Need);
	Snapshot.Need.TrimStartAndEndInline();
	if (Snapshot.Need.IsEmpty())
	{
		Snapshot.Need = TEXT("none");
	}	
	
	Agent->QueryState(Snapshot.Goal);
	Snapshot.Goal.TrimStartAndEndInline();
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
FString UNPCDialogueComponent::GenerateUserMessage(const FString& PlayerText) const
{
	FString Result;
	
	if (const ASettlerCharacter* Speaker = Cast<ASettlerCharacter>(GetOwner()))
	{
		const ASettlerCharacter* Listener = PlayerSocial ? Cast<ASettlerCharacter>(PlayerSocial->GetOwner()) : nullptr;
		Result.Append(TEXT("[Everything you know right now]\n"));
		Result.Append(FDialogueFacts::Describe(*Speaker, Listener));
	}
	
	FWorldSnapshot Snapshot;
	TakeWorldSnapshot(Snapshot);
	Result.Append(TEXT("\n[How you are right now]\n"));
	Result.Appendf(TEXT("- Need: %s\n"), *Snapshot.Need);
	Result.Appendf(TEXT("- Mood: %s\n"), *Snapshot.Mood);
	Result.Appendf(TEXT("- Feeling toward the person you are talking to: %s\n"), *Snapshot.Relationship);
	Result.Appendf(TEXT("- What you were doing: %s\n"), *Snapshot.Goal);
	
	Result.Append(TEXT("\n[They say to you]\n"));
	Result.Append(PlayerText);
	return Result;
}
