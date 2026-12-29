// (c) 2025 MK

#include "AI/DialogueFacts.h"

#include "EngineUtils.h"
#include "GameTimeSubsystem.h"
#include "AI/AIHelper.h"
#include "AI/DialogueLLMService.h"
#include "Construction/BaseBuilding.h"
#include "Construction/BuildingSite.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Inventory/InventoryComponent.h"
#include "Inventory/Stockpile.h"
#include "Resources/ResourceDefinition.h"
#include "Resources/ResourceNode.h"
#include "Resources/ResourceRegistrySubsystem.h"
#include "Settlers/SettlerCharacter.h"

//------------------------------------------------------------------------------------------------------------------------------------------------------------
namespace
{
	FString JoinOrNone(const TArray<FString>& List)
	{
		return List.IsEmpty() ? FString(TEXT("none")) : FString::Join(List, TEXT(", "));
	}
	
	// "tent, tent, campfire" -> "2 x tent, campfire"
	FString JoinCounted(const TArray<FString>& List)
	{
		TMap<FString, int32> Counts;
		for (const FString& Name : List)
		{
			++Counts.FindOrAdd(Name.ToLower());
		}
		
		TArray<FString> Result;
		for (const TPair<FString, int32>& Iter : Counts)
		{
			Result.Add(Iter.Value > 1 ? FString::Printf(TEXT("%d x %s"), Iter.Value, *Iter.Key) : Iter.Key);
		}
		return JoinOrNone(Result);
	}
	
	// "about 40 meters to the north-east", assumes that the world's X axis points north
	FString DescribePlace(const FVector& From, const FVector& To)
	{
		static const TCHAR* Directions[] = { TEXT("north"), TEXT("north-east"), TEXT("east"), TEXT("south-east"), TEXT("south"), TEXT("south-west"), TEXT("west"), TEXT("north-west") };
		
		const FVector Delta = To - From;
		const int32 Meters = FMath::RoundToInt32(Delta.Size2D() / 1000.0) * 10;
		if (Meters < 10)
			return TEXT("right here");
		
		const int32 Index = FMath::RoundToInt32(FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X)) / 45.0) & 7;
		return FString::Printf(TEXT("about %d meters to the %s"), Meters, Directions[Index]);
	}
	
	// Uses the id because display names are localized
	FString GetResourceName(const UResourceDefinition& Resource)
	{
		return Resource.Id.ToString().ToLower();
	}
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
FString FDialogueFacts::Describe(const ASettlerCharacter& Speaker, const ASettlerCharacter* Listener)
{
	FString Result;
	if (const UWorld* World = Speaker.GetWorld())
	{
		DescribeTime(Result, *World);
	}
	DescribePeople(Result, Speaker, Listener);
	DescribeBuildings(Result);
	DescribeResources(Result, Speaker);
	return Result;
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
void FDialogueFacts::DescribePeople(FString& Out, const ASettlerCharacter& Speaker, const ASettlerCharacter* Listener)
{
	TArray<FString> Living;
	TArray<FString> Dead;
	int32 NumUnnamed = 0;
	
	for (TActorIterator<ASettlerCharacter> It(Speaker.GetWorld()); It; ++It)
	{
		const ASettlerCharacter* Settler = *It;
		if (Settler == &Speaker || Settler == Listener)
			continue;
		
		const FString Name = Settler->GetSettlerName();
		if (Name.IsEmpty())
		{
			UE_LOG(LogLLM, Warning, TEXT("%s has no settler name, NPCs can't talk about them"), *Settler->GetName());
			++NumUnnamed;
			continue;
		}
		(Settler->IsDead() ? Dead : Living).Add(Name);
	}
	
	const FString ListenerName = Listener ? Listener->GetSettlerName() : FString();
	if (ListenerName.IsEmpty())
	{
		Out.Append(TEXT("- You are talking to: a newcomer, you don't know their name\n"));
	}
	else
	{
		Out.Appendf(TEXT("- You are talking to: %s\n"), *ListenerName);
	}
	
	if (NumUnnamed > 0)
	{
		Living.Add(FString::Printf(TEXT("%d more"), NumUnnamed));
	}
	
	if (Living.IsEmpty())
	{
		Out.Append(TEXT("- Nobody else lives here, you are on your own\n"));
	}
	else
	{
		Out.Appendf(TEXT("- You live here together with: %s. Nobody else\n"), *JoinOrNone(Living));
	}
	
	if (!Dead.IsEmpty())
	{
		Out.Appendf(TEXT("- Died: %s\n"), *JoinOrNone(Dead));
	}
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
void FDialogueFacts::DescribeBuildings(FString& Out)
{
	TArray<FString> Buildings;
	for (const ABaseBuilding* Building : ABaseBuilding::GetInstances())
	{
		if (!Building)
			continue;
		
		const FString Name = Building->GetBuildingName();
		if (Name.IsEmpty())
		{
			UE_LOG(LogLLM, Warning, TEXT("%s has no display name, NPCs can't talk about it"), *Building->GetName());
			continue;
		}
		Buildings.Add(Name);
	}
	
	Out.Appendf(TEXT("- Finished buildings: %s\n"), *JoinCounted(Buildings));
	
	TArray<FString> Sites;
	for (const ABuildingSite* BuildingSite : ABuildingSite::GetInstances())
	{
		if (BuildingSite)
		{
			Sites.Add(BuildingSite->GetBuildingName());
		}
	}
	Out.Appendf(TEXT("- What you are building at the moment, not finished yet: %s\n"), *JoinCounted(Sites));
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
void FDialogueFacts::DescribeResources(FString& Out, const ASettlerCharacter& Speaker)
{
	// Stockpile, including known resources that are missing
	if (AStockpile::GetInstances().IsEmpty())
	{
		Out.Append(TEXT("- Stockpile: there is none\n"));
	}
	else
	{
		TMap<const UResourceDefinition*, int32> Amounts;
		if (const UGameInstance* GameInstance = Speaker.GetGameInstance())
		{
			if (const UResourceRegistrySubsystem* Registry = GameInstance->GetSubsystem<UResourceRegistrySubsystem>())
			{
				for (const UResourceDefinition* Resource : Registry->GetAllResources())
				{
					Amounts.Add(Resource, 0);
				}
			}
		}
		for (const AStockpile* Stockpile : AStockpile::GetInstances())
		{
			Stockpile->GetSettlementStock().Collect(Amounts);
		}
		
		TArray<FString> Stock;
		TArray<FString> Missing;
		for (const TPair<const UResourceDefinition*, int32>& Iter : Amounts)
		{
			if (Iter.Key)
			{
				const FString Name = GetResourceName(*Iter.Key);
				if (Iter.Value > 0)
				{
					Stock.Add(FString::Printf(TEXT("%d %s"), Iter.Value, *Name));
				}
				else
				{
					Missing.Add(FString::Printf(TEXT("no %s"), *Name));
				}
			}
		}
		
		Out.Appendf(TEXT("- In the stockpile: %s"), Stock.IsEmpty() ? TEXT("nothing, it is empty") : *FString::Join(Stock, TEXT(", ")));
		if (!Missing.IsEmpty())
		{
			Out.Appendf(TEXT(". There is %s"), *FString::Join(Missing, TEXT(", ")));
		}
		Out.Append(TEXT("\n"));
		
		if (const AStockpile* Nearest = FAIHelper::FindNearestStockpile(Speaker.GetFeetPosition()))
		{
			Out.Appendf(TEXT("- The stockpile is %s\n"), *DescribePlace(Speaker.GetFeetPosition(), Nearest->GetActorLocation()));
		}
	}
	
	// Around the settlement
	TSet<const UResourceDefinition*> Resources;
	for (const AResourceNode* ResourceNode : AResourceNode::GetInstances())
	{
		if (ResourceNode && ResourceNode->CanHarvest() && ResourceNode->GetResource())
		{
			Resources.Add(ResourceNode->GetResource());
		}
	}
	
	const FVector Position = Speaker.GetFeetPosition();
	TArray<FString> Gatherable;
	for (const UResourceDefinition* Resource : Resources)
	{
		if (const AResourceNode* Nearest = FAIHelper::FindNearestResourceNode(Position, Resource))
		{
			Gatherable.Add(FString::Printf(TEXT("%s (%s)"), *GetResourceName(*Resource), *DescribePlace(Position, Nearest->GetActorLocation())));
		}
	}
	Out.Appendf(TEXT("- Can be found nearby, but nobody has collected it yet: %s\n"), *JoinOrNone(Gatherable));
	
	// Own inventory
	if (const UInventoryComponent* InventoryComponent = Speaker.GetInventoryComponent())
	{
		TMap<const UResourceDefinition*, int32> Amounts;
		InventoryComponent->GetInventory().Collect(Amounts);
		
		TArray<FString> Carried;
		for (const TPair<const UResourceDefinition*, int32>& Iter : Amounts)
		{
			if (Iter.Key && Iter.Value > 0)
			{
				Carried.Add(FString::Printf(TEXT("%d %s"), Iter.Value, *GetResourceName(*Iter.Key)));
			}
		}
		Out.Appendf(TEXT("- You carry: %s\n"), Carried.IsEmpty() ? TEXT("nothing") : *FString::Join(Carried, TEXT(", ")));
	}
}

//------------------------------------------------------------------------------------------------------------------------------------------------------------
void FDialogueFacts::DescribeTime(FString& Out, const UWorld& World)
{
	const UGameTimeSubsystem* GameTime = World.GetSubsystem<UGameTimeSubsystem>();
	if (!GameTime)
		return;
	
	const float Hour = GameTime->GetNormalizedGameTime() * 24.0f;
	const TCHAR* TimeOfDay = TEXT("It is night, dark outside and the sun is gone");
	if (Hour >= 5.0f && Hour < 11.0f)
	{
		TimeOfDay = TEXT("It is morning");
	}
	else if (Hour >= 11.0f && Hour < 17.0f)
	{
		TimeOfDay = TEXT("It is the middle of the day");
	}
	else if (Hour >= 17.0f && Hour < 22.0f)
	{
		TimeOfDay = TEXT("It is evening, the day is almost over");
	}
	Out.Appendf(TEXT("- %s\n"), TimeOfDay);
}
