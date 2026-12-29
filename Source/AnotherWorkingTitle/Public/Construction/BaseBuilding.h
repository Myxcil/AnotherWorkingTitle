// (c) 2025 MK

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BaseBuilding.generated.h"

//------------------------------------------------------------------------------------------------------------------------------------------------------------
UCLASS(Abstract)
class ANOTHERWORKINGTITLE_API ABaseBuilding : public AActor
{
	GENERATED_BODY()

public:
	//--------------------------------------------------------------------------------------------------------------------------------------------------------
	static const TArray<ABaseBuilding*>& GetInstances();
	
	//--------------------------------------------------------------------------------------------------------------------------------------------------------
	ABaseBuilding();

	FString GetBuildingName() const { return DisplayName.ToString(); }
	void SetDisplayName(const FText& InDisplayName) { DisplayName = InDisplayName; }

protected:
	//--------------------------------------------------------------------------------------------------------------------------------------------------------
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	//--------------------------------------------------------------------------------------------------------------------------------------------------------
	// Set automatically if spawned by a building site
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Building")
	FText DisplayName;
};
