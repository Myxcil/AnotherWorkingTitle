// (c) 2024 by Crenetic GmbH Studios

#include "AI/Planning/Planner.h"
#include "AI/IAgent.h"
#include "AI/Goals/AbstractGoal.h"
#include "AI/Actions/AbstractAction.h"
#include "HAL/IConsoleManager.h"

//-------------------------------------------------------------------------------------------------------------------------------------------------
namespace 
{
	int32 GDebugLogPlanning = 0;
	FAutoConsoleVariableRef CVarGDebugLogPlanning(TEXT("AIMgr.LogPlanning"), GDebugLogPlanning, TEXT("Toggles detail logging for planning.\n") TEXT("0 = Off (default.)\n") TEXT("1 = Detailed log for GOAP planner"), ECVF_Cheat);
}

//-------------------------------------------------------------------------------------------------------------------------------------------------
void FPlanStep::WriteToLog() const
{
	if (Action)
	{
		AI_LOG(TEXT("%s"), *Action->GetTypeName());
		WorldState.WriteToLog();
	}
}

//-------------------------------------------------------------------------------------------------------------------------------------------------
FPlanner::FPlanner()
{
	constexpr int32 NumPreallocNodes = 256;

	NodePool.Reserve(NumPreallocNodes);
	OpenList.Reserve(NumPreallocNodes);
	ActiveNodes.Reserve(NumPreallocNodes);

	for (int32 Index = 0; Index < NumPreallocNodes; ++Index)
	{
		FNode* Node = new FNode();
		Node->Id = ++NextNodeId;
		ResetNode(Node);
		NodePool.Add(Node);
	}
}

//-------------------------------------------------------------------------------------------------------------------------------------------------
FPlanner::~FPlanner()
{
	ReleaseActiveNodes();

	for (int32 Index = NodePool.Num() - 1; Index >= 0; --Index)
	{
		delete NodePool[Index];
	}

	NodePool.Empty();
}

//-------------------------------------------------------------------------------------------------------------------------------------------------
bool FPlanner::FindValidPlan(IAgent& Agent, const UAbstractGoal* Goal, FWorldState& GoalState, float& Cost)
{
	ReleaseActiveNodes();

	Cost = 0.0f;
	GoalState.Clear();

	if (Goal == nullptr)
	{
		AI_WARN(TEXT("%s failed to create plan: Goal is null"), *Agent.GetActorName());
		return false;
	}

	if (!Goal->EvaluatePriority(Agent))
	{
		AI_WARN(TEXT("%s failed to evaluate %s"), *Agent.GetActorName(), *Goal->GetTypeName());
		return false;
	}

	if (!Goal->Init(Agent, GoalState, true))
	{
		AI_WARN(TEXT("%s failed to init %s"), *Agent.GetActorName(), *Goal->GetTypeName());
		return false;
	}

	RootNode = Allocate();
	RootNode->GoalState = GoalState;
	Merge(Agent.GetWorldState(), RootNode->GoalState, RootNode->CurrentState);
	RootNode->EstimatedCostToGoal = RootNode->CurrentState.CountDifferences(RootNode->GoalState);
	RootNode->TotalCost = RootNode->EstimatedCostToGoal;

	AddToOpenList(RootNode);

	int32 NumIterations = 0;

	for (;;)
	{
		FNode* Node = PopFromOpenList();
		if (Node == nullptr)
		{
			AI_WARN(TEXT("%s openlist empty planning %s, numIterations=%d"), *Agent.GetActorName(), *Goal->GetTypeName(), NumIterations);
			break;
		}

		if (IsPlanValid(&Agent, Goal, Node))
		{
			AI_LOG(TEXT("%s plan for %s, numIterations=%d"), *Agent.GetActorName(), *Goal->GetTypeName(), NumIterations);
			FinalNode = Node;

			const FNode* Iter = FinalNode;
			FVector PlannedLocation = Agent.GetFeetPosition();
			FString Result;

			while (Iter->Action)
			{
				Result.Append(Iter->Action->GetTypeName());
				Result.AppendChar(',');

				const FNode* Parent = Iter->Parent;
				Cost += Iter->Action->CalculateRuntimeCost(Agent, Parent->GoalState, PlannedLocation);
				Iter = Parent;
			}

			AI_LOG(TEXT(" %s"), *Result);
			break;
		}

		UpdateNeighborActions(&Agent, Node);

		for (const UAbstractAction* NextAction : NeighborActions)
		{
			if (NextAction == Node->Action)
				continue;

			FNode* NextNode = Allocate();
			NextNode->Action = NextAction;
			NextNode->Parent = Node;

			NextNode->CostFromStart = CalculateCostFromStart(&Agent, Node, NextNode);
			NextNode->EstimatedCostToGoal = EstimateCostToGoal(&Agent, NextNode);
			NextNode->TotalCost = NextNode->CostFromStart + NextNode->EstimatedCostToGoal;
			NextNode->TotalPrecedence = Node->TotalPrecedence + NextAction->GetPrecedence();

			AddToOpenList(NextNode);
		}

		++NumIterations;
		if (NumIterations > 10000)
		{
			AI_WARN(TEXT("%s too many iterations on this plan %s"), *Agent.GetActorName(), *Goal->GetTypeName());
			break;
		}
	}

	const bool bSuccess = FinalNode != nullptr;
	if (!bSuccess)
	{
		ReleaseActiveNodes();
	}

	return bSuccess;
}

//-------------------------------------------------------------------------------------------------------------------------------------------------
bool FPlanner::GeneratePlan(IAgent& Agent, const UAbstractGoal* Goal, const FWorldState& GoalState, TArray<FPlanStep>& Plan)
{
	Plan.Empty();

	if (Goal == nullptr || FinalNode == nullptr || RootNode == nullptr)
	{
		ReleaseActiveNodes();
		return false;
	}

	const uint32 GoalMatchFlags = Goal->GetMatchFlags();
	if (GoalMatchFlags != 0 && !RootNode->GoalState.Matches(GoalState, GoalMatchFlags))
	{
		ReleaseActiveNodes();
		return false;
	}
	
	CreatePlanFromNodes(Agent, FinalNode, Plan);

	const bool bHasPlan = Plan.Num() > 0;
	ReleaseActiveNodes();

	return bHasPlan;
}

//-------------------------------------------------------------------------------------------------------------------------------------------------
void FPlanner::CreatePlanFromNodes(IAgent& Agent, const FNode* Node, TArray<FPlanStep>& Plan)
{
	const FNode* Iter = Node;

	Plan.Empty();

	while (Iter->Action != nullptr)
	{
		const FNode* Parent = Iter->Parent;

		FPlanStep& Step = Plan.AddDefaulted_GetRef();
		Step.Action = Iter->Action;
		Step.WorldState = Parent->GoalState;

		Iter = Parent;
	}
}

//-------------------------------------------------------------------------------------------------------------------------------------------------
FPlanner::FNode* FPlanner::Allocate()
{
	FNode* Node;

	if (NodePool.Num() == 0)
	{
		Node = new FNode();
		Node->Id = ++NextNodeId;
	}
	else
	{
		const int32 LastIndex = NodePool.Num() - 1;
		Node = NodePool[LastIndex];
		NodePool.RemoveAt(LastIndex, 1, EAllowShrinking::No);
	}

	ResetNode(Node);
	ActiveNodes.Add(Node);

	return Node;
}

//-------------------------------------------------------------------------------------------------------------------------------------------------
void FPlanner::ResetNode(FNode* Node)
{
	check(Node);

	Node->Action = nullptr;
	Node->Parent = nullptr;

	Node->CurrentState.Clear();
	Node->GoalState.Clear();

	Node->CostFromStart = 0;
	Node->EstimatedCostToGoal = 0;
	Node->TotalCost = 0;
	Node->TotalPrecedence = 0;
}

//-------------------------------------------------------------------------------------------------------------------------------------------------
void FPlanner::ReleaseActiveNodes()
{
	OpenList.Empty();
	NeighborActions.Empty();

	for (FNode* Node : ActiveNodes)
	{
		ResetNode(Node);
		NodePool.Add(Node);
	}

	ActiveNodes.Empty();

	RootNode = nullptr;
	FinalNode = nullptr;
}

//-------------------------------------------------------------------------------------------------------------------------------------------------
void FPlanner::Merge(const FWorldState& AgentState, const FWorldState& GoalState, FWorldState& CurrentState)
{
	for (int32 KeyIndex = 0; KeyIndex < WorldPropertyKeyCount; ++KeyIndex)
	{
		const EWorldPropertyKey Key = static_cast<EWorldPropertyKey>(KeyIndex);

		if (CurrentState.IsValid(Key))
			continue;

		const FWorldProperty* WorldPropertyGoal = GoalState.Get(Key);
		if (WorldPropertyGoal == nullptr)
			continue;

		const FWorldProperty* WorldPropertyAgent = AgentState.Get(Key);
		if (WorldPropertyAgent == nullptr)
			continue;

		CurrentState.Set(Key, WorldPropertyAgent);
	}
}

//-------------------------------------------------------------------------------------------------------------------------------------------------
void FPlanner::AddToOpenList(FNode* Node)
{
	check(Node);
	OpenList.HeapPush(Node, FNodePriorityPredicate());
}

//-------------------------------------------------------------------------------------------------------------------------------------------------
FPlanner::FNode* FPlanner::PopFromOpenList()
{
	if (OpenList.Num() == 0)
		return nullptr;

	FNode* Node = nullptr;
	OpenList.HeapPop(Node, FNodePriorityPredicate(), EAllowShrinking::No);

	return Node;
}

//-------------------------------------------------------------------------------------------------------------------------------------------------
bool FPlanner::IsPlanValid(IAgent* Agent, const UAbstractGoal* Goal, const FNode* Node)
{
	if (Node == nullptr || Node->Action == nullptr)
		return false;

	if (GDebugLogPlanning)
	{
		AI_LOG(TEXT("================= VALIDATE PLAN %s ================="), *Goal->GetTypeName());
        
		FString Result;
		const FNode* Iter = Node;
		while (Iter->Action)
		{
			Result.Append(Iter->Action->GetTypeName());
			Result.Appendf(TEXT("(%d),"), Iter->Id);
			Iter = Iter->Parent;
		}
		AI_LOG(TEXT("%s"), *Result);
	}
	
	FWorldState WorldState;
	const FNode* Iter = Node;
	const FNode* Parent = nullptr;
	Merge(Agent->GetWorldState(), Iter->CurrentState, WorldState);

	EWorldPropertyKey FailedKey;
	while (Iter->Action != nullptr)
	{
		Parent = Iter->Parent;
		const UAbstractAction* Action = Iter->Action;

		if (GDebugLogPlanning)
		{
			AI_LOG(TEXT("%s"), *Iter->Action->GetTypeName());
			Parent->CurrentState.WriteToLog();
			AI_LOG(TEXT("->"));
			Parent->GoalState.WriteToLog();
		}
		
		if (!Action->CanSolveWorldState(WorldState, Parent->GoalState))
		{
			if (GDebugLogPlanning)
			{
				AI_WARN(TEXT("Can't solve world state"));
			}
			return false;
		}

		if (!Action->ArePreconditionsSatisfied(WorldState, Parent->GoalState, FailedKey))
		{
			if (GDebugLogPlanning)
			{
				AI_WARN(TEXT("Failed precondition: %s"), *GetWorldPropertyKeyName(FailedKey));
			}
			return false;
		}

		if (!Action->AreContextPreconditionsSatisfied(*Agent, Parent->GoalState, true))
		{
			if (GDebugLogPlanning)
			{
				AI_WARN(TEXT("Failed context preconditions"));
			}
			return false;
		}

		Action->ApplyResults(*Agent, WorldState, Parent->GoalState);

		Iter = Parent;
	}

	TArray<EWorldPropertyKey> List;
	const int32 NumUnsatisfied = Parent->GoalState.CountUnsatisfied(WorldState, List);
	if (NumUnsatisfied > 0)
	{
		if (GDebugLogPlanning)
		{
			FString Result;
			for (const EWorldPropertyKey Key : List)
			{
				Result.Append(GetWorldPropertyKeyName(Key));
				Result.Append(TEXT(","));
			}
			AI_WARN(TEXT("Failed key(s): %s"), *Result);
		}
		return false;
	}

	return true;
}

//-------------------------------------------------------------------------------------------------------------------------------------------------
void FPlanner::UpdateNeighborActions(IAgent* Agent, const FNode* Node)
{
	NeighborActions.Empty();

	const FWorldState& WorldStateCurrent = Node->CurrentState;
	const FWorldState& WorldStateGoal = Node->GoalState;

	for (int32 KeyIndex = 0; KeyIndex < WorldPropertyKeyCount; ++KeyIndex)
	{
		const EWorldPropertyKey Key = static_cast<EWorldPropertyKey>(KeyIndex);

		const FWorldProperty* WorldPropertyCurrent = WorldStateCurrent.Get(Key);
		const FWorldProperty* WorldPropertyGoal = WorldStateGoal.Get(Key);

		if (WorldPropertyCurrent && WorldPropertyGoal)
		{
			if (WorldPropertyCurrent->Value != WorldPropertyGoal->Value || WorldPropertyCurrent->Type != WorldPropertyGoal->Type)
			{
				const TArray<const UAbstractAction*>& Actions = Agent->GetActions(Key);
				for (int32 ActionIndex = 0; ActionIndex < Actions.Num(); ++ActionIndex)
				{
					const UAbstractAction* Action = Actions[ActionIndex];
					if (Action != Node->Action)
					{
						if (!NeighborActions.Contains(Action))
						{
							if (Action->AreContextPreconditionsSatisfied(*Agent, WorldStateGoal, true))
							{
								NeighborActions.Add(Action);
							}
						}
					}
				}
			}
		}
	}

	if (NeighborActions.Num() > 1)
	{
		NeighborActions.Sort([](const UAbstractAction& a, const UAbstractAction& b)
		{
			return a.GetPrecedence() > b.GetPrecedence();
		});
	}
}

//-------------------------------------------------------------------------------------------------------------------------------------------------
int32 FPlanner::CalculateCostFromStart(IAgent* Agent, const FNode* Node, FNode* NextNode)
{
	NextNode->CurrentState = Node->CurrentState;
	NextNode->GoalState = Node->GoalState;
	return Node->CostFromStart + NextNode->Action->GetCost(*Agent, NextNode->GoalState);
}

//-------------------------------------------------------------------------------------------------------------------------------------------------
int32 FPlanner::EstimateCostToGoal(IAgent* Agent, FNode* Node)
{
	Node->Action->SolveWorldState(Node->CurrentState, Node->GoalState);
	Node->Action->ApplyPreconditions(*Agent, Node->GoalState);

	Merge(Agent->GetWorldState(), Node->GoalState, Node->CurrentState);

	return Node->CurrentState.CountDifferences(Node->GoalState);
}