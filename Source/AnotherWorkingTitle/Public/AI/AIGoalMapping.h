// (c) 2024 by Crenetic GmbH Studios

#pragma once 

//------------------------------------------------------------------------------------------------------------------------------------------------------------
namespace GoalPriorities
{
	//--------------------------------------------------------------------------------------------------------------------------------------------------------
	const TRange<float> PriorityScaleCollect(0.1f, 0.5f);
	const TRange<float> PriorityScaleDeposit( 0.25f, 0.6f);
	const TRange<float> PriorityScaleConstruct( 0.1f, 0.6f);

	//--------------------------------------------------------------------------------------------------------------------------------------------------------
	// Needs below this value are ignored, has to be higher than AAbstractNeedModifier::SatisfiedThreshold
	constexpr float NeedStartThreshold = 0.2f;
	// Minimum priority while satisfying a need: above all work goals (max 0.6), below critical needs (0.8)
	constexpr float NeedCommitmentFloor = 0.65f;
	// Another goal has to be more urgent by this amount to interrupt
	constexpr float NeedCommitmentMargin = 0.1f;
}

