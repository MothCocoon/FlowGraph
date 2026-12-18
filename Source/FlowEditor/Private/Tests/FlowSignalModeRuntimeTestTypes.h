// Copyright https://github.com/MothCocoon/FlowGraph/graphs/contributors
#pragma once

#include "Nodes/FlowNode.h"

#include "FlowSignalModeRuntimeTestTypes.generated.h"

UCLASS(Hidden, NotBlueprintable, NotPlaceable, meta = (ExcludeFromFlowCatalog))
class UFlowSignalModeTestNode : public UFlowNode
{
	GENERATED_BODY()

public:
	virtual void ExecuteInput(const FName& PinName) override
	{
		++ExecuteInputCount;
		TriggerOutput(DefaultOutputPin.PinName, true);
	}

	virtual void Cleanup() override
	{
		++CleanupCount;
		Super::Cleanup();
	}

	int32 ExecuteInputCount = 0;
	int32 CleanupCount = 0;
};

UCLASS(Hidden, NotBlueprintable, NotPlaceable, meta = (ExcludeFromFlowCatalog))
class UFlowSignalModeRestrictedTestNode : public UFlowSignalModeTestNode
{
	GENERATED_BODY()

public:
	UFlowSignalModeRestrictedTestNode()
	{
		AllowedSignalModes = {EFlowSignalMode::Enabled, EFlowSignalMode::PassThrough};
	}
};