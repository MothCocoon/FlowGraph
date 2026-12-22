// Copyright https://github.com/MothCocoon/FlowGraph/graphs/contributors

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FlowNodeReplication.h"
#include "FlowNodeReplicationTestTypes.h"
#include "FlowSettings.h"

BEGIN_DEFINE_SPEC(FFlowNodeReplicationSpec, "FlowEditor.NodeReplication",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FFlowNodeReplicationSpec)

void FFlowNodeReplicationSpec::Define()
{
	Describe("Object reference replication", [this]()
	{
		It("round-trips deduplicated object references, weak pointers, classes, soft references and names", [this]()
		{
			UObject* RuntimeObjectA = NewObject<UFlowReplicationTestObject>(GetTransientPackage());
			UObject* RuntimeObjectB = NewObject<UFlowReplicationTestObject>(GetTransientPackage());

			UFlowNode_ReplicationTestable* ServerNode = NewObject<UFlowNode_ReplicationTestable>(GetTransientPackage());
			ServerNode->Count = 42;
			ServerNode->Label = FName(TEXT("DynamicRefTest"));
			ServerNode->TargetObject = RuntimeObjectA;
			ServerNode->WeakTarget = RuntimeObjectA;
			ServerNode->ObjectList = {RuntimeObjectA, nullptr, RuntimeObjectB, RuntimeObjectA};
			ServerNode->ReplicatedClass = UFlowAsset::StaticClass();
			ServerNode->SoftPath = FSoftObjectPath(TEXT("/Game/Test/MissingAsset.MissingAsset"));
			ServerNode->SoftTarget = TSoftObjectPtr<UObject>(ServerNode->SoftPath);

			TArray<uint8> CustomData;
			TArray<TWeakObjectPtr<UObject>> ReferencedObjects;
			FlowNodeReplication::WriteReplicatedProperties(*ServerNode, CustomData, ReferencedObjects);

			// RuntimeObjectA appears multiple times across properties but should be stored once
			TestEqual(TEXT("Unique object references are deduplicated"), ReferencedObjects.Num(), 3);
			TestTrue(TEXT("RuntimeObjectA is captured"), ReferencedObjects.Contains(RuntimeObjectA));
			TestTrue(TEXT("RuntimeObjectB is captured"), ReferencedObjects.Contains(RuntimeObjectB));
			TestTrue(TEXT("UClass reference is captured"), ReferencedObjects.Contains(UFlowAsset::StaticClass()));

			UFlowNode_ReplicationTestable* ClientNode = NewObject<UFlowNode_ReplicationTestable>(GetTransientPackage());
			FlowNodeReplication::ReadReplicatedProperties(*ClientNode, CustomData, ReferencedObjects);

			TestEqual(TEXT("Count replicated"), ClientNode->Count, 42);
			TestEqual(TEXT("Count RepNotify called once"), ClientNode->CountRepNotifyCalls, 1);
			TestEqual(TEXT("Count RepNotify received previous value"), ClientNode->PreviousCountInRepNotify, 0);
			TestEqual(TEXT("FName replicated"), ClientNode->Label, FName(TEXT("DynamicRefTest")));
			TestEqual(TEXT("TargetObject replicated"), ClientNode->TargetObject.Get(), RuntimeObjectA);
			TestEqual(TEXT("TargetObject RepNotify called once"), ClientNode->TargetRepNotifyCalls, 1);
			TestEqual(TEXT("WeakTarget replicated"), ClientNode->WeakTarget.Get(), RuntimeObjectA);
			TestEqual(TEXT("ObjectList length preserved"), ClientNode->ObjectList.Num(), 4);
			TestEqual(TEXT("ObjectList[0] replicated"), ClientNode->ObjectList[0].Get(), RuntimeObjectA);
			TestNull(TEXT("ObjectList[1] stays null"), ClientNode->ObjectList[1].Get());
			TestEqual(TEXT("ObjectList[2] replicated"), ClientNode->ObjectList[2].Get(), RuntimeObjectB);
			TestEqual(TEXT("ObjectList[3] replicated"), ClientNode->ObjectList[3].Get(), RuntimeObjectA);
			TestEqual(TEXT("ReplicatedClass replicated"), ClientNode->ReplicatedClass.Get(), UFlowAsset::StaticClass());
			TestEqual(TEXT("SoftPath replicated"), ClientNode->SoftPath, ServerNode->SoftPath);
			TestEqual(TEXT("SoftTarget path replicated"), ClientNode->SoftTarget.ToSoftObjectPath(), ServerNode->SoftPath);

			// Re-applying identical state must not fire RepNotifies again
			FlowNodeReplication::ReadReplicatedProperties(*ClientNode, CustomData, ReferencedObjects);
			TestEqual(TEXT("Count RepNotify not re-fired on identical state"), ClientNode->CountRepNotifyCalls, 1);
			TestEqual(TEXT("TargetObject RepNotify not re-fired on identical state"), ClientNode->TargetRepNotifyCalls, 1);
		});

		It("fires RepNotify once a previously unmapped dynamic reference resolves on a later update", [this]()
		{
			UObject* RuntimeActorPlaceholder = NewObject<UFlowReplicationTestObject>(GetTransientPackage());

			UFlowNode_ReplicationTestable* ServerNode = NewObject<UFlowNode_ReplicationTestable>(GetTransientPackage());
			ServerNode->Count = 7;
			ServerNode->TargetObject = RuntimeActorPlaceholder;

			TArray<uint8> CustomData;
			TArray<TWeakObjectPtr<UObject>> ReferencedObjects;
			FlowNodeReplication::WriteReplicatedProperties(*ServerNode, CustomData, ReferencedObjects);

			// Simulate first packet arriving before the dynamic actor has spawned on the client
			TArray<TWeakObjectPtr<UObject>> UnmappedObjects;
			UnmappedObjects.SetNum(ReferencedObjects.Num());

			UFlowNode_ReplicationTestable* ClientNode = NewObject<UFlowNode_ReplicationTestable>(GetTransientPackage());
			FlowNodeReplication::ReadReplicatedProperties(*ClientNode, CustomData, UnmappedObjects);

			TestEqual(TEXT("Count applied on initial receive"), ClientNode->Count, 7);
			TestEqual(TEXT("Count RepNotify fired on initial receive"), ClientNode->CountRepNotifyCalls, 1);
			TestNull(TEXT("Unmapped object reads as null"), ClientNode->TargetObject.Get());
			TestEqual(TEXT("TargetObject RepNotify skipped while still null"), ClientNode->TargetRepNotifyCalls, 0);

			// Simulate FastArraySerializer PostReplicatedChange after the dynamic NetGUID maps
			FlowNodeReplication::ReadReplicatedProperties(*ClientNode, CustomData, ReferencedObjects);

			TestEqual(TEXT("Resolved object applied"), ClientNode->TargetObject.Get(), RuntimeActorPlaceholder);
			TestEqual(TEXT("TargetObject RepNotify fired once mapped"), ClientNode->TargetRepNotifyCalls, 1);
			TestNull(TEXT("TargetObject RepNotify received null previous value"), ClientNode->PreviousTargetInRepNotify.Get());
			TestEqual(TEXT("Unchanged Count RepNotify not re-fired"), ClientNode->CountRepNotifyCalls, 1);
		});

		It("omits garbage objects when writing replicated state", [this]()
		{
			UObject* DestroyedObject = NewObject<UFlowReplicationTestObject>(GetTransientPackage());
			UFlowNode_ReplicationTestable* ServerNode = NewObject<UFlowNode_ReplicationTestable>(GetTransientPackage());
			ServerNode->WeakTarget = DestroyedObject;
			DestroyedObject->MarkAsGarbage();

			TArray<uint8> CustomData;
			TArray<TWeakObjectPtr<UObject>> ReferencedObjects;
			FlowNodeReplication::WriteReplicatedProperties(*ServerNode, CustomData, ReferencedObjects);

			TestEqual(TEXT("Garbage object is not added to ReferencedObjects"), ReferencedObjects.Num(), 0);

			UFlowNode_ReplicationTestable* ClientNode = NewObject<UFlowNode_ReplicationTestable>(GetTransientPackage());
			ClientNode->WeakTarget = ServerNode;
			FlowNodeReplication::ReadReplicatedProperties(*ClientNode, CustomData, ReferencedObjects);

			TestNull(TEXT("Garbage object replicates as null"), ClientNode->WeakTarget.Get());
		});
	});

	Describe("FlowAsset ReplicationCondition", [this]()
	{
		It("disables replication when ReplicationCondition is COND_Never", [this]()
		{
			UFlowSettings* Settings = GetMutableDefault<UFlowSettings>();
			const bool bPreviousSetting = Settings->bReplicateFlowInstances;
			Settings->bReplicateFlowInstances = true;

			UFlowAsset_ReplicationTestable* Asset = NewObject<UFlowAsset_ReplicationTestable>(GetTransientPackage());
			TestEqual(TEXT("Default condition is COND_None"), Asset->GetReplicationCondition(), COND_None);
			TestTrue(TEXT("Replicates by default when project setting is enabled"), Asset->ShouldReplicate());

			Asset->SetReplicationConditionForTest(COND_Never);
			TestFalse(TEXT("COND_Never prevents replication"), Asset->ShouldReplicate());

			Settings->bReplicateFlowInstances = bPreviousSetting;
		});

		It("inherits parent condition on SubGraphs left at COND_None and keeps explicit overrides", [this]()
		{
			UFlowAsset_ReplicationTestable* Parent = NewObject<UFlowAsset_ReplicationTestable>(GetTransientPackage());
			Parent->SetReplicatedNetConditionForTest(COND_OwnerOnly);

			UFlowNode_SubGraph* SubGraphNode = NewObject<UFlowNode_SubGraph>(Parent);

			UFlowAsset_ReplicationTestable* InheritingSubGraph = NewObject<UFlowAsset_ReplicationTestable>(GetTransientPackage());
			InheritingSubGraph->SetOwningSubGraphNodeForTest(SubGraphNode);
			TestEqual(TEXT("SubGraph with COND_None inherits parent condition"), InheritingSubGraph->GetReplicationCondition(), COND_OwnerOnly);

			UFlowAsset_ReplicationTestable* OverridingSubGraph = NewObject<UFlowAsset_ReplicationTestable>(GetTransientPackage());
			OverridingSubGraph->SetOwningSubGraphNodeForTest(SubGraphNode);
			OverridingSubGraph->SetReplicationConditionForTest(COND_SkipOwner);
			TestEqual(TEXT("SubGraph with explicit condition keeps its own"), OverridingSubGraph->GetReplicationCondition(), COND_SkipOwner);
		});
	});
}

#endif
