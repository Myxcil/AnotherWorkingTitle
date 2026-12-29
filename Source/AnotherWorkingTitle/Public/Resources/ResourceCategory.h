// (c) 2025 MK

#pragma once

#include "ResourceCategory.generated.h"

//------------------------------------------------------------------------------------------------------------------------------------------------------------
UENUM(BlueprintType)
enum class EResourceCategory : uint8
{
	Unknown, 
	
	RawMaterial,
	
	Food,
	Water,
	Medicine,
};