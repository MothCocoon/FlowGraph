// Copyright https://github.com/MothCocoon/FlowGraph/graphs/contributors
#pragma once

#include "FlowAsset.h"
#include "Nodes/FlowNode.h"
#include "Nodes/Graph/FlowNode_SubGraph.h"
#include "UObject/SoftObjectPath.h"

#include "FlowNodeReplicationTestTypes.generated.h"

UCLASS(Hidden, NotBlueprintable)
class UFlowReplicationTestObject : public UObject
{
	GENERATED_BODY()
};

UCLASS(Hidden, NotBlueprintable, NotPlaceable, meta = (ExcludeFromFlowCatalog))
class UFlowNode_ReplicationTestable : public UFlowNode
{
	GENERATED_BODY()

public:
	UPROPERTY(ReplicatedUsing = OnRep_Count)
	int32 Count = 0;

	UPROPERTY(Replicated)
	FName Label;

	UPROPERTY(ReplicatedUsing = OnRep_TargetObject)
	TObjectPtr<UObject> TargetObject;

	UPROPERTY(Replicated)
	TWeakObjectPtr<UObject> WeakTarget;

	UPROPERTY(Replicated)
	TArray<TObjectPtr<UObject>> ObjectList;

	UPROPERTY(Replicated)
	TObjectPtr<UClass> ReplicatedClass;

	UPROPERTY(Replicated)
	TSoftObjectPtr<UObject> SoftTarget;

	UPROPERTY(Replicated)
	FSoftObjectPath SoftPath;

	int32 CountRepNotifyCalls = 0;
	int32 PreviousCountInRepNotify = 0;

	int32 TargetRepNotifyCalls = 0;
	TWeakObjectPtr<UObject> PreviousTargetInRepNotify;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override
	{
		Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	}

	UFUNCTION()
	void OnRep_Count(const int32 PreviousCount)
	{
		++CountRepNotifyCalls;
		PreviousCountInRepNotify = PreviousCount;
	}

	UFUNCTION()
	void OnRep_TargetObject(UObject* PreviousTarget)
	{
		++TargetRepNotifyCalls;
		PreviousTargetInRepNotify = PreviousTarget;
	}
};

UCLASS(Hidden, HideDropdown, NotBlueprintable, meta = (ExcludeFromFlowCatalog))
class UFlowAsset_ReplicationTestable : public UFlowAsset
{
	GENERATED_BODY()

public:
	void SetReplicationConditionForTest(const ELifetimeCondition InCondition)
	{
		ReplicationCondition = InCondition;
	}

	void SetReplicatedNetConditionForTest(const ELifetimeCondition InCondition)
	{
		ReplicatedNetCondition = InCondition;
	}

	void SetOwningSubGraphNodeForTest(UFlowNode_SubGraph* InNode)
	{
		NodeOwningThisAssetInstance = InNode;
	}
};
