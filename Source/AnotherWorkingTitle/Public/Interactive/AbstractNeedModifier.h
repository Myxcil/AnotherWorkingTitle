// (c) 2025 MK

#pragma once

#include "CoreMinimal.h"
#include "Construction/BaseBuilding.h"
#include "Settlers/Needs.h"
#include "AbstractNeedModifier.generated.h"

class UGameTimeSubsystem;

//------------------------------------------------------------------------------------------------------------------------------------------------------------
UCLASS(Abstract)
class ANOTHERWORKINGTITLE_API AAbstractNeedModifier : public ABaseBuilding
{
	GENERATED_BODY()

public:
	//--------------------------------------------------------------------------------------------------------------------------------------------------------
	AAbstractNeedModifier();

protected:
	//--------------------------------------------------------------------------------------------------------------------------------------------------------
	virtual void BeginPlay() override;
	
public:
	//--------------------------------------------------------------------------------------------------------------------------------------------------------
	ENeedType GetAffectedType() const { return AffectedType; }
	float GetNeedDelta() const { return NeedsValueDelta; }
	float GetSatisfiedThreshold() const { return SatisfiedThreshold; }

protected:
	//--------------------------------------------------------------------------------------------------------------------------------------------------------
	float GetDeltaTimeHour() const;
	float GetGameHourToRealSeconds(const float GameHour) const;
	
	//--------------------------------------------------------------------------------------------------------------------------------------------------------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Needs")
	ENeedType AffectedType = ENeedType::Fatigue;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Needs")
	float NeedsValueDelta = 0.0f;
	// Need counts as satisfied at or below this value. Needs grow each frame, so waiting for exactly 0 isn't reliable
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Needs", meta=(ClampMin="0.0", ClampMax="1.0"))
	float SatisfiedThreshold = 0.05f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Needs")
	TObjectPtr<UTexture2D> EffectIcon = nullptr;

private:
	//--------------------------------------------------------------------------------------------------------------------------------------------------------
	TWeakObjectPtr<const UGameTimeSubsystem> GameTimeSubsystemPtr;
};
