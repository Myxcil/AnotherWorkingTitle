// (c) 2025 MK

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AI/DialogueLLMService.h"
#include "NPCDialogueComponent.generated.h"

class UGOAPAgentComponent;
class USocialComponent;

//--------------------------------------------------------------------------------------------------------------------------------------------------------
UCLASS()
class UDialogueGlobalPromptAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(MultiLine=true))
	FString Rules;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(MultiLine=true))
	FString Lore;
};

//--------------------------------------------------------------------------------------------------------------------------------------------------------
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNPCDialogueResponse, FGuid, RequestId, const FString&, FullText);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNPCDialogueToken, FGuid, RequestId, const FString&, Token);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNPCDialogueError, FGuid, RequestId, const FString&, ErrorText);

//--------------------------------------------------------------------------------------------------------------------------------------------------------
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class ANOTHERWORKINGTITLE_API UNPCDialogueComponent : public UActorComponent, public ILLMServiceListener
{
	GENERATED_BODY()

public:
	//----------------------------------------------------------------------------------------------------------------------------------------------------
	UNPCDialogueComponent();

	//----------------------------------------------------------------------------------------------------------------------------------------------------
	UFUNCTION(BlueprintCallable)
	void OnBeginDialog();
	UFUNCTION(BlueprintCallable)
	void OnEndDialog();
	UFUNCTION(BlueprintCallable)
	bool SendPlayerLine(const FString& PlayerText); // false if nothing was sent (empty text, model not ready or still answering)

	//----------------------------------------------------------------------------------------------------------------------------------------------------
	// ILLMServiceListener
	virtual void OnTokenGenerated(const FGuid& RequestId, const FString& TokenOrChunk) override;
	virtual void OnResponseGenerated(const FGuid& RequestId, const FString& FullText) override;
	virtual void OnError(const FGuid& RequestId, const FString& ErrorText) override;

	//----------------------------------------------------------------------------------------------------------------------------------------------------
	// Next piece of the running response, append it to the displayed text
	UPROPERTY(BlueprintAssignable)
	FOnNPCDialogueToken OnResponseToken;
	// Response finished, FullText replaces whatever has been streamed so far
	UPROPERTY(BlueprintAssignable)
	FOnNPCDialogueResponse OnResponse;
	// Request failed, there won't be an OnResponse for this RequestId
	UPROPERTY(BlueprintAssignable)
	FOnNPCDialogueError OnResponseError;

protected:
	//----------------------------------------------------------------------------------------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UDialogueGlobalPromptAsset> GlobalPromptAsset;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(MultiLine=true))
	FString Persona;
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="Dialogue")
	int32 MaxHistoryMessages = 6; // invented facts disappear together with old messages, so keep it short

	//----------------------------------------------------------------------------------------------------------------------------------------------------
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	//----------------------------------------------------------------------------------------------------------------------------------------------------
	UDialogueLLMService* GetService() const;
	void PruneHistoryIfNeeded();
	TArray<FDialogueMessage> BuildMessagesForRequest(const FString& PlayerText) const;
	FString GenerateUserMessage(const FString& PlayerText) const;

	//----------------------------------------------------------------------------------------------------------------------------------------------------
	UPROPERTY(Transient)
	TObjectPtr<UGOAPAgentComponent> Agent = nullptr;
	UPROPERTY(Transient)
	TObjectPtr<USocialComponent> PlayerSocial = nullptr;
	
	TArray<FDialogueMessage> History;
	TArray<FGuid> OwnedRequestIds;
	bool bInDialog = false;
};
