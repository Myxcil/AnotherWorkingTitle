// (c) 2025 MK

#pragma once

#include "CoreMinimal.h"
#include "AIConstants.h"
#include "Construction/BuildingSite.h"
#include "Interactive/NeedModifierArea.h"
#include "Interactive/NeedModifierInteraction.h"
#include "Inventory/Stockpile.h"
#include "Resources/ResourceNode.h"

//------------------------------------------------------------------------------------------------------------------------------------------------------------
class FAIBlackboard
{
public:
	//--------------------------------------------------------------------------------------------------------------------------------------------------------
	void SetResourceNode(AResourceNode* InResourceNode) { SetFlag(EBlackboardMask::ResourceNode); ResourceNode = InResourceNode; }
	AResourceNode* GetResourceNode() const { return IsSet(EBlackboardMask::ResourceNode) ? ResourceNode.Get() : nullptr; }
	
	void SetStockpile(AStockpile* InStockpile) { SetFlag(EBlackboardMask::Stockpile); Stockpile = InStockpile; }
	AStockpile* GetStockpile() const { return IsSet(EBlackboardMask::Stockpile) ? Stockpile.Get() : nullptr; }
	
	void SetBuildingSite(ABuildingSite* InBuildingSite) { SetFlag(EBlackboardMask::BuildingSite); BuildingSite = InBuildingSite; }
	ABuildingSite* GetBuildingSite() const { return IsSet(EBlackboardMask::BuildingSite) ? BuildingSite.Get() : nullptr; }
	
	void SetNeedsModifier(ANeedModifierArea* InNeedsModifier) { SetFlag(EBlackboardMask::NeedsModifier); NeedsModifier = InNeedsModifier; }
	ANeedModifierArea* GetNeedsModifier() const { return IsSet(EBlackboardMask::NeedsModifier) ? NeedsModifier.Get() : nullptr; }
	
	void SetNeedInteraction(ANeedModifierInteraction* InNeedInteraction) { SetFlag(EBlackboardMask::NeedInteraction); NeedInteraction = InNeedInteraction; }
	ANeedModifierInteraction* GetNeedInteraction() const { return IsSet(EBlackboardMask::NeedInteraction) ? NeedInteraction.Get() : nullptr; }
	
	//--------------------------------------------------------------------------------------------------------------------------------------------------------
	bool IsSet(EBlackboardMask Mask) const { return (Flags & AI_ENUM_TO_FLAG(Mask)) != 0; }

	void Clear(EBlackboardMask Mask) { Flags &= ~AI_ENUM_TO_FLAG(Mask); }
	void ClearAll() { Flags = 0; }
	
private:
	//--------------------------------------------------------------------------------------------------------------------------------------------------------
	void SetFlag(EBlackboardMask Mask) { Flags |= AI_ENUM_TO_FLAG(Mask); }
	
	//--------------------------------------------------------------------------------------------------------------------------------------------------------
	uint32 Flags = 0;
	TWeakObjectPtr<AResourceNode> ResourceNode;
	TWeakObjectPtr<AStockpile> Stockpile;
	TWeakObjectPtr<ABuildingSite> BuildingSite;
	TWeakObjectPtr<ANeedModifierArea> NeedsModifier;
	TWeakObjectPtr<ANeedModifierInteraction> NeedInteraction;
};
