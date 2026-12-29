#pragma once

//--------------------------------------------------------------------------------------------------------------------------------------------------------
#include "WorldState.h"

class IAgent;
class UAbstractAction;
class UAbstractGoal;

//--------------------------------------------------------------------------------------------------------------------------------------------------------
struct FPlanStep
{
	const UAbstractAction* Action = nullptr;
	FWorldState WorldState;

	void WriteToLog() const;
};

//--------------------------------------------------------------------------------------------------------------------------------------------------------
class FPlanner
{
public:
	//----------------------------------------------------------------------------------------------------------------------------------------------------
	FPlanner();
	~FPlanner();

	//----------------------------------------------------------------------------------------------------------------------------------------------------
	bool FindValidPlan(IAgent& Agent, const UAbstractGoal* Goal, FWorldState& GoalState, float& Cost);
	bool GeneratePlan(IAgent& Agent, const UAbstractGoal* Goal, const FWorldState& GoalState, TArray<FPlanStep>& Plan);
	
private:
	//----------------------------------------------------------------------------------------------------------------------------------------------------
	struct FNode
	{
		int32 Id = 0;
		const UAbstractAction* Action = nullptr;
		FNode* Parent = nullptr;

		FWorldState CurrentState;
		FWorldState GoalState;

		int32 CostFromStart = 0;
		int32 EstimatedCostToGoal = 0;
		int32 TotalCost = 0;
		int32 TotalPrecedence = 0;
	};

	struct FNodePriorityPredicate
	{
		bool operator()(const FNode& A, const FNode& B) const
		{
			return A.TotalCost != B.TotalCost ? A.TotalCost < B.TotalCost : A.TotalPrecedence > B.TotalPrecedence;
		}
	};

	//----------------------------------------------------------------------------------------------------------------------------------------------------
	FNode* Allocate();
	static void ResetNode(FNode* Node);
	void ReleaseActiveNodes();

	static void Merge(const FWorldState& AgentState, const FWorldState& GoalState, FWorldState& CurrentState);
	void AddToOpenList(FNode* Node);
	FNode* PopFromOpenList();

	static bool IsPlanValid(IAgent* Agent, const UAbstractGoal* Goal, const FNode* Node);
	void UpdateNeighborActions(IAgent* Agent, const FNode* Node);

	static int32 CalculateCostFromStart(IAgent* Agent, const FNode* Node, FNode* NextNode);
	static int32 EstimateCostToGoal(IAgent* Agent, FNode* Node);

	static void CreatePlanFromNodes(IAgent& Agent, const FNode* Node, TArray<FPlanStep>& Plan);
	
	//----------------------------------------------------------------------------------------------------------------------------------------------------
	TArray<FNode*> OpenList;
	TArray<FNode*> NodePool;
	TArray<FNode*> ActiveNodes;
	int32 NextNodeId = 0;
	TArray<const UAbstractAction*> NeighborActions;
	FNode* RootNode = nullptr;
	FNode* FinalNode = nullptr;
};