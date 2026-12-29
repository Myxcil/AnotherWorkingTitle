// (c) 2025 MK

#include "AI/DialogueLLMService.h"

#include "LlamaComponent.h"

DEFINE_LOG_CATEGORY(LogLLM);

//--------------------------------------------------------------------------------------------------------------------------------------------------------
namespace
{
	// Only expected if the model repeats the role header that is already part of the prompt
	const FString AssistantHeader = TEXT("<|start_header_id|>assistant<|end_header_id|>");
	
	// Llama-Unreal error codes: sampler / speculative decoding setup, generation continues normally
	bool IsWarningOnly(const int32 ErrorCode) { return ErrorCode == 12 || ErrorCode == 13; }
	
	// Llama-Unreal error codes: prompt could not be inserted (e.g. context is full), but the plugin generates a response anyway
	bool IsPromptError(const int32 ErrorCode) { return ErrorCode >= 21 && ErrorCode <= 23; }
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UDialogueLLMService::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UDialogueLLMService::Deinitialize()
{
	if (LlamaComponent)
	{
		LlamaComponent->OnModelLoaded.Clear();
		LlamaComponent->OnError.Clear();
		LlamaComponent->OnTokenGenerated.Clear();
		LlamaComponent->OnResponseGenerated.Clear();
		LlamaComponent->OnEndOfStream.Clear();
	}
	
	LlamaComponent = nullptr;
	PendingRequests.Reset();
	bModelReady = false;
	Super::Deinitialize();
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UDialogueLLMService::RegisterLlamaComponent(ULlamaComponent* InLlamaComponent)
{
	if (!EnsureModelCopiedToSavedModels(ModelFileName))
		return;
	
	if (LlamaComponent != InLlamaComponent)
	{
		// Don't wait for a stream of the previous component
		bRequestStop = false;
		ActiveRequestId.Invalidate();
	}
	
	LlamaComponent = InLlamaComponent;
	if (LlamaComponent)
	{
		LlamaComponent->OnModelLoaded.AddUniqueDynamic(this, &ThisClass::HandleModelLoaded);
		LlamaComponent->OnError.AddUniqueDynamic(this, &ThisClass::HandleError);
		LlamaComponent->OnTokenGenerated.AddUniqueDynamic(this, &ThisClass::HandleTokenGenerated);
		LlamaComponent->OnResponseGenerated.AddUniqueDynamic(this, &ThisClass::HandleResponseGenerated);
		LlamaComponent->OnEndOfStream.AddUniqueDynamic(this, &ThisClass::HandleEndOfStream);
	}
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
bool UDialogueLLMService::IsReady() const
{
	return bModelReady && IsValid(LlamaComponent);
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UDialogueLLMService::SetListener(ILLMServiceListener* InListener)
{
	Clear();
	ActiveOwner = InListener;
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
FGuid UDialogueLLMService::EnqueueRequest(FDialogueRequest& Request)
{
	check(ActiveOwner);
	Request.RequestId = FGuid::NewGuid();
	PendingRequests.Add(Request);
	TryStartNextRequest();
	return Request.RequestId;
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UDialogueLLMService::Clear()
{
	if (LlamaComponent && ActiveRequestId.IsValid())
	{
		bRequestStop = true;
		LlamaComponent->StopGeneration();
	}
	
	PendingRequests.Reset();
	
	ActiveRequestId.Invalidate();
	ActiveBuffer.Reset();
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
bool UDialogueLLMService::EnsureModelCopiedToSavedModels(const FString& InModelFileName) const
{
	if (InModelFileName.IsEmpty())
	{
		UE_LOG(LogLLM, Error, TEXT("EnsureModelCopiedToSavedModels: ModelFileName is empty."));
		return false;
	}

	IPlatformFile& PF = FPlatformFileManager::Get().GetPlatformFile();

	const FString SavedModelsDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Models"));
	const FString DestPath      = FPaths::Combine(SavedModelsDir, InModelFileName);

	if (PF.FileExists(*DestPath))
	{
		return true;
	}

	const FString SrcPath = FPaths::Combine(FPaths::ProjectContentDir(), ContentModelSubDir, InModelFileName);

	if (!PF.FileExists(*SrcPath))
	{
		UE_LOG(LogLLM, Error, TEXT("LLM model not found at '%s'. Ensure it is staged as Non-UFS (Packaging -> Additional Non-Asset Directories to Copy)."), *SrcPath);
		return false;
	}

	if (!PF.CreateDirectoryTree(*SavedModelsDir))
	{
		UE_LOG(LogLLM, Error, TEXT("Failed to create directory '%s'."), *SavedModelsDir);
		return false;
	}

	if (!PF.CopyFile(*DestPath, *SrcPath))
	{
		UE_LOG(LogLLM, Error, TEXT("Failed to copy model from '%s' to '%s'."), *SrcPath, *DestPath);
		return false;
	}

	UE_LOG(LogLLM, Log, TEXT("Copied LLM model to '%s'."), *DestPath);
	return true;
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UDialogueLLMService::HandleModelLoaded(const FString& ModelName)
{
	bModelReady = true;
	UE_LOG(LogLLM, Log, TEXT("Model loaded: '%s'."), *ModelName);
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UDialogueLLMService::HandleTokenGenerated(const FString& Token)
{
	if (bRequestStop || !ActiveRequestId.IsValid() || !ActiveOwner)
		return;
	
	if (bStreamStarted)
	{
		ActiveOwner->OnTokenGenerated(ActiveRequestId, Token);
		return;
	}
	
	// Hold back the beginning until it's clear that it isn't (a part of) the role header
	ActiveBuffer += Token;
	if (AssistantHeader.StartsWith(ActiveBuffer, ESearchCase::CaseSensitive))
		return;
	
	FString Text = ActiveBuffer;
	SanitizeInPlace(Text);
	if (Text.IsEmpty())
		return;
	
	bStreamStarted = true;
	ActiveOwner->OnTokenGenerated(ActiveRequestId, Text);
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UDialogueLLMService::HandleResponseGenerated(const FString& FullText)
{
	UE_LOG(LogLLM, Log, TEXT("HandleResponseGenerated: %s"), *FullText);
	
	if (bRequestStop)
		return;

	if (!ActiveRequestId.IsValid())
		return;
	
	ActiveBuffer = FullText;
	SanitizeInPlace(ActiveBuffer);

	if (ActiveOwner)
	{
		ActiveOwner->OnResponseGenerated(ActiveRequestId, ActiveBuffer);
	}

	ActiveRequestId.Invalidate();
	
	TryStartNextRequest();
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UDialogueLLMService::HandleError(const FString& ErrorMessage, int32 ErrorCode)
{
	UE_LOG(LogLLM, Warning, TEXT("HandleError: %s, code=%d"), *ErrorMessage, ErrorCode);
	
	if (IsWarningOnly(ErrorCode))
		return;
	
	// Not related to a request, e.g. loading the model failed
	if (!ActiveRequestId.IsValid() && !bRequestStop)
		return;
	
	// Queued requests don't contain an answer to the failed one, so drop them as well
	TArray<FGuid> FailedRequestIds;
	if (ActiveRequestId.IsValid())
	{
		FailedRequestIds.Add(ActiveRequestId);
		for (const FDialogueRequest& Request : PendingRequests)
		{
			FailedRequestIds.Add(Request.RequestId);
		}
		PendingRequests.Reset();
	}
	
	ActiveBuffer.Reset();
	ActiveRequestId.Invalidate();
	
	if (IsPromptError(ErrorCode))
	{
		// Skip the response that is going to be generated anyway
		bRequestStop = true;
		if (LlamaComponent)
		{
			LlamaComponent->StopGeneration();
		}
	}
	else
	{
		// Generation has been aborted, there won't be an end of stream
		bRequestStop = false;
	}
	
	for (const FGuid& FailedRequestId : FailedRequestIds)
	{
		if (ActiveOwner)
		{
			ActiveOwner->OnError(FailedRequestId, ErrorMessage);
		}
	}
	
	TryStartNextRequest();
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UDialogueLLMService::HandleEndOfStream(bool bStopSequenceTriggered, float TokensPerSecond)
{
	const bool bWasRequested = bRequestStop;
	bRequestStop = false;
	if (bWasRequested)
	{
		TryStartNextRequest();
	}
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UDialogueLLMService::TryStartNextRequest()
{
	if (ActiveRequestId.IsValid())
		return;
	
	if (PendingRequests.IsEmpty())
		return;
	
	if (!LlamaComponent)
		return;
	
	if (!bModelReady)
		return;
	
	if (bRequestStop)
		return;
	
	const FDialogueRequest Request = PendingRequests[0];
	PendingRequests.RemoveAt(0);
	StartRequestInternal(Request);
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UDialogueLLMService::StartRequestInternal(const FDialogueRequest& Request)
{
	ActiveBuffer.Empty();
	bStreamStarted = false;
	
	ActiveRequestId = Request.RequestId;
	
	int32 LastUserMessage = INDEX_NONE;
	for (int32 I=Request.Messages.Num()-1; I >= 0; --I)
	{
		const FDialogueMessage& Message = Request.Messages[I];
		if (Message.Role == EChatTemplateRole::User)
		{
			LastUserMessage = I;
			break;
		}
	}
	
	// Each request is self-contained. Don't use bKeepSystemPrompt here: the plugin's rollback removes more tokens than it should
	// (it counts the end marker of the last response which isn't in the context) and shortens the system prompt with each request
	LlamaComponent->ResetContextHistory();
	
	UE_LOG(LogLLM, Log, TEXT("Send Prompt:"));
	for (int32 I=0; I < Request.Messages.Num(); ++I)
	{
		const FDialogueMessage& Message = Request.Messages[I];
		const bool bGenerateResponse = I == LastUserMessage;
		
		LlamaComponent->InsertTemplatedPrompt(Message.Content, Message.Role, bGenerateResponse, bGenerateResponse);
		
		// One log entry per line, otherwise filtering by category only shows the first line of each message
		const TCHAR* RoleName = Message.Role == EChatTemplateRole::System ? TEXT("SYSTEM") : Message.Role == EChatTemplateRole::User ? TEXT("USER") : TEXT("NPC");
		TArray<FString> Lines;
		Message.Content.ParseIntoArrayLines(Lines);
		for (const FString& Line : Lines)
		{
			UE_LOG(LogLLM, Log, TEXT("%s | %s"), RoleName, *Line);
		}
	}
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
void UDialogueLLMService::SanitizeInPlace(FString& InOutText)
{
	StripPrefixOnce(InOutText, AssistantHeader);
	InOutText = InOutText.TrimStart();
}

//--------------------------------------------------------------------------------------------------------------------------------------------------------
bool UDialogueLLMService::StripPrefixOnce(FString& InOutText, const FString& Prefix)
{
	if (InOutText.StartsWith(Prefix))
	{
		InOutText.RightChopInline(Prefix.Len(), EAllowShrinking::No);
		return true;
	}
	return false;
}
